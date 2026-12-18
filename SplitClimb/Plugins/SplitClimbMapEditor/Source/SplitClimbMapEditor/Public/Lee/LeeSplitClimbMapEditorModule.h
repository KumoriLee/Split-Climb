// 2026.12.18 李奕勋 start
#pragma once

#include "CoreMinimal.h"
// 2026.11.25 Lee start
#include "Engine/World.h"
// 2026.11.25 Lee end
#include "Framework/Docking/TabManager.h"
#include "Modules/ModuleManager.h"
#include "Templates/SharedPointer.h"
#include "Widgets/Docking/SDockTab.h"

class FLeeMapEditorTool;
class FPlacementModeID;

/** @brief SplitClimb マップエディタプラグインのログカテゴリ。 */
DECLARE_LOG_CATEGORY_EXTERN(LogLeeSplitClimbMapEditor, Log, All);

/**
 * @brief SplitClimb 用マップエディタプラグインモジュール（エディタ専用）。
 *
 *        エディタモードの登録・ドッキングパネル（タブ）の提供・メニュー項目の拡張・
 *        原生配置（Place Actors パネル）カテゴリとアイテムの登録/解除を行う。
 *        ゲームモジュール（SplitClimb）への依存は持たない。
 */
class FLeeSplitClimbMapEditorModule : public IModuleInterface
{
public:
	//~ IModuleInterface
	/** @brief モード、タブ、配置カテゴリと各種通知の購読を登録する。 */
	virtual void StartupModule() override;
	/** @brief 登録したエディタ機能と通知を解除して共有ツールを解放する。 */
	virtual void ShutdownModule() override;

	/// @return モジュールが所有する編集ツールへの共有参照。
	/** @brief ツール実体（配置状態・パラメータの保持者）を返す。 */
	TSharedRef<FLeeMapEditorTool> GetTool() const;

private:
	/// @param InSpawnArgs タブを開いた時の生成引数。
	/// @return マップ編集パネルを格納したタブ。
	/** @brief パネルタブを生成する。 */
	TSharedRef<SDockTab> SpawnPanelTab(const FSpawnTabArgs& InSpawnArgs);

	/** @brief パネルタブを前面に開く。 */
	void OpenPanelTab();

	/** @brief ToolMenus の起動後にメニュー項目の拡張と原生配置登録を行う。 */
	void RegisterMenus();

	/** @brief Place Actors パネルへ「SplitClimb 岩石」カテゴリと実在 4 アセットを登録する。 */
	void RegisterNativePlacement();

	/** @brief 原生配置カテゴリとアイテムの登録を解除する。 */
	void UnregisterNativePlacement();

	// 2026.12.11 Lee start
	/** @brief メッシュ分類マッピング更新時に Place Actors の 4 分類を再登録する。 */
	void RefreshNativePlacement();
	// 2026.12.11 Lee end

	// 2026.11.25 Lee start
	/// @param World 対象マップのワールド。
	/// @param TickType このフレームの更新種別。
	/// @param DeltaSeconds 前回の更新からの経過秒数。
	/** @brief PIE ワールドのポストアクタ tick で抓点デバッグ補助輪の描画を行う。 */
	void HandleWorldPostActorTick(UWorld* World, ELevelTick TickType, float DeltaSeconds);

	/// @param World 対象マップのワールド。
	/** @brief クエリ可能な抓点（BP_ClimbHold 生成クラスとその子クラス）の正面へ補助輪を描画する。 */
	void DrawGrabHoldDebug(UWorld* World);
	// 2026.11.25 Lee end

	/** @brief ツール実体。 */
	TSharedPtr<FLeeMapEditorTool> ToolInstance;

	/** @brief ToolMenus 起動コールバックのハンドル。 */
	FDelegateHandle ToolMenusStartupHandle;
	// 2026.11.19 Lee start
	/** @brief エディタ初期化完了通知の解除用ハンドル。 */
	FDelegateHandle EditorInitializedHandle;
	// 2026.11.19 Lee end
	// 2026.12.05 李奕勋 start
	/** @brief 描画専用編集モードを地図切り替え後に復帰する通知のハンドル。 */
	FDelegateHandle GripPlaneMapOpenedHandle;
	// 2026.12.05 李奕勋 end
	// 2026.11.25 Lee start
	/** @brief OnWorldPostActorTick 通知の解除用ハンドル。 */
	FDelegateHandle WorldPostActorTickHandle;
	// 2026.11.25 Lee end

	/** @brief 登録した原生配置アイテムの ID（登録解除用）。 */
	TArray<FPlacementModeID> PlacementItemIDs;

	/** @brief 原生配置カテゴリのハンドル名。 */
	FName PlacementCategoryHandle;

	// 2026.12.11 Lee start
	/** @brief 4 分類（平台・岩壁・抓点・装飾）の原生配置カテゴリハンドル群。 */
	TArray<FName> PlacementCategoryHandles;

	/** @brief OnNewActorsDropped 通知の解除用ハンドル（ドロップ時の自動分類・既定衝突付与）。 */
	FDelegateHandle NewActorsDroppedHandle;

	/** @brief メッシュ分類マッピング変更通知の解除用ハンドル。 */
	FDelegateHandle MeshKindMappingChangedHandle;
	// 2026.12.11 Lee end
};

/// @return パネルとモードが共有するツールへの参照。
/** @brief モジュールの共有ツール実体を取得する（モード生成時に使用）。 */
SPLITCLIMBMAPEDITOR_API TSharedRef<FLeeMapEditorTool> GetLeeSplitClimbMapEditorTool();
// 2026.12.18 李奕勋 end
