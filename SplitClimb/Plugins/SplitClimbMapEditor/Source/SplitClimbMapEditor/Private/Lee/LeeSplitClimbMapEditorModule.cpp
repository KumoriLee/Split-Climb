// 2026.12.18 李奕勋 start
#include "Lee/LeeSplitClimbMapEditorModule.h"

#include "Lee/LeeMapEditorMode.h"
#include "Lee/LeeMapEditorTool.h"
#include "Lee/SLeeMapEditorPanel.h"
// 2026.11.25 Lee start
#include "Lee/SLeeRockLibrary.h"
// 2026.11.25 Lee end
// 2026.12.11 Lee start
#include "Lee/LeeMeshKind.h"
// 2026.12.11 Lee end
// 2026.11.25 Lee start
#include "Components/BoxComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/EngineTypes.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
// 2026.11.25 Lee end
// 2026.12.01 李奕勋 start
// splitclimb.BakeClimbSurfaces コマンドと PIE 補助輪の新約定判定で使用する
// （GLevelEditorModeTools は EditorModeManager.h、静的メッシュ判定は StaticMeshComponent.h）
#include "LeeClimbSurfaceBake.h"
#include "Components/StaticMeshComponent.h"
#include "EditorModeManager.h"
// 2026.12.01 李奕勋 end
// 2026.12.02 Lee start
// PIE 補助表示で烘焙済み攀爬面（UProceduralMeshComponent）のセクション頂点・インデックスを読むために追加
#include "ProceduralMeshComponent.h"
// 2026.12.02 Lee end

#include "Subsystems/PlacementSubsystem.h"
#include "AssetRegistry/AssetData.h"
#include "Editor.h"
#include "EditorModeRegistry.h"
#include "Framework/Commands/UIAction.h"
#include "Framework/Docking/TabManager.h"
#include "IPlacementModeModule.h"
#include "Modules/ModuleManager.h"
#include "Engine/StaticMesh.h"
#include "PrimitiveDrawInterface.h"
#include "ToolMenu.h"
#include "ToolMenuOwner.h"
#include "ToolMenus.h"
#include "ToolMenuSection.h"
#include "Widgets/Docking/SDockTab.h"

DEFINE_LOG_CATEGORY(LogLeeSplitClimbMapEditor);

IMPLEMENT_MODULE(FLeeSplitClimbMapEditorModule, SplitClimbMapEditor)

namespace
{
	// 2026.12.05 李奕勋 start
	/** @brief 通常の編集モードと併用する平面表示モードの識別子。 */
	const FEditorModeID GripPlaneOverlayModeID(TEXT("EM_LeeSplitClimbGripPlaneOverlay"));

	/** @brief 選択や配置の操作を受け取らず、編集ビューポートに抓握平面だけを描く。 */
	// 2026.12.10 Lee start
	// 活動中の明示抓握区块に対して、4 辺中点＋4 角点ハンドルの直接ドラッグ伸縮と HUD 寸法表示を追加する。元のコードは消さない
	//class FLeeGripPlaneOverlayMode final : public FEdMode
	//{
	//public:
	//	bool IsCompatibleWith(FEditorModeID) const override { return true; }
	//	bool UsesTransformWidget() const override { return false; }
	//	bool UsesTransformWidget(UE::Widget::EWidgetMode) const override { return false; }
	//
	//	void Render(const FSceneView*, FViewport*, FPrimitiveDrawInterface* PDI) override
	//	{
	//		if (PDI && !PDI->IsHitTesting())
	//		{
	//			GetLeeSplitClimbMapEditorTool()->RenderRoutePlanePreview(PDI);
	//		}
	//	}
	//};
	class FLeeGripPlaneOverlayMode final : public FEdMode
	{
	public:
		/**
		 * @brief 他の編集モードと平面の重ね描きを併用できるようにする。
		 * @return 相手のモードによらず true。
		 */
		bool IsCompatibleWith(FEditorModeID) const override { return true; }
		/**
		 * @brief 重ね描き専用モードでは変換ギズモを要求しない。
		 * @return 常に false。
		 */
		bool UsesTransformWidget() const override { return false; }
		/**
		 * @brief 標準の変換操作は他のモードに任せる。
		 * @return 変換の種類によらず false。
		 */
		bool UsesTransformWidget(UE::Widget::EWidgetMode) const override { return false; }

		/**
		 * @brief ブロックのハンドル操作と標準ドラッグの競合を判定する。
		 * @return ブロックのドラッグ中だけ true。
		 */
		bool DisallowMouseDeltaTracking() const override
		{
			return GetLeeSplitClimbMapEditorTool()->IsDraggingGripBlockViewport();
		}

		/**
		 * @brief ハンドルを離した直後の余分なクリックを一度だけ消費する。
		 * @param InViewportClient 操作対象のビューポートクライアント。
		 * @param InHitProxy クリック位置に描画された対象の識別情報。
		 * @param InClick クリック位置、ボタンと修飾キーの状態。
		 * @return クリックを処理した場合は true。
		 */
		bool HandleClick(FEditorViewportClient* InViewportClient, HHitProxy* InHitProxy, const FViewportClick& InClick) override
		{
			TSharedRef<FLeeMapEditorTool> Tool = GetLeeSplitClimbMapEditorTool();
			if (Tool->ShouldSuppressGripBlockClick())
			{
				Tool->ClearSuppressGripBlockClick();
				return true;
			}
			return FEdMode::HandleClick(InViewportClient, InHitProxy, InClick);
		}

		/**
		 * @brief 専用配置モードが無効な時だけブロックのキー操作を引き受ける。
		 * @param InViewportClient 操作対象のビューポートクライアント。
		 * @param InViewport 対象のビューポート。
		 * @param InKey 入力されたキーまたはボタン。
		 * @param InEvent 押下や解放などの入力種別。
		 * @return 入力を処理した場合は true。
		 */
		bool InputKey(FEditorViewportClient* InViewportClient, FViewport* InViewport, FKey InKey, EInputEvent InEvent) override
		{
			TSharedRef<FLeeMapEditorTool> Tool = GetLeeSplitClimbMapEditorTool();
			// 配置モード有効時は FLeeMapEditorMode 側で処理し、二重処理を避ける
			if (!Tool->IsModeActive() && Tool->TryHandleGripBlockViewportInputKey(InViewportClient, InViewport, InKey, InEvent))
			{
				return true;
			}
			return FEdMode::InputKey(InViewportClient, InViewport, InKey, InEvent);
		}

		/**
		 * @brief 専用モードと二重更新しないようマウス移動をブロック操作に渡す。
		 * @param InViewportClient 操作対象のビューポートクライアント。
		 * @param InViewport 対象のビューポート。
		 * @param InMouseX ビューポート内のマウス X 座標（ピクセル）。
		 * @param InMouseY ビューポート内のマウス Y 座標（ピクセル）。
		 * @return 移動を処理した場合は true。
		 */
		bool MouseMove(FEditorViewportClient* InViewportClient, FViewport* InViewport, int32 InMouseX, int32 InMouseY) override
		{
			TSharedRef<FLeeMapEditorTool> Tool = GetLeeSplitClimbMapEditorTool();
			if (!Tool->IsModeActive() && Tool->HandleGripBlockViewportMouseMove(InViewportClient, InViewport, InMouseX, InMouseY))
			{
				return true;
			}
			return FEdMode::MouseMove(InViewportClient, InViewport, InMouseX, InMouseY);
		}

		/**
		 * @brief マウス捕捉中も専用モード外でのブロック調整を続ける。
		 * @param InViewportClient 操作対象のビューポートクライアント。
		 * @param InViewport 対象のビューポート。
		 * @param InMouseX ビューポート内のマウス X 座標（ピクセル）。
		 * @param InMouseY ビューポート内のマウス Y 座標（ピクセル）。
		 * @return 移動を処理した場合は true。
		 */
		bool CapturedMouseMove(FEditorViewportClient* InViewportClient, FViewport* InViewport, int32 InMouseX, int32 InMouseY) override
		{
			TSharedRef<FLeeMapEditorTool> Tool = GetLeeSplitClimbMapEditorTool();
			if (!Tool->IsModeActive() && Tool->HandleGripBlockViewportMouseMove(InViewportClient, InViewport, InMouseX, InMouseY))
			{
				return true;
			}
			return FEdMode::CapturedMouseMove(InViewportClient, InViewport, InMouseX, InMouseY);
		}

		/**
		 * @brief 登攀面とブロックの操作ハンドルをビューポートに重ねる。
		 * @param PDI ワールド空間の図形を描くインターフェース。
		 */
		void Render(const FSceneView*, FViewport*, FPrimitiveDrawInterface* PDI) override
		{
			if (!PDI)
			{
				return;
			}
			TSharedRef<FLeeMapEditorTool> Tool = GetLeeSplitClimbMapEditorTool();
			if (!PDI->IsHitTesting())
			{
				Tool->RenderRoutePlanePreview(PDI);
			}
			Tool->RenderGripBlockHandles(PDI);
		}

		/**
		 * @brief 平面とブロックの画面表示をツールに委ねる。
		 * @param InViewportClient 操作対象のビューポートクライアント。
		 * @param InViewport 対象のビューポート。
		 * @param InView 描画に使用するシーンビュー。
		 * @param Canvas 画面上に文字や補助線を描くキャンバス。
		 */
		void DrawHUD(FEditorViewportClient* InViewportClient, FViewport* InViewport, const FSceneView* InView, FCanvas* Canvas) override
		{
			FEdMode::DrawHUD(InViewportClient, InViewport, InView, Canvas);
			GetLeeSplitClimbMapEditorTool()->DrawGripPlaneHUD(InViewportClient, InViewport, InView, Canvas);
		}
	};
	// 2026.12.10 Lee end
	// 2026.12.05 李奕勋 end

	/** @brief 原生配置カテゴリのハンドル名。 */
	const FName NativePlacementCategoryName(TEXT("LeeSplitClimbRocks"));

	// 2026.12.10 Lee start
	// 既定の 4 岩体リストは FLeeMapEditorTool::GetRockEntries() の単一ソースへ統一する。元のコードは消さない
	///** @brief 登録する実在メッシュ（ディスク上のアセット名に対応）。 */
	//struct FLeeNativeRockEntry
	//{
	//	const TCHAR* AssetPath;
	//	const TCHAR* DisplayName;
	//	int32 SortOrder;
	//};
	//
	//const FLeeNativeRockEntry NativeRockEntries[] = {
	//	{ TEXT("/Game/LP_RocksandCliffs/Meshes/sm_cliff_11.sm_cliff_11"), TEXT("崖壁 · sm_cliff_11"), 10 },
	//	{ TEXT("/Game/LP_RocksandCliffs/Meshes/sm_rock_flat_01.sm_rock_flat_01"), TEXT("平台 · sm_rock_flat_01"), 20 },
	//	{ TEXT("/Game/LP_RocksandCliffs/Meshes/sm_rock_small_02.sm_rock_small_02"), TEXT("小岩 · sm_rock_small_02"), 30 },
	//	{ TEXT("/Game/LP_RocksandCliffs/Meshes/sm_rock_slab.sm_rock_slab"), TEXT("岩板 · sm_rock_slab"), 40 },
	//};
	// 2026.12.10 Lee end

	// 2026.11.25 Lee start
	// 2026.12.02 Lee start
	// 説明文を新約定（烘焙済み攀爬面の実三角形を塗り潰す）へ更新。変数名と既定値 1 は変更しない
	// 元のコードは消さない
	///** @brief 抓点デバッグ補助輪の ON/OFF（1=表示, 0=非表示）。既定は表示。 */
	//TAutoConsoleVariable<int32> CVarDebugGrabHolds(
	//	TEXT("splitclimb.DebugGrabHolds"),
	//	1,
	//	TEXT("PIE 中にクエリ可能な抓点の正面へ補助輪を描画する（1=表示, 0=非表示）"));
	/** @brief 抓点デバッグ表示の ON/OFF（1=表示, 0=非表示）。既定は表示。 */
	TAutoConsoleVariable<int32> CVarDebugGrabHolds(
		TEXT("splitclimb.DebugGrabHolds"),
		1,
		TEXT("PIE 中にクエリ可能な抓点の烘焙済み攀爬面（実際に掴める烘焙三角面）を塗り潰しで描画する（1=表示, 0=非表示）"));
	// 2026.12.02 Lee end

	/** @brief 補助輪の色（全抓点共通の単一色・明るい黄）。 */
	const FColor GrabHoldDebugColor(255, 220, 0);

	// 2026.12.02 Lee start
	/** @brief 烘焙済み三角面を盒体外向きへ持ち上げる描画オフセット（cm）。岩面との同面重なりによるちらつき防止用。 */
	constexpr double GrabHoldDebugSurfaceOffsetCm = 0.5;

	// 補助輪（楕円・四隅マーク）は烘焙済み三角面の塗り潰しへ置き換えたため、
	// 旧描画で使っていた線幅・分割数・リフト・マーク長は使用しない。元のコードは消さない
	///** @brief 補助輪の線幅（cm）。 */
	//const float GrabHoldDebugThickness = 2.0f;
	//
	///** @brief 楕円近似の円周分割数。 */
	//constexpr int32 GrabHoldDebugSegments = 48;
	//
	///** @brief 正面を外法線方向へ軽く持ち上げる距離（cm）。同面重なり防止用。 */
	//constexpr double GrabHoldDebugLiftCm = 2.0;
	//
	///** @brief 四隅の直角マークの長さ上限（cm）。 */
	//constexpr double GrabHoldDebugMarkLenCm = 12.0;
	// 2026.12.02 Lee end
	// 2026.11.25 Lee end
}

/** @brief モジュールを読み込んでパネルとモードが共有するツールを返す。 */
TSharedRef<FLeeMapEditorTool> GetLeeSplitClimbMapEditorTool()
{
	return FModuleManager::LoadModuleChecked<FLeeSplitClimbMapEditorModule>(TEXT("SplitClimbMapEditor")).GetTool();
}

/** @brief モード、タブ、配置カテゴリと各種通知の購読を登録する。 */
void FLeeSplitClimbMapEditorModule::StartupModule()
{
	UE_LOG(LogLeeSplitClimbMapEditor, Log, TEXT("StartupModule: SplitClimbMapEditor を起動します"));

	// ツール実体を生成する
	ToolInstance = MakeShared<FLeeMapEditorTool>();

	// エディタモードを登録する（モード一覧に表示する）
	FEditorModeRegistry::Get().RegisterMode<FLeeMapEditorMode>(
		LeeMapEditor::ModeID,
		NSLOCTEXT("SplitClimbMapEditor", "ModeDisplayName", "SplitClimb 抓点布置"),
		FSlateIcon(),
		/*bVisible*/ true,
		/*PriorityOrder*/ 100);

	// 2026.12.05 李奕勋 start
	/** @brief 地図切り替えでモードが解除された場合にも描画専用モードを復帰させる。 */
	FEditorModeRegistry::Get().RegisterMode<FLeeGripPlaneOverlayMode>(GripPlaneOverlayModeID);
	GripPlaneMapOpenedHandle = FEditorDelegates::OnMapOpened.AddLambda([](const FString&, bool)
	{
		GLevelEditorModeTools().AddDefaultMode(GripPlaneOverlayModeID);
		GLevelEditorModeTools().ActivateMode(GripPlaneOverlayModeID);
	});
	// 2026.12.05 李奕勋 end

	// ドッキング可能なパネルタブを登録する
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(
		LeeMapEditor::TabID,
		FOnSpawnTab::CreateRaw(this, &FLeeSplitClimbMapEditorModule::SpawnPanelTab))
		.SetDisplayName(NSLOCTEXT("SplitClimbMapEditor", "TabDisplayName", "SplitClimb 布置"))
		.SetTooltipText(NSLOCTEXT("SplitClimbMapEditor", "TabTooltip", "SplitClimb 抓点与岩体布置面板"))
		.SetMenuType(ETabSpawnerMenuType::Enabled);

	// 2026.11.25 Lee start
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(
		LeeMapEditor::RockLibraryTabID,
		FOnSpawnTab::CreateLambda([this](const FSpawnTabArgs&)
		{
			return SNew(SDockTab).TabRole(ETabRole::NomadTab)
			[
				MakeLeeRockLibrary(GetTool())
			];
		}))
		.SetDisplayName(NSLOCTEXT("SplitClimbMapEditor", "RockLibraryTab", "SplitClimb 岩壁素材"))
		.SetMenuType(ETabSpawnerMenuType::Hidden);
	// 2026.11.25 Lee end

	// 2026.11.25 Lee start
	// PIE ワールド毎のポストアクタ tick で抓点デバッグ補助輪を描画する（解除は ShutdownModule で対称に行う）
	WorldPostActorTickHandle = FWorldDelegates::OnWorldPostActorTick.AddRaw(
		this, &FLeeSplitClimbMapEditorModule::HandleWorldPostActorTick);
	// 2026.11.25 Lee end

	// 2026.12.11 Lee start
	// ビューポートへの最終ドロップ完了時のみ自動分類タグと既定 Pawn 衝突を付与する
	NewActorsDroppedHandle = FEditorDelegates::OnNewActorsDropped.AddLambda(
		[](const TArray<UObject*>&, const TArray<AActor*>& Actors)
		{
			LeeMeshKind::ClassifyDroppedActors(Actors);
		});
	MeshKindMappingChangedHandle = LeeMeshKind::OnMappingChanged().AddRaw(
		this, &FLeeSplitClimbMapEditorModule::RefreshNativePlacement);
	// 2026.12.11 Lee end

	// メニュー拡張と原生配置の登録は ToolMenus の起動後（エディタ起動完了後）に行う
	ToolMenusStartupHandle = UToolMenus::RegisterStartupCallback(
		FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FLeeSplitClimbMapEditorModule::RegisterMenus)); 
	// 2026.11.19 Lee start
	/** @brief 初期化済みのファクトリを使って配置項目を登録する。 */
	if (GIsRunning)
	{
		RegisterNativePlacement();
		// 2026.12.05 李奕勋 start
		ToolInstance->EnsureLevelGripPlane();
		GLevelEditorModeTools().AddDefaultMode(GripPlaneOverlayModeID);
		GLevelEditorModeTools().ActivateMode(GripPlaneOverlayModeID);
		// 2026.12.05 李奕勋 end
	}
	else
	{
		EditorInitializedHandle = FEditorDelegates::OnEditorInitialized.AddLambda( [this](double)
		{
			RegisterNativePlacement();
			// 2026.12.05 李奕勋 start
			ToolInstance->EnsureLevelGripPlane();
			GLevelEditorModeTools().AddDefaultMode(GripPlaneOverlayModeID);
			GLevelEditorModeTools().ActivateMode(GripPlaneOverlayModeID);
			// 2026.12.05 李奕勋 end
		});
	}
	// 2026.11.19 Lee end
}

/** @brief 登録したエディタ機能と通知を解除して共有ツールを解放する。 */
void FLeeSplitClimbMapEditorModule::ShutdownModule()
{
	UE_LOG(LogLeeSplitClimbMapEditor, Log, TEXT("ShutdownModule: SplitClimbMapEditor を終了します"));

	// 2026.11.19 Lee start
	FEditorDelegates::OnEditorInitialized.Remove(EditorInitializedHandle);
	// 2026.12.05 李奕勋 start
	FEditorDelegates::OnMapOpened.Remove(GripPlaneMapOpenedHandle);
	/** @brief 終了時はレベルエディタが既に破棄されるため、稼働中のモジュール解除時だけモードを止める。 */
	if (GEditor && !IsEngineExitRequested())
	{
		GLevelEditorModeTools().RemoveDefaultMode(GripPlaneOverlayModeID);
		GLevelEditorModeTools().DeactivateMode(GripPlaneOverlayModeID);
	}
	FEditorModeRegistry::Get().UnregisterMode(GripPlaneOverlayModeID);
	// 2026.12.05 李奕勋 end
	// 2026.11.19 Lee end
	// 2026.11.25 Lee start
	// StartupModule で登録したポストアクタ tick 通知を対称に解除する
	FWorldDelegates::OnWorldPostActorTick.Remove(WorldPostActorTickHandle);
	// 2026.11.25 Lee end
	// 2026.12.11 Lee start
	LeeMeshKind::OnMappingChanged().Remove(MeshKindMappingChangedHandle);
	MeshKindMappingChangedHandle.Reset();
	FEditorDelegates::OnNewActorsDropped.Remove(NewActorsDroppedHandle);
	NewActorsDroppedHandle.Reset();
	// 2026.12.11 Lee end
	UnregisterNativePlacement();

	if (UToolMenus::TryGet())
	{
		UToolMenus::UnRegisterStartupCallback(ToolMenusStartupHandle);
		// 2026.11.25 Lee start
		UToolMenus::UnregisterOwner(this);
		// 2026.11.25 Lee end
	}
	// 2026.11.25 Lee start
	if (const TSharedPtr<SDockTab> Tab = FGlobalTabmanager::Get()->FindExistingLiveTab(LeeMapEditor::RockLibraryTabID))
	{
		Tab->RequestCloseTab();
	}
	FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(LeeMapEditor::RockLibraryTabID);
	// 2026.11.25 Lee end
	FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(LeeMapEditor::TabID);
	FEditorModeRegistry::Get().UnregisterMode(LeeMapEditor::ModeID);

	ToolInstance.Reset();
}

/** @brief モジュールが保持するツールを呼び出し元と共有する。 */
TSharedRef<FLeeMapEditorTool> FLeeSplitClimbMapEditorModule::GetTool() const
{
	return ToolInstance.ToSharedRef();
}

/** @brief 共有ツールに接続した編集パネルをタブに格納する。 */
TSharedRef<SDockTab> FLeeSplitClimbMapEditorModule::SpawnPanelTab(const FSpawnTabArgs& InSpawnArgs)
{
	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		[
			SNew(SLeeMapEditorPanel, GetTool())
		];
}

/** @brief 配置パネルのタブを開くか前面に出す。 */
void FLeeSplitClimbMapEditorModule::OpenPanelTab()
{
	FGlobalTabmanager::Get()->TryInvokeTab(LeeMapEditor::TabID);
}

/** @brief レベルエディタに配置ツールへの入口を追加する。 */
void FLeeSplitClimbMapEditorModule::RegisterMenus()
{
	FToolMenuOwnerScoped OwnerScoped(this);
	if (UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Window"))
	{
		FToolMenuSection& Section = Menu->AddSection("LeeSplitClimbMapEditorSection");
		Section.AddMenuEntry(
			"LeeSplitClimbMapEditorOpenPanel",
			NSLOCTEXT("SplitClimbMapEditor", "MenuOpenPanel", "SplitClimb 抓点布置"),
			NSLOCTEXT("SplitClimbMapEditor", "MenuOpenPanelTip", "打开 SplitClimb 抓点与岩体布置面板"),
			FSlateIcon(),
			FUIAction(FExecuteAction::CreateRaw(this, &FLeeSplitClimbMapEditorModule::OpenPanelTab)));
		// 2026.11.25 Lee start
		Section.AddMenuEntry(
			"LeeSplitClimbRockLibrary",
			NSLOCTEXT("SplitClimbMapEditor", "RockLibraryMenu", "SplitClimb 岩壁素材"),
			NSLOCTEXT("SplitClimbMapEditor", "RockLibraryMenuTip", "查看和管理可用于摆放的岩壁网格"),
			FSlateIcon(),
			FUIAction(FExecuteAction::CreateLambda([]
			{
				FGlobalTabmanager::Get()->TryInvokeTab(LeeMapEditor::RockLibraryTabID);
			})));
		// 2026.11.25 Lee end
	}

	// 2026.11.19 Lee start
	// RegisterNativePlacement();
	// 2026.11.19 Lee end
}

/** @brief 分類別にメッシュを列挙して標準の配置パネルに登録する。 */
void FLeeSplitClimbMapEditorModule::RegisterNativePlacement()
{
	// 2026.12.11 Lee start
	// 単一の「SplitClimb 岩石」カテゴリから「平台・岩壁・抓点・装飾」の 4 分類カテゴリへ拡張する。元のコードは消さない
	//if (PlacementCategoryHandle != NAME_None)
	//{
	//	return;
	//}
	if (!PlacementCategoryHandles.IsEmpty())
	{
		return;
	}
	// 2026.12.11 Lee end

	// GEditor とアクタファクトリの準備を、PlacementMode モジュール取得および
	// カテゴリ生成よりも必ず先に確認する（起動早期の null 参照クラッシュ防止）。
	// いずれかが未準備の場合はカテゴリ自体を生成せずに中断する。
	if (GEditor == nullptr)
	{
		UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("RegisterNativePlacement skipped: GEditor is not ready yet"));
		return;
	}
	// 2026.11.19 Lee start
	/*	UActorFactory* MeshFactory = GEditor->FindActorFactoryByClass(UActorFactoryStaticMesh::StaticClass());
	if (MeshFactory == nullptr)
	{
		UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("RegisterNativePlacement skipped: UActorFactoryStaticMesh not found"));
		return;
	}

	*/
	UPlacementSubsystem* PlacementSubsystem = GEditor->GetEditorSubsystem<UPlacementSubsystem>();
	if (!PlacementSubsystem) { return; }
	// 2026.11.19 Lee end
	IPlacementModeModule& PlacementMode = IPlacementModeModule::Get();


	// 2026.12.11 Lee start
	// 共有マッピング（DefaultSplitClimbMapEditor.ini）から 4 分類それぞれのカテゴリとメッシュ項目を登録する。元のコードは消さない
	//// カテゴリ登録（アセット欠損時でもカテゴリ自体は表示される）
	//FPlacementCategoryInfo CategoryInfo(
	//	NSLOCTEXT("SplitClimbMapEditor", "PlacementCategory", "SplitClimb 岩石"),
	//	NativePlacementCategoryName,
	//	TEXT("SplitClimbRocks"),
	//	/*SortOrder*/ 90,
	//	/*bSortable*/ true);
	//if (!PlacementMode.RegisterPlacementCategory(CategoryInfo))
	//{
	//	UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("RegisterPlacementCategory failed: %s"), *NativePlacementCategoryName.ToString());
	//	return;
	//}
	//PlacementCategoryHandle = NativePlacementCategoryName;
	//
	//// 2026.12.10 Lee start
	//const TArray<FLeeRockAssetEntry>& RockEntries = FLeeMapEditorTool::GetRockEntries();
	//for (int32 EntryIndex = 0; EntryIndex < RockEntries.Num(); ++EntryIndex)
	//{
	//	const FLeeRockAssetEntry& Entry = RockEntries[EntryIndex];
	//	UStaticMesh* LoadedMesh = LoadObject<UStaticMesh>(nullptr, *Entry.AssetPath);
	//	if (!LoadedMesh)
	//	{
	//		UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("Rock asset missing, skip: %s"), *Entry.AssetPath);
	//		continue;
	//	}
	//	const auto MeshFactory = PlacementSubsystem->FindAssetFactoryFromAssetData(FAssetData(LoadedMesh));
	//	if (!MeshFactory)
	//	{
	//		continue;
	//	}
	//	TSharedRef<FPlaceableItem> Item = MakeShared<FPlaceableItem>(
	//		MeshFactory,
	//		FAssetData(LoadedMesh),
	//		TOptional<int32>((EntryIndex + 1) * 10));
	//	TOptional<FPlacementModeID> ItemID = PlacementMode.RegisterPlaceableItem(NativePlacementCategoryName, Item);
	//	if (ItemID.IsSet())
	//	{
	//		PlacementItemIDs.Add(ItemID.GetValue());
	//	}
	//}
	//// 2026.12.10 Lee end

	/** @brief メッシュ分類を標準の配置カテゴリへ対応付けるための登録情報。 */
	struct FKindCategorySpec
	{
		/** @brief このカテゴリに並べるメッシュの分類。 */
		LeeMeshKind::EKind Kind;
		/** @brief 登録と解除に用いるカテゴリの識別名。 */
		FName Handle;
		/** @brief 配置パネルに表示する名称。 */
		FText DisplayName;
		/** @brief 配置カテゴリを識別する固有の文字列。 */
		FString Tag;
		/** @brief 配置パネル内のカテゴリの表示順。 */
		int32 SortOrder;
	};

	const FKindCategorySpec Specs[] = {
		{ LeeMeshKind::EKind::Platform,   FName(TEXT("LeeSplitClimbPlatforms")),   NSLOCTEXT("SplitClimbMapEditor", "PlacementCatPlatform",   "SplitClimb 平台"), TEXT("SplitClimbPlatforms"),   90 },
		{ LeeMeshKind::EKind::Wall,       FName(TEXT("LeeSplitClimbWalls")),       NSLOCTEXT("SplitClimbMapEditor", "PlacementCatWall",       "SplitClimb 岩壁"), TEXT("SplitClimbWalls"),       91 },
		{ LeeMeshKind::EKind::Hold,       FName(TEXT("LeeSplitClimbHolds")),       NSLOCTEXT("SplitClimbMapEditor", "PlacementCatHold",       "SplitClimb 抓点"), TEXT("SplitClimbHolds"),       92 },
		{ LeeMeshKind::EKind::Decoration, FName(TEXT("LeeSplitClimbDecorations")), NSLOCTEXT("SplitClimbMapEditor", "PlacementCatDecoration", "SplitClimb 装饰"), TEXT("SplitClimbDecorations"), 93 },
	};

	for (const FKindCategorySpec& Spec : Specs)
	{
		FPlacementCategoryInfo CategoryInfo(
			Spec.DisplayName,
			Spec.Handle,
			Spec.Tag,
			Spec.SortOrder,
			/*bSortable*/ true);
		if (!PlacementMode.RegisterPlacementCategory(CategoryInfo))
		{
			UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("RegisterPlacementCategory failed: %s"), *Spec.Handle.ToString());
			continue;
		}
		PlacementCategoryHandles.Add(Spec.Handle);

		const TArray<FSoftObjectPath> MeshPaths = LeeMeshKind::GetMeshesOfKind(Spec.Kind);
		for (int32 EntryIndex = 0; EntryIndex < MeshPaths.Num(); ++EntryIndex)
		{
			const FString AssetPath = MeshPaths[EntryIndex].ToString();
			UStaticMesh* LoadedMesh = LoadObject<UStaticMesh>(nullptr, *AssetPath);
			if (!LoadedMesh)
			{
				UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("Rock asset missing, skip: %s"), *AssetPath);
				continue;
			}
			const auto MeshFactory = PlacementSubsystem->FindAssetFactoryFromAssetData(FAssetData(LoadedMesh));
			if (!MeshFactory)
			{
				continue;
			}
			TSharedRef<FPlaceableItem> Item = MakeShared<FPlaceableItem>(
				MeshFactory,
				FAssetData(LoadedMesh),
				TOptional<int32>((EntryIndex + 1) * 10));
			TOptional<FPlacementModeID> ItemID = PlacementMode.RegisterPlaceableItem(Spec.Handle, Item);
			if (ItemID.IsSet())
			{
				PlacementItemIDs.Add(ItemID.GetValue());
			}
		}

		PlacementMode.RegenerateItemsForCategory(Spec.Handle);
	}
	// 2026.12.11 Lee end
	// 2026.11.19 Lee start
	UE_LOG(LogLeeSplitClimbMapEditor, Log, TEXT("Registered %d rock placement items"), PlacementItemIDs.Num());
	// 2026.11.19 Lee end
}

/** @brief 登録済みの配置項目とカテゴリを取り除く。 */
void FLeeSplitClimbMapEditorModule::UnregisterNativePlacement()
{
	// 2026.12.11 Lee start
	// 4 分類カテゴリ配列に対応する登録解除へ拡張する。元のコードは消さない
	//if (PlacementCategoryHandle == NAME_None)
	//{
	//	return;
	//}
	if (PlacementCategoryHandles.IsEmpty() && PlacementCategoryHandle == NAME_None)
	{
		return;
	}

	// シャットダウン順序によって PlacementMode が既に unload されている場合は触らない
	if (!IPlacementModeModule::IsAvailable())
	{
		PlacementItemIDs.Reset();
		PlacementCategoryHandles.Reset();
		PlacementCategoryHandle = NAME_None;
		return;
	}

	IPlacementModeModule& PlacementMode = IPlacementModeModule::Get();
	for (int32 Index = PlacementItemIDs.Num() - 1; Index >= 0; --Index)
	{
		PlacementMode.UnregisterPlaceableItem(PlacementItemIDs[Index]);
	}
	PlacementItemIDs.Reset();
	//PlacementMode.UnregisterPlacementCategory(PlacementCategoryHandle);
	for (int32 CatIdx = PlacementCategoryHandles.Num() - 1; CatIdx >= 0; --CatIdx)
	{
		PlacementMode.UnregisterPlacementCategory(PlacementCategoryHandles[CatIdx]);
	}
	PlacementCategoryHandles.Reset();
	PlacementCategoryHandle = NAME_None;
}

/** @brief 分類マッピングの変更を標準の配置一覧に反映する。 */
void FLeeSplitClimbMapEditorModule::RefreshNativePlacement()
{
	if (!GEditor || IsEngineExitRequested())
	{
		return;
	}
	UnregisterNativePlacement();
	RegisterNativePlacement();
}
// 2026.12.11 Lee end

// 2026.11.25 Lee start
/** @brief PIE ワールドのポストアクタ tick 通知を受け、抓点デバッグ補助輪の描画を行う。
 *
 *  @param World        tick を終えたワールド
 *  @param TickType     ワールドの tick 種別（使用しない）
 *  @param DeltaSeconds 前フレームからの経過時間（使用しない）
 */
void FLeeSplitClimbMapEditorModule::HandleWorldPostActorTick(UWorld* World, ELevelTick /*TickType*/, float /*DeltaSeconds*/)
{
	// PIE ワールドのみ対象（エディタ編集ワールドには描画しない。
	// 攀爬キャラクター不在の PIE も対象に含める）
	if (!World || World->WorldType != EWorldType::PIE)
	{
		return;
	}

	// 専用サーバーでは描画しない（描画済みのローカルクライアントへの転送を避ける）
	if (World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// コンソール変数 splitclimb.DebugGrabHolds が 0 のときは何も描かない
	if (CVarDebugGrabHolds.GetValueOnGameThread() <= 0)
	{
		return;
	}

	DrawGrabHoldDebug(World);
}

// 2026.12.02 Lee start
/** @brief クエリ可能な抓点（BP_ClimbHold 生成クラスとその子クラス）の烘焙済み攀爬面の実三角形を
 *        DrawDebugMesh で塗り潰し描画する（旧 補助輪（楕円）と四隅マークは描かない）。
 *
 *        頂点は LeeClimbSurfaceBake が生成した UProceduralMeshComponent のセクション
 *        （盒体局所座標）をワールドへ変換し、盒体外向きへ僅かに持ち上げて岩面との
 *        同面重なり（ちらつき）を避ける。非一様スケールは変換で、ミラー（行列式 < 0）は
 *        三角形の周回方向の入れ替えで吸収する。
 *
 *        毎フレームの非永続描画で、停止後に痕を残さない。深度テストは通常の
 *        ワールド優先度（SDPG_World）で、裏面や他の岩体に隠れた部分は隠れる。
 *
 *  @param World 描画対象の PIE ワールド
 */
// 元のコードは消さない
///** @brief クエリ可能な抓点（BP_ClimbHold 生成クラスとその子クラス）の正面へ補助輪と四隅マークを描画する。
// *
// *        毎フレームの非永続描画で、停止後に痕を残さない。深度テストは通常の
// *        ワールド優先度（SDPG_World）で、裏面や他の岩体に隠れた部分は隠れる。
// *
// *  @param World 描画対象の PIE ワールド
// */
// 2026.12.02 Lee end
void FLeeSplitClimbMapEditorModule::DrawGrabHoldDebug(UWorld* World)
{
	// 毎フレームのアセットロードや全 Actor 走査を避ける：BP 生成クラスの
	// オブジェクトパス（LeeMapEditor::HoldBlueprintPath + "_C"）を FindObject でのみ解決する。
	// PIE の Actor は外部生成クラスを参照するため、インスタンスが存在すれば
	// クラスは必ずロード済み。見つからない（抓点未配置・BP 未ロード）場合は描画せず終わる
	const FString GeneratedClassPath = LeeMapEditor::HoldBlueprintPath + TEXT("_C");
	UClass* HoldClass = FindObject<UClass>(nullptr, *GeneratedClassPath);
	if (!HoldClass
		|| HoldClass->HasAnyClassFlags(CLASS_Abstract)
		|| !HoldClass->IsChildOf(AActor::StaticClass()))
	{
		return;
	}

	// 生成クラスで限定したイテレータ（子クラスも含む）
	for (TActorIterator<AActor> It(World, HoldClass); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor || Actor->IsPendingKillPending() || Actor->HasAnyFlags(RF_ArchetypeObject | RF_ClassDefaultObject))
		{
			continue;
		}

		// 真のルート UBoxComponent を持つこと（TriggerBox 由来の実配置盒体）
		UBoxComponent* BoxComp = Cast<UBoxComponent>(Actor->GetRootComponent());
		if (!BoxComp)
		{
			continue;
		}

		// 2026.12.01 李奕勋 start
		// 有効な抓点のみ描く：Actor のコリジョン有効・コンポーネント登録済み・
		// クエリ衝突有効・Climbable（ECC_GameTraceChannel1）を Ignore（新約定：盒体は圈選専用で、
		// Climbable は烘焙済みの真实岩面が担当する）。
		// 旧約定（盒体 Block）のまま迁移（splitclimb.BakeClimbSurfaces）前の抓点は描かない。
		// GripStrong / GripWeak タグは要求しない（無タグの有効抓点を落とさない）。
		// 元のコードは消さない
		//if (!Actor->GetActorEnableCollision()
		//	|| !BoxComp->IsRegistered()
		//	|| !BoxComp->IsQueryCollisionEnabled()
		//	|| BoxComp->GetCollisionResponseToChannel(ECC_GameTraceChannel1) != ECR_Block)
		//{
		//	continue;
		//}
		if (!Actor->GetActorEnableCollision()
			|| !BoxComp->IsRegistered()
			|| !BoxComp->IsQueryCollisionEnabled()
			|| BoxComp->GetCollisionResponseToChannel(ECC_GameTraceChannel1) != ECR_Ignore)
		{
			continue;
		}

		// 生成面（LeeClimbSurfaceBake::FindSurface の戻り値・岩体原件ではない）が
		// 存在し、登録済み・クエリ有効・Climbable を Block する場合のみ描く。
		// 盒体だけ Ignore でも生成面が無い／クエリ不能な抓点は攀爬クエリが通らないため
		// 補助輪を出さない（未烘焙・迁移漏れの抓点を様子見で排除する）
		// 2026.12.02 Lee start
		// 以降でセクション頂点・インデックスを読むため UProceduralMeshComponent へ受け直す
		// （Cast 失敗は nullptr となり、下の判定で描画対象から除外される）。元のコードは消さない
		//UPrimitiveComponent* GeneratedSurface = LeeClimbSurfaceBake::FindSurface(Actor);
		// 2026.12.05 李奕勋 start
		//UProceduralMeshComponent* GeneratedSurface = Cast<UProceduralMeshComponent>(LeeClimbSurfaceBake::FindSurface(Actor));
		UProceduralMeshComponent* GeneratedSurface = LeeClimbSurfaceBake::FindPlane(Actor);
		// 2026.12.05 李奕勋 end
		// 2026.12.02 Lee end
		if (!GeneratedSurface
			|| !GeneratedSurface->IsRegistered()
			|| !GeneratedSurface->IsQueryCollisionEnabled()
			|| GeneratedSurface->GetCollisionResponseToChannel(ECC_GameTraceChannel1) != ECR_Block)
		{
			continue;
		}
		// 2026.12.01 李奕勋 end

		// 2026.12.02 Lee start
		// 旧描画（盒体正面の楕円と四隅マーク）は烘焙済み三角面の塗り潰しへ置き換えた。元のコードは消さない
		// 盒体の実変換・実寸法を使う。半寸法はスケール込みで X=幅, Y=厚さ（+Y が外向き法線）, Z=高さ
		//const FTransform BoxTransform = BoxComp->GetComponentTransform();
		//const FVector HalfExtent = BoxComp->GetScaledBoxExtent();
		//const double RadiusX = FMath::Abs(HalfExtent.X);
		//const double RadiusZ = FMath::Abs(HalfExtent.Z);
		//if (RadiusX <= 0.0 || RadiusZ <= 0.0)
		//{
		//	continue;
		//}
		// 2026.12.02 Lee end

		// 2026.12.02 Lee start
		//const FVector AxisX = BoxTransform.GetUnitAxis(EAxis::X);
		//const FVector AxisY = BoxTransform.GetUnitAxis(EAxis::Y);
		//const FVector AxisZ = BoxTransform.GetUnitAxis(EAxis::Z);
		// 2026.12.02 Lee end

		// 正面（ローカル +Y 面）の中心：盒体中心 + 法線方向へ厚み半分 + 軽微なリフト
		// （岩面や盒体面との同面重なりを避ける）
		// 2026.12.02 Lee start
		//const FVector FaceCenter = BoxTransform.GetTranslation()
		//	+ AxisY * (FMath::Abs(HalfExtent.Y) + GrabHoldDebugLiftCm);
		// 2026.12.02 Lee end

		// 正面の X/Z 半寸法に沿った楕円を短線分の連なりで描く
		// 2026.12.02 Lee start
		//FVector PrevPoint = FaceCenter + AxisX * RadiusX;
		//for (int32 Segment = 1; Segment <= GrabHoldDebugSegments; ++Segment)
		//{
		//	const double Theta = static_cast<double>(Segment) / GrabHoldDebugSegments * (2.0 * PI);
		//	const FVector Point = FaceCenter
		//		+ AxisX * (RadiusX * FMath::Cos(Theta))
		//		+ AxisZ * (RadiusZ * FMath::Sin(Theta));
		//	DrawDebugLine(World, PrevPoint, Point, GrabHoldDebugColor,
		//		/*bPersistent*/ false, /*LifeTime*/ 0.f, /*DepthPriority*/ SDPG_World, /*Thickness*/ GrabHoldDebugThickness);
		//	PrevPoint = Point;
		//}
		// 2026.12.02 Lee end

		// 矩形の実四隅に内側向きの短い直角マークを描く（内外の角範囲を明確にする）
		// 2026.12.02 Lee start
		//const double MarkLenX = FMath::Min(RadiusX * 0.35, GrabHoldDebugMarkLenCm);
		//const double MarkLenZ = FMath::Min(RadiusZ * 0.35, GrabHoldDebugMarkLenCm);
		//for (int32 SignX = -1; SignX <= 1; SignX += 2)
		//{
		//	for (int32 SignZ = -1; SignZ <= 1; SignZ += 2)
		//	{
		//		const FVector Corner = FaceCenter
		//			+ AxisX * (RadiusX * SignX)
		//			+ AxisZ * (RadiusZ * SignZ);
		//		const FVector InnerX = Corner - AxisX * (MarkLenX * SignX);
		//		const FVector InnerZ = Corner - AxisZ * (MarkLenZ * SignZ);
		//		DrawDebugLine(World, Corner, InnerX, GrabHoldDebugColor,
		//			/*bPersistent*/ false, /*LifeTime*/ 0.f, /*DepthPriority*/ SDPG_World, /*Thickness*/ GrabHoldDebugThickness);
		//		DrawDebugLine(World, Corner, InnerZ, GrabHoldDebugColor,
		//			/*bPersistent*/ false, /*LifeTime*/ 0.f, /*DepthPriority*/ SDPG_World, /*Thickness*/ GrabHoldDebugThickness);
		//	}
		//}
		// 2026.12.02 Lee end

		// 2026.12.02 Lee start
		// 盒体の外向き：ローカル +Y をスケール込みで変換してから正規化する。
		// TransformVector はスケール符号（Y 軸ミラー）を反映するため、負スケールでも実際の外向きに沿う
		// （GetUnitAxis は回転のみで符号を失うため使わない）
		// 2026.12.05 李奕勋 start
		//const FTransform BoxTransform = BoxComp->GetComponentTransform();
		//const FVector OutwardDir = BoxTransform.TransformVector(FVector::YAxisVector).GetSafeNormal();
		const FVector OutwardDir = -FVector::XAxisVector;
		// 2026.12.05 李奕勋 end

		// 生成面の頂点は生成面コンポーネントの局所空間（盒体へ恒等アタッチ）で保持されているため、
		// 生成面自身のコンポーネント変換でワールドへ変換する（非一様スケール・ミラー込み）
		const FTransform SurfaceTransform = GeneratedSurface->GetComponentTransform();
		// ミラー（線形部の行列式 < 0）ではワールド空間で周回方向が反転するため、
		// 各三角形の後ろ 2 インデックスを入れ替えて表面（外向き）を描画側へ向ける
		const bool bFlipWinding = SurfaceTransform.ToMatrixWithScale().Determinant() < 0.0;

		// 全セクションを走査し、烘焙済みの実三角形（クエリに使われる面そのもの）を塗り潰す。
		// 配列はセクション間で再利用し、毎フレームの再確保を避ける
		TArray<FVector> Vertices;
		TArray<int32> Indices;
		const int32 NumSections = GeneratedSurface->GetNumSections();
		for (int32 SectionIndex = 0; SectionIndex < NumSections; ++SectionIndex)
		{
			const FProcMeshSection* Section = GeneratedSurface->GetProcMeshSection(SectionIndex);
			if (!Section || Section->ProcVertexBuffer.Num() == 0 || Section->ProcIndexBuffer.Num() < 3)
			{
				continue;
			}

			// 頂点：局所 → ワールド変換後、盒体外向きへ僅かに持ち上げる（岩面との同面重なりによるちらつき防止）
			const int32 NumVerts = Section->ProcVertexBuffer.Num();
			Vertices.Reset();
			Vertices.Reserve(NumVerts);
			for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
			{
				Vertices.Add(SurfaceTransform.TransformPosition(Vertex.Position) + OutwardDir * GrabHoldDebugSurfaceOffsetCm);
			}

			// インデックス：uint32 → int32。範囲外を含む三角形は描画側の参照違反を避けるため捨てる。
			// ミラー時は (0,1,2) を (0,2,1) へ入れ替える
			const TArray<uint32>& SrcIndices = Section->ProcIndexBuffer;
			Indices.Reset();
			Indices.Reserve(SrcIndices.Num());
			for (int32 Base = 0; Base + 2 < SrcIndices.Num(); Base += 3)
			{
				const int32 I0 = static_cast<int32>(SrcIndices[Base]);
				const int32 I1 = static_cast<int32>(SrcIndices[Base + 1]);
				const int32 I2 = static_cast<int32>(SrcIndices[Base + 2]);
				if (I0 < 0 || I0 >= NumVerts || I1 < 0 || I1 >= NumVerts || I2 < 0 || I2 >= NumVerts)
				{
					continue;
				}
				Indices.Add(I0);
				Indices.Add(bFlipWinding ? I2 : I1);
				Indices.Add(bFlipWinding ? I1 : I2);
			}
			if (Indices.Num() == 0)
			{
				continue;
			}

			// 塗り潰し描画：非永続・寿命 0（毎フレーム再描画、停止後に痕を残さない）、
			// 深度はワールド優先度（SDPG_World）で岩体に隠れる部分は隠れる
			DrawDebugMesh(World, Vertices, Indices, GrabHoldDebugColor,
				/*bPersistent*/ false, /*LifeTime*/ 0.f, /*DepthPriority*/ SDPG_World);
		}
		// 2026.12.02 Lee end
	}
}
// 2026.11.25 Lee end

// 2026.12.01 李奕勋 start
namespace
{
	/**
	 * @brief コンソールコマンド splitclimb.BakeClimbSurfaces の実体。
	 *        現在のエディタ編集ワールドの既存抓点を対象に、貼附先岩体
	 *        （ルート盒体の AttachParent・静的メッシュ）をソースとして
	 *        LeeClimbSurfaceBake::Bake で攀爬面を再烘焙する。
	 *        無効ソース（懸空・非静的メッシュ）は Bake 前に拒否する。
	 *        レベルの自動保存は行わない（保存はユーザー操作）。逐点と集計をログへ出す。
	 */
	void LeeBakeClimbSurfacesCommand()
	{
	// 2026.12.05 李奕勋 start
	// レベルの全抓点を抓握平面（固定 X）へ再烘焙する。
	// 実体はツール（RebakeLevelGripPlane）に集約し、平面 X の決定（保存済みの値を優先）、貼附先岩体の再クリップ、
	// 岩体が無い抓点の保存済み裁切面への退避、逐点ログと集計を一括で行う。
	// 単一のトランザクションで実行し、レベルの自動保存は行わない。
	// 旧実装（貼附先岩体で 1 抓点ずつ烘焙するループ）は下にコメントで残す。元のコードは消さない
	const FString Summary = GetLeeSplitClimbMapEditorTool()->RebakeLevelGripPlane();
	UE_LOG(LogLeeSplitClimbMapEditor, Log, TEXT("[BakeClimbSurfaces] %s"), *Summary);
	//UWorld* World = GLevelEditorModeTools().GetWorld();
	//if (!World || !World->IsEditorWorld())
	//{
	//	UE_LOG(LogLeeSplitClimbMapEditor, Warning,
	//		TEXT("[BakeClimbSurfaces] 没有可用的编辑世界，请在关卡编辑器中打开目标关卡后重试"));
	//	return;
	//}

	//// 共有ツール実体の抓点一覧（IsHoldActor 判定込み）をそのまま使う
	//const TArray<AActor*> Holds = GetLeeSplitClimbMapEditorTool()->CollectHoldActors();
	//if (Holds.Num() == 0)
	//{
	//	UE_LOG(LogLeeSplitClimbMapEditor, Warning,
	//		TEXT("[BakeClimbSurfaces] 当前关卡没有抓点，无需烘焙"));
	//	return;
	//}

	//UE_LOG(LogLeeSplitClimbMapEditor, Log,
	//	TEXT("[BakeClimbSurfaces] 开始：世界 %s，抓点 %d 个"),
	//	*World->GetName(), Holds.Num());

	//int32 OkCount = 0;
	//int32 FailCount = 0;
	//for (AActor* Hold : Holds)
	//{
	//	if (!Hold || Hold->IsPendingKillPending())
	//	{
	//		continue;
	//	}

	//	FString Message;
	//	// 一括コマンドの烘焙ソースは「抓点の貼附先岩体」（ルート盒体の AttachParent）を
	//	// 静的メッシュコンポーネントへ変換したものに限る。
	//	// FindSurface の生成面（UProceduralMeshComponent）は岩体原件ではないためソースに使わない
	//	UStaticMeshComponent* Rock = Hold->GetRootComponent()
	//		? Cast<UStaticMeshComponent>(Hold->GetRootComponent()->GetAttachParent())
	//		: nullptr;
	//	if (!Rock)
	//	{
	//		++FailCount;
	//		// 無効ソースは変更前に拒否する（旧生成面の残留を防ぐ）。握り潰さず明確に告知する
	//		UE_LOG(LogLeeSplitClimbMapEditor, Warning,
	//			TEXT("[BakeClimbSurfaces] %s（%s）：无有效贴附静态网格，已拒绝烘焙（抓点悬空或贴附对象不是静态网格岩体）"),
	//			*Hold->GetName(), *Hold->GetActorLabel());
	//		continue;
	//	}

	//	if (LeeClimbSurfaceBake::Bake(Hold, Rock, Message))
	//	{
	//		++OkCount;
	//		UE_LOG(LogLeeSplitClimbMapEditor, Log,
	//			TEXT("[BakeClimbSurfaces] %s（%s）：岩体 %s / %s，%s"),
	//			*Hold->GetName(), *Hold->GetActorLabel(),
	//			Rock->GetOwner() ? *Rock->GetOwner()->GetActorLabel() : TEXT("?"),
	//			*Rock->GetName(), *Message);
	//	}
	//	else
	//	{
	//		++FailCount;
	//		UE_LOG(LogLeeSplitClimbMapEditor, Warning,
	//			TEXT("[BakeClimbSurfaces] %s（%s）：烘焙被拒绝，%s"),
	//			*Hold->GetName(), *Hold->GetActorLabel(), *Message);
	//	}
	//}

	//UE_LOG(LogLeeSplitClimbMapEditor, Log,
	//	TEXT("[BakeClimbSurfaces] 完成：成功 %d，失败 %d。关卡未自动保存，请确认日志后手动保存"),
	//	OkCount, FailCount);
	// 2026.12.05 李奕勋 end
	}

	/** @brief splitclimb.BakeClimbSurfaces の登録（開発用エディタコマンド）。 */
	FAutoConsoleCommand GCmdLeeBakeClimbSurfaces(
		TEXT("splitclimb.BakeClimbSurfaces"),
		TEXT("对当前编辑世界已有抓点与贴附岩体重新烘焙攀爬面（逐点日志与汇总，不自动保存关卡）"),
		FConsoleCommandDelegate::CreateStatic(LeeBakeClimbSurfacesCommand));
}
// 2026.12.01 李奕勋 end
// 2026.12.18 李奕勋 end
