#pragma once
// 2026.12.18 李奕勋 start

#include "CoreMinimal.h"
// 2026.12.05 李奕勋 start
// 抓握区块の ID（FGuid）と既定深度（TOptional<double>）の保持に使う
#include "Misc/Guid.h"
#include "Misc/Optional.h"
// FSelfRegisteringEditorUndoClient の継承に完全型が必要（cpp 側から移動）
#include "EditorUndoClient.h"
#include "Math/Box2D.h"
// 2026.12.05 李奕勋 end
#include "UObject/GCObject.h"
#include "Templates/SharedPointer.h"

#include "Lee/LeeMapEditorTypes.h"

class FCanvas;
class FEditorViewportClient;
class FPrimitiveDrawInterface;
class FSceneView;
class FViewport;
class HHitProxy;
class UBoxComponent;
class UBlueprint;
class UStaticMesh;
// 2026.12.01 李奕勋 start
class UStaticMeshComponent;
// 2026.12.01 李奕勋 end
// 2026.12.05 李奕勋 start
// 抓握平面（固定 X 平面）の読み取りと、原生ツールによる変換変更の受信に使う
class UProceduralMeshComponent;
struct FPropertyChangedEvent;
// 2026.12.05 李奕勋 end
struct FViewportClick;
struct FLeeRockAssetEntry;
// 2026.12.10 Lee start
struct FAssetData;
// 2026.12.10 Lee end

/**
 * @brief SplitClimb マップエディタツールの本体。配置状態・パラメータ・測量・検査・適用を管理する。
 *
 *        プレビューはアクタを一切レベルへ生成せず、モードの Render / DrawHUD による描画のみで行う。
 *        レベルへの生成・変更は Apply 実行時のみ、単一のトランザクションとして行う。
 */
// 2026.12.05 李奕勋 start
//class FLeeMapEditorTool : public FGCObject, public TSharedFromThis<FLeeMapEditorTool>
// Undo/Redo 後に視口・パネル・旧検査結果を更新するため、エディタ Undo クライアントとして自己登録する
class FLeeMapEditorTool : public FGCObject, public FSelfRegisteringEditorUndoClient, public TSharedFromThis<FLeeMapEditorTool>
// 2026.12.05 李奕勋 end
{
public:
	/** @brief コンストラクタ。切図・PIE イベントを購読する。 */
	FLeeMapEditorTool();

	/** @brief デストラクタ。イベント購読を解除する。 */
	virtual ~FLeeMapEditorTool() override;

	//~ FGCObject
	/**
	 * @brief ツールが保持するブループリントと装飾メッシュを参照収集に登録する。
	 * @param Collector ガベージコレクション用の参照収集先。
	 */
	virtual void AddReferencedObjects(FReferenceCollector& Collector) override;
	/**
	 * @brief 参照元の追跡に使うツール名を取得する。
	 * @return ガベージコレクション時の識別名。
	 */
	virtual FString GetReferencerName() const override
	{
		return TEXT("FLeeMapEditorTool");
	}

	// 2026.12.05 李奕勋 start
	//~ FEditorUndoClient（FSelfRegisteringEditorUndoClient 経由で自動登録）
	/// @param bSuccess 操作が成功した場合は true。
	/** @brief Undo 実行後：無効参照の掃除・旧検査結果の破棄・視口とパネルの更新。 */
	virtual void PostUndo(bool bSuccess) override;

	/// @param bSuccess 操作が成功した場合は true。
	/** @brief Redo 実行後：PostUndo と同じ更新を行う。 */
	virtual void PostRedo(bool bSuccess) override;
	// 2026.12.05 李奕勋 end

	/** @brief 状態変化通知（パネル UI の更新用）。 */
	FLeeToolStateChanged OnStateChanged;

	// ---------------------------------------------------------------
	// モード連携
	// ---------------------------------------------------------------

	/** @brief モードが有効になったときに呼ばれる。 */
	void OnModeEntered();

	/** @brief モードが無効になったときに呼ばれる。 */
	void OnModeExited();

	/// @return 配置モードが有効なら true。
	/** @brief 現在エディタモードが有効か。 */
	bool IsModeActive() const { return bModeActive; }

	/// @param bArmed ビューポートでの配置操作を受け付けるか。
	/** @brief ツールパネルから配置ツールの有効/無効を切り替える。 */
	void SetArmed(bool bArmed);

	/// @return 配置またはドラッグの操作中なら true。
	/** @brief モード有効中にクリックやドラッグをツールが処理中か（マーキー選択抑止用）。 */
	bool IsEngaged() const;

	// ---------------------------------------------------------------
	// パラメータ
	// ---------------------------------------------------------------

	// 2026.12.05 李奕勋 start
	/// @param InKind ホールドまたは装飾の配置種別。
	/** @brief 配置種別（抓点 / 岩体 / 装飾モデル）を設定する。 */
	///** @brief 配置種別（抓点 / 岩体）を設定する。 */←元のコードは消さない
	// 2026.12.05 李奕勋 end
	void SetPlacementKind(LeeMapEditor::ELeePlacementKind InKind);

	/**
	 * @brief 現在どの配置操作を選んでいるか調べる。
	 * @return ホールドまたは装飾の種別。
	 */
	LeeMapEditor::ELeePlacementKind GetPlacementKind() const { return PlacementKind; }

	/// @param InType ホールドの強度区分。
	/** @brief 抓点の強弱を切り替える。現在の寸法は保持する。 */
	void SetHoldType(LeeMapEditor::ELeeHoldType InType);

	/**
	 * @brief 現在のホールドの強度設定を調べる。
	 * @return 選択中の強度区分。
	 */
	LeeMapEditor::ELeeHoldType GetHoldType() const { return HoldType; }

	/** @brief 現在の強弱に対応する既定寸法へ戻す。 */
	void RestorePresetSize();

	/// @param InStep 接線方向の調整幅（cm）。
	/** @brief 接線ステップ（cm）を設定する。 */
	void SetStepCm(double InStep);

	/**
	 * @brief 接線に沿った移動の刻み幅を調べる。
	 * @return 一段階の移動量（cm）。
	 */
	double GetStepCm() const { return StepCm; }

	/// @param InValue 入力欄の値（cm）。
	/** @brief 接線横方向オフセット（cm）。 */
	void SetOffsetU(double InValue);

	/**
	 * @brief 横方向の接線に沿った移動量を取得する。
	 * @return 基準点からの U 方向の距離（cm）。
	 */
	double GetOffsetU() const { return OffsetU; }

	/// @param InValue 入力欄の値（cm）。
	/** @brief 接線縦方向オフセット（cm）。 */
	void SetOffsetV(double InValue);

	/**
	 * @brief 縦方向の接線に沿った移動量を取得する。
	 * @return 基準点からの V 方向の距離（cm）。
	 */
	double GetOffsetV() const { return OffsetV; }

	/// @param InValue 法線回りの回転角（度）。
	/** @brief 法線回り回転角（度）。 */
	void SetAngleDeg(double InValue);

	/**
	 * @brief 接触面に対する姿勢の調整量を取得する。
	 * @return 法線回りの回転角（度）。
	 */
	double GetAngleDeg() const { return AngleDeg; }

	/// @param InValue 入力欄の値（cm）。
	/** @brief 面から外へのオフセット（cm）。 */
	void SetOffsetN(double InValue);

	/**
	 * @brief 面から離す方向の調整量を取得する。
	 * @return 法線方向の符号付き距離（cm）。
	 */
	double GetOffsetN() const { return OffsetN; }

	/// @param InSize ホールドの幅、厚み、高さの全寸法（cm）。
	/** @brief 全寸法（幅 X × 厚さ Y × 高さ Z、cm）を設定する。 */
	void SetSize(const FVector& InSize);

	/**
	 * @brief 現在のホールドの寸法を取得する。
	 * @return 幅、厚み、高さの全寸法（cm）。
	 */
	const FVector& GetSize() const { return Size; }

	/// @param InValue 入力欄の値（cm）。
	/** @brief 幅（X）を設定する。 */
	void SetSizeX(double InValue);

	/// @param InValue 入力欄の値（cm）。
	/** @brief 厚さ（Y）を設定する。 */
	void SetSizeY(double InValue);

	/// @param InValue 入力欄の値（cm）。
	/** @brief 高さ（Z）を設定する。 */
	void SetSizeZ(double InValue);

	// ---------------------------------------------------------------
	// 岩体ネイティブ配置
	// ---------------------------------------------------------------

	/// @return 標準の岩素材の登録情報を保持する配列。
	/** @brief 原生配置カテゴリ一覧を返す（アセット欠損でもカテゴリは常に表示される）。 */
	static const TArray<FLeeRockAssetEntry>& GetRockEntries();

	// 2026.12.10 Lee start
	/// @param OutAsset 選択された静的メッシュのアセット情報。
	/// @return 有効な静的メッシュを取得できた場合は true。
	/** @brief コンテンツブラウザで単一選択中の静的メッシュを取得する（素材ウィンドウと主パネルで共用）。 */
	static bool TryGetSelectedContentBrowserStaticMesh(FAssetData& OutAsset);

	// 主パネルの岩体配置モードは Place Actors / 岩壁素材ウィンドウへ一本化したため廃止。元のコードは消さない
	///** @brief 原生配置するメッシュを選択する。 */
	//void SetRockMesh(const FLeeRockAssetEntry& Entry);
	//
	///** @brief 現在選択中の原生配置メッシュ（未選択なら nullptr）。 */
	//UStaticMesh* GetRockMesh() const;
	//
	///** @brief 選択中の原生配置エントリのインデックス（未選択なら -1）。 */
	//int32 GetRockEntryIndex() const { return RockEntryIndex; }
	// 2026.12.10 Lee end

	// 2026.12.05 李奕勋 start
	// ---------------------------------------------------------------
	// 装飾モデル配置（無碰撞・抓点布置不可）
	// ---------------------------------------------------------------

	/// @param InMesh 装飾配置に使用する静的メッシュ。
	/** @brief 装飾用静的メッシュを直接設定する。 */
	void SetDecorationMesh(UStaticMesh* InMesh);

	// 2026.12.10 Lee start
	// 呼び出し元がないため廃止。元のコードは消さない
	///** @brief アセットパスから装飾用静的メッシュを読み込んで設定する。 */
	//void SetDecorationMeshByPath(const FString& InAssetPath);
	// 2026.12.10 Lee end

	/// @return 現在の装飾メッシュ。未選択なら nullptr。
	/** @brief 現在選択中の装飾用静的メッシュ（未選択なら nullptr）。 */
	UStaticMesh* GetDecorationMesh() const { return DecorationMesh; }

	/// @param InActor 判定するアクタ。
	/// @return 装飾タグを持つ場合は true。
	/** @brief アクターが装飾用モデルかどうかを判定する。 */
	static bool IsDecorationActor(const AActor* InActor);

	/// @param InComponent 判定する衝突コンポーネント。
	/// @return 装飾に属する部品なら true。
	/** @brief コンポーネントが装飾用モデルに属するかを判定する。 */
	static bool IsDecorationComponent(const UPrimitiveComponent* InComponent);
	// 2026.12.05 李奕勋 end

	// ---------------------------------------------------------------
	// ビューポート操作（モードから呼ばれる）
	// ---------------------------------------------------------------

	/**
	 * @brief ビューポート左クリックを処理する（5.9 は押下/解放の双方で HandleClick が来る）。
	 *        実処理はすべて InputKey → ExecuteViewportPlacementRay で行うため、
	 *        ここではモード有効時の当該交互の二重派发を遮蔽するだけにする。
	 * @return true でクリックを消費（エディタ標準の選択処理を抑止）。
	 * @param InViewportClient 操作対象のビューポートクライアント。
	 * @param InHitProxy クリック位置に描画された対象の識別情報。
	 * @param InClick クリック位置、ボタンと修飾キーの状態。
	 */
	bool HandleViewportClick(FEditorViewportClient* InViewportClient, HHitProxy* InHitProxy, const FViewportClick& InClick);

	/**
	 * @brief 指定スクリーン座標で実際のレイ検出を行う（拾取・プレビュー生成・面張り直しの中身）。
	 *        Mode::InputKey の左ボタン押下から呼ばれる（HandleClick 経由に依存しない）。
	 * @return 命中して処理した場合 true。
	 * @param InViewportClient 操作対象のビューポートクライアント。
	 * @param InViewport 対象のビューポート。
	 * @param InMouseX ビューポート内のマウス X 座標（ピクセル）。
	 * @param InMouseY ビューポート内のマウス Y 座標（ピクセル）。
	 */
	bool ExecuteViewportPlacementRay(FEditorViewportClient* InViewportClient, FViewport* InViewport, int32 InMouseX, int32 InMouseY);

	/// @param InKey 入力されたキーまたはボタン。
	/// @return 左ボタンの解放でドラッグを終了した場合は true。
	/** @brief ドラッグ終了（左ボタン解放）。 */
	bool HandleMouseButtonRelease(FKey InKey);

	/// @return 進行中の操作を取り消した場合は true。
	/** @brief Esc キーでプレビュー・拾取モードを取り消す。 */
	bool HandleEscape();

	/// @param InViewportClient 操作対象のビューポートクライアント。
	/// @param InViewport 対象のビューポート。
	/// @param InMouseX ビューポート内のマウス X 座標（ピクセル）。
	/// @param InMouseY ビューポート内のマウス Y 座標（ピクセル）。
	/// @return ツールが移動を処理した場合は true。
	/** @brief マウスキャプチャ中の移動。同一コンポーネント上を滑らせプレビューを追従させる。 */
	bool HandleCapturedMouseMove(FEditorViewportClient* InViewportClient, FViewport* InViewport, int32 InMouseX, int32 InMouseY);

	/** @brief 毎フレームの更新（測量の再計算など）。 */
	void Tick();

	/// @param InView 描画に使用するシーンビュー。
	/// @param PDI ワールド空間の図形を描くインターフェース。
	/** @brief ビューポートへのプレビュー描画。 */
	void Render(const FSceneView* InView, FPrimitiveDrawInterface* PDI);

	/// @param InViewportClient 操作対象のビューポートクライアント。
	/// @param InViewport 対象のビューポート。
	/// @param InView 描画に使用するシーンビュー。
	/// @param Canvas 画面上に文字や補助線を描くキャンバス。
	/** @brief ビューポート HUD への測量ラベル描画。 */
	void DrawHUD(FEditorViewportClient* InViewportClient, FViewport* InViewport, const FSceneView* InView, FCanvas* Canvas);

	// ---------------------------------------------------------------
	// 拾取（明示選択）
	// ---------------------------------------------------------------

	/// @param InMode 次のクリックで取得する対象の種類。
	/** @brief 拾取モードを設定する（None で解除）。 */
	void SetPickMode(LeeMapEditor::ELeePickMode InMode);

	/**
	 * @brief クリックで選択する対象を調べる。
	 * @return 現在の選択モード。
	 */
	LeeMapEditor::ELeePickMode GetPickMode() const { return PickMode; }

	/// @return 手動で選んだ貼り付け先。未指定なら nullptr。
	/** @brief 明示指定した貼り付け先岩体コンポーネント。 */
	UPrimitiveComponent* GetAttachOverride() const { return AttachOverride.Get(); }

	/** @brief 明示指定した貼り付け先を解除する。 */
	void ClearAttachOverride();

	/** @brief 指定参照をすべて解除する。 */
	void ClearSpecifiedRefs();

	/// @param InHoldActor 対象のホールドアクタ。
	/** @brief 指定参照を追加する（参照モードを指定参照へ切り替える）。 */
	void AddSpecifiedRef(AActor* InHoldActor);

	/// @param InHoldActor 対象のホールドアクタ。
	/** @brief 指定参照を 1 件削除する。 */
	void RemoveSpecifiedRef(AActor* InHoldActor);

	/// @return 指定された有効な参照先の配列。
	/** @brief 指定参照アクタ配列を返す。 */
	TArray<AActor*> GetSpecifiedRefs() const;

	// ---------------------------------------------------------------
	// プレビュー・適用
	// ---------------------------------------------------------------

	/// @return 配置候補を表示中なら true。
	/** @brief プレビューが有効か。 */
	bool IsPreviewActive() const { return bPreviewActive; }

	/// @return 既存ホールドを編集中なら true。
	/** @brief 既存抓点を編集中か。 */
	bool IsEditingExisting() const { return EditTarget.IsValid(); }

	/// @return 現在の編集対象。新規配置時は nullptr。
	/** @brief 編集中の既存抓点アクタ。 */
	AActor* GetEditTarget() const { return EditTarget.Get(); }

	/**
	 * @brief 現在のパラメータから盒体のワールド変換を計算する。
	 * @return プレビューが有効な場合 true。
	 * @param OutTransform 算出したワールド変換。
	 */
	bool ComputePreviewTransform(FTransform& OutTransform) const;

	/** @brief プレビュー・編集状態を取り消す（パラメータは保持）。 */
	void CancelPreview();

	/// @return 配置または変更の結果と失敗時の理由。
	/** @brief 抓点を生成または変更する（単一トランザクション＝一度の undo）。 */
	FString ApplyHold();

	// 2026.12.10 Lee start
	// 普通岩体は Place Actors / 岩壁素材ウィンドウからのドラッグ配置へ一本化したため廃止。元のコードは消さない
	///** @brief 岩体メッシュを生成する（単一トランザクション）。 */
	//FString ApplyRock();

	/// @return 最後の操作で記録した結果文。
	/** @brief 直近の適用操作結果（成功・烘焙結果・失敗理由）を返す。 */
	const FString& GetLastActionResult() const { return LastActionResult; }
	// 2026.12.10 Lee end

	// 2026.12.05 李奕勋 start
	/// @return 装飾の配置結果と失敗時の理由。
	/** @brief 装飾モデルを生成する（単一トランザクション、無碰撞）。 */
	FString ApplyDecoration();
	// 2026.12.05 李奕勋 end

	// ---------------------------------------------------------------
	// 既存抓点編集
	// ---------------------------------------------------------------

	/// @param InHoldActor 対象のホールドアクタ。
	/// @return 編集を開始した結果または開始できない理由。
	/** @brief 既存抓点を編集対象として読み込む。 */
	FString StartEditHold(AActor* InHoldActor);

	// 2026.12.01 李奕勋 start
	// ---------------------------------------------------------------
	// 路線抓握平面（第一版・既定 OFF）
	// ---------------------------------------------------------------
	// 2026.12.05 李奕勋 start
	// 「基準を設定して盒体の外正面を揃える」路線抓握平面は廃止した。
	// レベル内の全抓点は同じ世界 X の抓握平面（固定 X 平面）を共有し、平面 X は抓点に保存済みの値から
	// 自動で決まる。ツールが持つのは表示スイッチだけ（適用・烘焙・衝突には使わない）。元のコードは消さない
	///** @brief 路線抓握平面機能の ON/OFF を設定する（既定 OFF）。 */
	//void SetRoutePlaneEnabled(bool bInEnabled);
	//
	///** @brief 路線抓握平面機能が ON か。 */
	//bool IsRoutePlaneEnabled() const { return bRoutePlaneEnabled; }
	//
	///** @brief 基準が設定済みか（基準元抓点が有効な場合のみ true）。 */
	//bool HasRoutePlaneBase() const { return bRoutePlaneHasBase && RoutePlaneSourceHold.IsValid(); }
	//
	///** @brief 既存抓点の外正面（局所 +Y 面）中心の世界 X を基準として設定し、機能を ON にする。 */
	//void SetRoutePlaneBaseFromHold(AActor* InHoldActor);
	//
	///** @brief 基準を解除する（機能の ON/OFF は保持。切図・PIE でも呼ばれる）。 */
	//void ClearRoutePlaneBase();
	//
	///** @brief 基準面の世界 X（cm・未設定時は 0）。 */
	//double GetRoutePlaneBaseX() const { return RoutePlaneBaseX; }
	//
	///** @brief 基準元抓点（未設定・失効時は nullptr）。 */
	//AActor* GetRoutePlaneSourceHold() const { return RoutePlaneSourceHold.Get(); }
	//
	///** @brief 路線抓握平面モードの共通計算。プレビュー・適用・描画・状態表示がこれを共用する。 */
	//bool ComputeRoutePlaneBasis(LeeMapEditor::FLeeRoutePlaneBasis& OutBasis) const;

	// ---------------------------------------------------------------
	// 抓握平面（レベル共通の固定 X 平面）
	// ---------------------------------------------------------------

	/// @param bInVisible 平面の補助表示を有効にするか。
	/** @brief ビューポートの抓握平面グリッドと投影ラインの表示 ON/OFF を設定する（既定 ON・表示専用）。 */
	void SetGripPlaneVisible(bool bInVisible);

	/// @return 登攀面の補助表示が有効なら true。
	/** @brief 抓握平面のプレビューを表示するか（既定 ON）。 */
	bool IsGripPlaneVisible() const { return bGripPlaneVisible; }

	/// @param PDI ワールド空間の図形を描くインターフェース。
	/** @brief 編集モードを切り替えず、保存された抓握平面をビューポートに描く。 */
	void RenderRoutePlanePreview(FPrimitiveDrawInterface* PDI);

	// 2026.12.10 Lee start
	// 区块化後は GetGripBlockStatus / GetActiveGripBlockPlaneX へ移行し呼び出し元がないため廃止。元のコードは消さない
	///**
	// * @brief 現在の編集ワールドの抓握平面の世界 X を、抓点に保存済みの値から解決する。
	// *        移行前のレベル（平面 X が未決定）では false を返す。レベルは変更しない。
	// * @param OutPlaneX 解決した平面 X（cm）。
	// * @param OutSource 由来の説明文（パネル表示用）。
	// * @return 平面 X が保存済みの抓点が 1 つでもあれば true。
	// */
	//bool ResolveGripPlane(double& OutPlaneX, FString& OutSource) const;
	// 2026.12.10 Lee end

	/**
	 * @brief 現在の編集ワールドの全抓点が抓握平面（固定 X）を持つようにする（自動移行・冪等）。
	 *        レベルを開いたとき・ツールに入ったとき・PIE の前・適用の前に呼ぶ。
	 *        変更が不要な抓点には触れない。変更が必要な抓点が 1 件でもあるときだけ
	 *        単一のトランザクションで書き換えるため、済みのレベルを繰り返し開いてもパッケージが汚れない。
	 *        レベルの自動保存は行わない。Render・描画スイッチ・ゲームワールドからは呼ばないこと。
	 * @return パネル・ログ表示用の結果説明文。
	 */
	FString EnsureLevelGripPlane();

	/**
	 * @brief 現在の編集ワールドの全抓点を抓握平面へ再烘焙する（明示的な一括コマンド用）。
	 *        貼附先岩体を再クリップし、平面 X は保存済みの値を使い、無ければ自動基準で決める。
	 *        単一のトランザクションで行い、レベルの自動保存はしない。
	 * @return ログ表示用の結果説明文。
	 */
	FString RebakeLevelGripPlane();
	// 2026.12.05 李奕勋 end
	// 2026.12.01 李奕勋 end

	// ---------------------------------------------------------------
	// 測量
	// ---------------------------------------------------------------

	/// @param InMode 測定の参照先を選ぶ方式。
	/** @brief 参照モードを設定する。 */
	void SetRefMode(LeeMapEditor::ELeeRefMode InMode);

	/**
	 * @brief 測定の参照先を決める方法を調べる。
	 * @return 近傍または手動指定の参照方式。
	 */
	LeeMapEditor::ELeeRefMode GetRefMode() const { return RefMode; }

	/// @return 基準点から各参照先までの距離と高低差。
	/** @brief 最新の測量結果を返す。 */
	const TArray<LeeMapEditor::FLeeMeasureEntry>& GetMeasurements() const { return Measurements; }

	// ---------------------------------------------------------------
	// 検査
	// ---------------------------------------------------------------

	// 2026.12.10 Lee start
	// 検査は盒体設定＋抓握平面の ±X 往復 Climbable クエリ 1 本へ統合した。
	// SetCheckMode / RunReverseProbe は使用しない。元のコードは消さない
	///** @brief 検査クエリモードを設定する。 */
	//void SetCheckMode(LeeMapEditor::ELeeCheckMode InMode);
	//
	//LeeMapEditor::ELeeCheckMode GetCheckMode() const { return CheckMode; }
	//
	///** @brief 検査ボックスのクエリを実行する（読み取り専用）。 */
	//const LeeMapEditor::FLeeCheckResult& RunCheck();
	//
	///** @brief 盒体の外側から逆方向クエリを行い、最初の命中を確認する。 */
	//const LeeMapEditor::FLeeCheckResult& RunReverseProbe();
	/// @return 今回の検査結果への参照。
	/** @brief 対象抓点の盒体設定および抓握平面の ±X 往復 Climbable 命中を一括検査する（読み取り専用）。 */
	const LeeMapEditor::FLeeCheckResult& RunCheck();
	// 2026.12.10 Lee end

	/// @return ツールが保持する直近の検査結果。
	/** @brief 直近の検査結果（未実行時は未実行状態）。 */
	const LeeMapEditor::FLeeCheckResult& GetLastCheckResult() const { return LastCheck; }

	// ---------------------------------------------------------------
	// 抓点リスト
	// ---------------------------------------------------------------

	/// @return 検索で見つかったホールドの一覧。
	/** @brief 現在のレベルの抓点一覧を取得する。 */
	TArray<AActor*> CollectHoldActors();

	/// @param InHoldActor 対象のホールドアクタ。
	/** @brief 対象アクタにビューポートを合わせて選択する。 */
	void LocateHold(AActor* InHoldActor);

	// ---------------------------------------------------------------
	// アセット解決・状態テキスト
	// ---------------------------------------------------------------

	/// @return 生成可能なアクタクラス。解決できなければ nullptr。
	/** @brief 抓点クラスを解決する（BP_ClimbHold 生成クラス、欠損時は nullptr）。 */
	UClass* ResolveHoldClass();

	// 2026.12.10 Lee start
	// 呼び出し元がないため廃止。元のコードは消さない
	///** @brief BP_ClimbHold が欠損しているか。 */
	//bool IsUsingFallbackHoldClass() const { return bUsingFallbackHoldClass; }

	/// @param InHoldActor 対象のホールドアクタ。
	/// @return 一覧用の所属ブロック名。
	/** @brief 抓点アクタが所属する抓握区块の表示名（默认 / 区块名 / 失效）を返す。 */
	FString GetHoldBlockDisplayName(const AActor* InHoldActor) const;
	// 2026.12.10 Lee end

	/// @return 現在の操作と選択を示す説明文。
	/** @brief パネル表示用の状態テキスト（複数行）。 */
	FString BuildStatusText();

	// 2026.12.17 Lee start
	/// @param PlaneX 求める平面のワールド X 座標（cm）。
	/// @return 指定平面上の中心点。取得できなければ未設定。
	/** @brief レベルビュー中央の視線と指定した把持平面の交点を返す。 */
	TOptional<FVector> GetViewportCenterAtX(double PlaneX) const;
	// 2026.12.17 Lee end

private:
	/// @return 利用可能な編集ワールド。取得失敗時は nullptr。
	/** @brief 現在編集対象のエディタワールドを取得する。 */
	UWorld* GetWorldSafe() const;

	/// @param InWorld 衝突判定を行うワールド。
	/// @param InStart ワールド空間でのレイの始点。
	/// @param InDir ワールド空間での探索方向。
	/// @param OutHit 最初の有効な命中を受け取る構造体。
	/// @return 貼り付け候補の面に命中すれば true。
	/** @brief 面への可視性レイキャスト（抓点アクタと編集対象を無視）。 */
	bool SurfaceTrace(UWorld* InWorld, const FVector& InStart, const FVector& InDir, FHitResult& OutHit);

	// 2026.12.10 Lee start
	// 盒体の Climbable Ignore 化後は PickHoldActorByRay のみ使用するため廃止。元のコードは消さない
	///** @brief Climbable チャンネルでのレイキャスト（抓点拾取用、呼び出し側で真の抓点にフィルタする）。 */
	//bool HoldPickTrace(UWorld* InWorld, const FVector& InStart, const FVector& InDir, FHitResult& OutHit);

	/// @param InViewportClient 操作対象のビューポートクライアント。
	/// @param InViewport 対象のビューポート。
	/// @param InX ビューポート内の X 座標（ピクセル）。
	/// @param InY ビューポート内の Y 座標（ピクセル）。
	/// @param OutRayStart レイの始点となるワールド座標。
	/// @param OutRayDir ワールド空間でのレイの方向。
	/// @param OutIsOrtho 正投影ビューから生成した場合は true。
	/// @return ビューからレイを構成できれば true。
	/** @brief スクリーン座標からワールドレイ（起点・正規化方向）を計算する。 */
	bool ComputeViewportRay(FEditorViewportClient* InViewportClient, FViewport* InViewport, int32 InX, int32 InY,
		FVector& OutRayStart, FVector& OutRayDir, bool& OutIsOrtho) const;
	// 2026.12.10 Lee end

	// 2026.12.01 李奕勋 start
	/**
	 * @brief 盒体 Ignore 化後の抓点拾取：レイと各抓点盒体（OBB）の幾何交差で最近接の抓点を求める。
	 *        盒体が Climbable を Block しなくなったため、チャンネルトレースでは抓点を拾えない。
	 *        物理クエリに依存しない純幾何判定で、既存の IsHoldActor 対象のみを評価する。
	 * @param InWorld   現在の編集ワールド。
	 * @param InStart   レイ起点（ワールド）。
	 * @param InDir     レイ方向（正規化済み想定）。
	 * @param OutActor  最近接で交差した抓点アクタ（交差なしは nullptr のまま）。
	 * @param OutDist   起点からの交差距離（cm・交差なしは変更しない）。
	 * @return 交差した抓点があった場合 true。
	 */
	bool PickHoldActorByRay(UWorld* InWorld, const FVector& InStart, const FVector& InDir, AActor*& OutActor, double& OutDist);

	/**
	 * @brief 正規入口（ApplyHold）の烘焙ソースとなる真实岩体（静的メッシュ）を解決する。
	 *        ユーザーが明示拾取（AttachOverride）・貼面ヒット（Anchor.Component）で
	 *        実際に選んだ静的メッシュコンポーネントのみを返す。
	 *        FindSurface の生成面（UProceduralMeshComponent）は岩体原件ではないため使わない。
	 *        無効ソース（nullptr）の場合は呼び出し側が変更前に拒否する。
	 * @param InHoldActor 適用対象の抓点アクタ（ソース解決には使わない・互換用）。
	 * @return 解決できた場合静的メッシュコンポーネント、無効ソースは nullptr。
	 */
	UStaticMeshComponent* ResolveBakeRock(AActor* InHoldActor) const;
	// 2026.12.01 李奕勋 end

	// 2026.12.04 李奕勋 start
	// ---------------------------------------------------------------
	// 路線抓握平面エディタプレビュー（青グリッド＋外枠＋烘焙面投影ライン）
	// ---------------------------------------------------------------

	/** @brief 投影ライン描画用の三角形 1 枚分（抓握平面に保存済みの 3 頂点・ワールド cm）。 */
	struct FLeeRoutePlaneProjTriangle
	{
		// 2026.12.05 李奕勋 start
		// 表示段階で X を基準値へ上書きしない。烘焙済み平面の実頂点（保存された X を持つ）をそのまま入れる。
		// 元のコードは消さない
		//FVector Vertices[3]; //!< 投影後の 3 頂点（X 成分はすべて基準面 X）
		FVector Vertices[3]; //!< 烘焙済み抓握平面の 3 頂点（X は保存された実値）
		// 2026.12.05 李奕勋 end
	};

	/**
	 * @brief 現在レベルの抓点から、烘焙済み抓握平面の実頂点による YZ 範囲とライン用三角形を 1 週で収集する。
	 *        レベル走査は CollectHoldActors の 1 回のみで、以降はその配列を再利用する。
	 *        対象は「平面が存在・登録済み・クエリ有効・Climbable を Block」の抓点のみとし、
	 *        読み取った実頂点をそのまま使う（X の上書きはしない）。固定予算内で収集する（超過分は打ち切り）。
	 * @param OutMinYz グリッド範囲の最小 (Y, Z)（余白・最小寸法適用後、cm）。
	 * @param OutMaxYz グリッド範囲の最大 (Y, Z)（余白・最小寸法適用後、cm）。
	 * @param OutTriangles 収集した三角形（予算打ち切りあり）。
	 * @return 有効な平面頂点が 1 つでもあり範囲が確定した場合 true。
	 */
	// 2026.12.05 李奕勋 start
	//（抓握区块ごとの分組表示へ置き換え。元のコードは消さない）
	//bool CollectRoutePlanePreviewData(FVector2D& OutMinYz, FVector2D& OutMaxYz, TArray<FLeeRoutePlaneProjTriangle>& OutTriangles);

	/**
	 * @brief 抓握区块（または既定＝無タグ・孤立旧面）ごとのプレビューデータ 1 組分。
	 *        深度はその組の実頂点 X、範囲はその組の三角形だけの YZ 包囲箱。
	 *        同じ X でも別区块は組を共有しない（範囲も別々に描く）。
	 */
	struct FLeeRoutePlanePreviewGroup
	{
		TOptional<FGuid> BlockId;                     //!< 所属区块（空＝既定／無タグ）
		double PlaneX = 0.0;                          //!< この組の実深度（cm）
		FBox2D YzBounds = FBox2D(ForceInit);          //!< この組の実頂点の YZ 包囲箱（cm）
		// 2026.12.09 李奕勋 start
		TOptional<FBox2D> ManualBounds;               //!< 区块に指定した世界 YZ の裁切範囲
		// 2026.12.09 李奕勋 end
		TArray<FLeeRoutePlaneProjTriangle> Triangles; //!< ライン描画用の実頂点三角形
		bool bHasVertices = false;                    //!< 1 つでも実頂点を読めたか
	};

	/**
	 * @brief 現在レベルの実抓点を 1 週で走査し、烘焙済み抓握平面を所属区块と実深度ごとに分組して収集する。
	 *        頂点は ReadPlaneWorldTriangles の実値（面は YZ 平行なので各組の X は単一値）、
	 *        分組は区块 ID ＋ PlaneXTolerance。固定予算内でライン用三角形を集める（包囲箱は全頂点から求める）。
	 * @param OutGroups 収集した組の配列（予算打ち切りあり）。
	 * @return 有効な平面頂点が 1 つでもある場合 true。
	 */
	bool CollectRoutePlanePreviewData(TArray<FLeeRoutePlanePreviewGroup>& OutGroups);
	// 2026.12.05 李奕勋 end

	/**
	 * @brief 収集済みデータから平面 X 上の青グリッド・外枠・烘焙面のラインを描く。
	 *        グリッドと外枠はレベルの平面 X へ、烘焙面のラインは読み取った実頂点へ描く。
	 *        すべて SDPG_Foreground で描き、岩壁越しにも見えるようにする。
	 *        いずれの描画もヒットプロキシを設定しないため、入力拾取の対象にならない。
	 * @param PDI ワールド空間の図形を描くインターフェース。
	 * @param InPlaneX 登攀面のワールド X 座標（cm）。
	 * @param InMinYz 描画範囲の最小 YZ 座標。
	 * @param InMaxYz 描画範囲の最大 YZ 座標。
	 * @param InTriangles 描画する登攀面の三角形。
	 * @param bIsActiveBlock 編集対象のブロックとして強調するか。
	 */
	// 2026.12.09 李奕勋 start
	//void DrawRoutePlanePreview(FPrimitiveDrawInterface* PDI, const double InPlaneX, const FVector2D& InMinYz, const FVector2D& InMaxYz, const TArray<FLeeRoutePlaneProjTriangle>& InTriangles) const;
	void DrawRoutePlanePreview(FPrimitiveDrawInterface* PDI, double InPlaneX, const FVector2D& InMinYz,
		const FVector2D& InMaxYz, const TArray<FLeeRoutePlaneProjTriangle>& InTriangles, bool bIsActiveBlock) const;
	// 2026.12.09 李奕勋 end
	// 2026.12.04 李奕勋 end

	/// @param InViewportClient 操作対象のビューポートクライアント。
	/// @param InViewport 対象のビューポート。
	/// @param InX ビューポート内の X 座標（ピクセル）。
	/// @param InY ビューポート内の Y 座標（ピクセル）。
	/// @param bPickHolds 岩面の代わりにホールドを探すか。
	/// @param OutHit 最初の有効な命中を受け取る構造体。
	/// @return 指定種別の対象を取得できれば true。
	/** @brief スクリーン座標からワールドレイを生成して面トレースする。 */
	bool TraceFromScreen(FEditorViewportClient* InViewportClient, FViewport* InViewport, int32 InX, int32 InY, bool bPickHolds, FHitResult& OutHit);

	/// @param InHit 配置の基準となる面の命中情報。
	/** @brief ヒットからアンカーを設定しプレビューを開始する。 */
	void BeginPreviewFromHit(const FHitResult& InHit);

	/// @param InActor 判定するアクタ。
	/// @return 実際の掴み判定を持つホールド型なら true。
	/** @brief アクタが抓点（BP_ClimbHold クラス＋盒体コンポーネント）かどうか。タグのみでは判定しない。 */
	bool IsHoldActor(AActor* InActor);

	/** @brief 測量を再計算する。 */
	void RefreshMeasurements();

	/// @param OutCenter 基準となる中心のワールド座標。
	/// @return 中心位置を取得できれば true。
	/** @brief 現在の盒体中心（プレビュー or 編集対象）。 */
	bool GetFocusCenter(FVector& OutCenter) const;

	/// @return 測定や表示に使う全寸法（cm）。
	/** @brief 現在の盒体の寸法（プレビュー or 編集対象）。 */
	FVector GetFocusSize() const;

	/// @param OutTransform 算出したワールド変換。
	/// @return 基準となる姿勢を取得できれば true。
	/** @brief 現在の盒体の変換（プレビュー or 編集対象）。 */
	bool GetFocusTransform(FTransform& OutTransform) const;

	/**
	 * @brief 数値 UV オフセットを同一コンポーネント上へ再レイ投影して検証する。
	 * @return 同一コンポーネント上に射影できた場合 true（OutPoint を更新）。
	 * @param InTangentPoint 接線方向に移動した仮の位置。
	 * @param OutPoint 岩面へ投影したワールド座標。
	 */
	bool ProjectSurfacePoint(const FVector& InTangentPoint, FVector& OutPoint);

	/** @brief 数値変更後にプレビューの有効性を再検証する。 */
	void ValidatePreviewAfterParameterChange();

	/** @brief 切図・PIE 開始時にプレビューと古い参照ポインタを破棄する。 */
	void InvalidateWorldReferences();

	/// @param InFlags マップ変更の種別を表すフラグ。
	/** @brief 切図イベントハンドラ。 */
	void HandleMapChanged(uint32 InFlags);

	/// @param bInIsSimulating シミュレーションとしての実行か。
	/** @brief PIE 開始前イベントハンドラ。 */
	void HandlePreBeginPIE(bool bInIsSimulating);

	/// @param bInIsSimulating シミュレーションとしての実行か。
	/** @brief PIE 終了前イベントハンドラ。 */
	void HandlePrePIEEnded(bool bInIsSimulating);

	// 2026.12.05 李奕勋 start
	/// @param InFilename 開いたマップのファイル名。
	/// @param bInAsTemplate テンプレートとして開いたか。
	/** @brief レベルを開いた直後のイベントハンドラ。抓握平面へ自動移行する（済みなら何もしない）。 */
	void HandleMapOpened(const FString& InFilename, bool bInAsTemplate);

	/**
	 * @brief オブジェクトの変換プロパティ変更イベントハンドラ。
	 *        原生ツール（ギズモ・詳細パネル）で抓点や岩体を動かしたとき、
	 *        絶対変換の抓握平面が旧位置へ残らないよう、影響する抓点を再烘焙する。
	 *        移動のトランザクション内で呼ばれるため、再烘焙は移動と同じ undo に含まれる。
	 * @param InObject プロパティ変更の通知元。
	 * @param InEvent 変更されたプロパティと変更種別。
	 */
	void HandleObjectPropertyChanged(UObject* InObject, FPropertyChangedEvent& InEvent);

	/**
	 * @brief EnsureLevelGripPlane の本体。再入防止ガードは呼び出し側が持つ。
	 *        変更が必要な抓点があるときだけトランザクションを開いて書き換える。
	 * @param OutSummary パネル・ログ表示用の結果説明文。
	 * @return レベルに変更を加えたか。
	 */
	bool EnsureLevelGripPlaneCore(FString& OutSummary);

	/**
	 * @brief 検査対象抓点の抓握平面から、±X 方向のクエリに使う代表点を集める。
	 *        平面の三角形から等間隔に最大 9 個の質心を取り、先頭に盒体中心へ最も近いものを置く。
	 * @param OutPlane 平面コンポーネント（未烘焙・無効なら nullptr）。
	 * @param OutSamplePoints 代表点（ワールド）。
	 * @return 有効な代表点が 1 つでもあれば true。
	 */
	bool CollectGripPlaneSamplePoints(UProceduralMeshComponent*& OutPlane, TArray<FVector>& OutSamplePoints) const;

	/**
	 * @brief Climbable モードの検査（盒内オーバーラップの代わり）。
	 *        平面の各代表点から X の両側へレイを飛ばし、最初の命中が同じ X の抓握平面か調べる。
	 * @param InConfigLine 盒体の衝突設定の表示行（従来の検査結果に併記する）。
	 * @param bInConfigOk 盒体の衝突設定が規約（Query Only・Climbable Ignore・Pawn Ignore）に合うか。
	 */
	void RunGripPlaneCheck(const FString& InConfigLine, bool bInConfigOk);

	// 2026.12.10 Lee start
	// RunGripPlaneCheck に統合したため廃止。元のコードは消さない
	///**
	// * @brief Climbable モードの外側逆引き（盒法線の代わり）。
	// *        平面の代表点から、プレイヤー側（-X）とその反対側（+X）の両方へレイを飛ばす。
	// */
	//void RunGripPlaneReverseProbe();
	// 2026.12.10 Lee end
	// 2026.12.05 李奕勋 end

	/** @brief 状態変化を通知する。 */
	void NotifyChanged();

	/// @return 選択した強度に対応する識別タグ。
	/** @brief 現在の強弱タグ名を返す。 */
	FName GetCurrentHoldTag() const;

public:
	// ---------------------------------------------------------------
	// 描画補助（モードから参照）
	// ---------------------------------------------------------------

	// 2026.12.10 Lee start
	// 外部からの呼び出し元がないため廃止。元のコードは消さない
	///** @brief 編集対象の元姿勢（編集時のゴースト表示用）。 */
	//bool GetEditTargetOriginalTransform(FTransform& OutTransform) const { OutTransform = EditTargetOriginalTransform; return EditTarget.IsValid(); }
	// 2026.12.10 Lee end

	// 2026.12.05 李奕勋 start
	// ---------------------------------------------------------------
	// 抓握区块（Slate パネルから呼ぶ固定インターフェース）
	// ---------------------------------------------------------------

	/**
	 * @brief 抓握区块 1 件分の情報。無効な Id は既定（区块なし）を表す。
	 */
	struct FGripBlockOption
	{
		FGuid Id;                 //!< 区块 ID（無効 GUID = 既定）
		FString Name;             //!< 表示名（マーカーの ActorLabel など）
		TOptional<double> PlaneX; //!< 区块の基準 X（cm）。未解決は空
	};

	/**
	 * @brief 現在のレベルの抓握区块一覧を列挙する（先頭は必ず既定項）。
	 *        既定項の深度は無タグ抓点の投票（ResolveDefaultBlockPlaneX）、
	 *        明示項は EditorOnly の ATargetPoint マーカーの位置 X。
	 * @param OutBlocks 列挙結果（既定項を含む）。
	 */
	void GetGripBlocks(TArray<FGripBlockOption>& OutBlocks) const;

	/**
	 * @brief 現在選択中の抓握区块 ID を返す（無効 GUID = 既定）。
	 *        同層にマーカーが存在しない場合は既定（無効 GUID）へ読み替えて返す。
	 * @return 検証済みの区块 ID。
	 */
	FGuid GetActiveGripBlockId() const;

	/**
	 * @brief 抓握区块を選択する（無効 GUID で既定へ戻す）。
	 * @param InId 選択する区块 ID。
	 */
	void SetActiveGripBlockId(const FGuid& InId);

	/**
	 * @brief 抓握区块の状態文を返す（現在の区块・焦点抓点の所属・失效参照の集計）。
	 * @return パネル表示用の状態文。
	 */
	FString GetGripBlockStatus() const;

	/**
	 * @brief 選択中の抓点 1 件から新しい抓握区块（EditorOnly の ATargetPoint マーカー）を作成する。
	 *        代表 X は実岩面から取り、抓点を新区块へ書き込み・投影したうえで新区块を活動化する。
	 * @return 結果の説明文（失敗時は理由）。
	 */
	FString CreateGripBlockFromSelection();

	/**
	 * @brief 選択中の抓点を活動区块へ移す。既定（無効 GUID）へは区块タグを除去して既定 X へ投影する。
	 * @return 結果の説明文。
	 */
	FString MoveSelectedHoldsToActiveGripBlock();

	/**
	 * @brief 活動中の明示区块の深度（世界 X）を変更し、その区块のメンバー抓点だけを再投影する。
	 *        既定（無効 GUID）が活動中の場合は拒否する。
	 * @param InDepth 新しい平面の世界 X（cm）。
	 * @return 結果の説明文。
	 */
	FString SetActiveGripBlockDepth(double InDepth);
	// 2026.12.05 李奕勋 end

	// 2026.12.09 李奕勋 start
	/// @return 手動の幅と高さ。自動範囲なら未設定。
	/** @brief 現在の区块の手動幅と高さ（cm）。自動範囲では未設定を返す。 */
	TOptional<FVector2D> GetActiveGripBlockSize() const;

	/// @param InSize 幅と高さ（cm）。未設定なら手動指定を解除。
	/// @return 範囲の変更結果または入力を拒否した理由。
	/** @brief 手動寸法の適用または自動範囲への復帰と、区块内の抓点の再烘焙を行う。 */
	FString SetActiveGripBlockSize(const TOptional<FVector2D>& InSize);
	// 2026.12.09 李奕勋 end

	// 2026.12.10 Lee start
	// ---------------------------------------------------------------
	// 抓握区块の軽量参照・リアルタイムドラッグ伸縮（パネル＋ビューポート 8 ハンドル）
	// ---------------------------------------------------------------

	/// @return ブロックのワールド X 座標。未解決なら未設定。
	/** @brief 活動中の明示区块の平面 X（cm）を全レベル走査なしで直接返す。既定区块や未解決時は空。 */
	TOptional<double> GetActiveGripBlockPlaneX() const;

	/// @return 現在のブロックを識別する名前。
	/** @brief 活動中の区块の表示名（既定またはマーカー名）を軽量に返す。 */
	FString GetActiveGripBlockName() const;

	/// @param OutPlaneX 取得した平面のワールド X 座標（cm）。
	/// @return 描画に使う YZ 範囲。算出できなければ未設定。
	/** @brief 活動中の明示区块について、現在の表示用世界 YZ 範囲（プレビュー＞手動＞自動範囲）を返す。 */
	TOptional<FBox2D> GetActiveGripBlockDisplayBounds(double* OutPlaneX = nullptr) const;

	/// @return 自動範囲を含めた幅と高さ。算出できなければ未設定。
	/** @brief パネル表示用の有効幅・高さ（プレビュー中＞手動＞現在の自動範囲、既定区块は空）。 */
	TOptional<FVector2D> GetActiveGripBlockEffectiveSize() const;

	/// @return 直近のブロック編集の結果文。
	/** @brief 区块操作の統一フィードバック文を返す。 */
	const FString& GetLastGripBlockFeedback() const { return LastGripBlockFeedback; }

	/// @param InSize ブロックの幅と高さ（cm）。
	/** @brief パネルのスライダー操作中に、トランザクション・再烘焙なしで区块サイズをリアルタイムプレビューする。 */
	void PreviewActiveGripBlockSize(const FVector2D& InSize);

	/// @return 表示範囲の確定結果。
	/** @brief パネルまたはビューポートでのサイズプレビューを確定し、単一トランザクションで再烘焙する。 */
	FString CommitGripBlockSizePreview();

	/// @param InDepthX 仮表示するワールド X 座標（cm）。
	/** @brief パネルのスライダー操作中に、トランザクション・再烘焙なしで区块深度（世界 X）をリアルタイムプレビューする。 */
	void PreviewActiveGripBlockDepth(double InDepthX);

	/// @return 深度の確定結果。
	/** @brief パネルまたはビューポートでの深度（世界 X）プレビューを確定し、単一トランザクションで再投影する。 */
	FString CommitGripBlockDepthPreview();

	/** @brief 進行中の区块サイズ・深度プレビュー／ビューポートドラッグを破棄する。 */
	void CancelGripBlockSizePreview();

	/// @param InBounds 手動指定する YZ 範囲。未設定なら自動範囲に戻す。
	/// @return 範囲変更と再投影の結果。
	/** @brief 活動中の明示区块へ指定の世界 YZ 範囲を単一トランザクションで適用する（空で自動範囲へ復帰）。 */
	FString SetActiveGripBlockBounds(const TOptional<FBox2D>& InBounds);

	/// @param PDI ワールド空間の図形を描くインターフェース。
	/** @brief 活動中の明示区块の 4 辺中点＋4 角点にドラッグ伸縮ハンドルと HitProxy を描画する。 */
	void RenderGripBlockHandles(FPrimitiveDrawInterface* PDI);

	/// @param InViewportClient 操作対象のビューポートクライアント。
	/// @param InViewport 対象のビューポート。
	/// @param InView 描画に使用するシーンビュー。
	/// @param Canvas 画面上に文字や補助線を描くキャンバス。
	/** @brief 区块サイズのリアルタイム伸縮中にビューポート HUD へ現在寸法を表示する。 */
	void DrawGripPlaneHUD(FEditorViewportClient* InViewportClient, FViewport* InViewport, const FSceneView* InView, FCanvas* Canvas);

	/// @param InViewportClient 操作対象のビューポートクライアント。
	/// @param InViewport 対象のビューポート。
	/// @param InKey 入力されたキーまたはボタン。
	/// @param InEvent 押下や解放などの入力種別。
	/// @return ブロック操作が入力を消費した場合は true。
	/** @brief ビューポートの区块ハンドル押下・解放・Esc 取消を処理する。 */
	bool TryHandleGripBlockViewportInputKey(FEditorViewportClient* InViewportClient, FViewport* InViewport, FKey InKey, EInputEvent InEvent);

	/// @param InViewportClient 操作対象のビューポートクライアント。
	/// @param InViewport 対象のビューポート。
	/// @param InMouseX ビューポート内のマウス X 座標（ピクセル）。
	/// @param InMouseY ビューポート内のマウス Y 座標（ピクセル）。
	/// @return ブロックのドラッグを処理した場合は true。
	/** @brief ビューポートで区块ハンドルをドラッグ中のマウス移動を処理する。 */
	bool HandleGripBlockViewportMouseMove(FEditorViewportClient* InViewportClient, FViewport* InViewport, int32 InMouseX, int32 InMouseY);

	/// @return ブロックのハンドルをドラッグ中なら true。
	/** @brief ビューポートで区块ハンドルをドラッグ中か。 */
	bool IsDraggingGripBlockViewport() const { return bDraggingGripBlockViewport; }

	/// @return 解放直後のクリックを抑止する場合は true。
	/** @brief ハンドル解放直後の残余 HandleClick を遮蔽すべきか。 */
	bool ShouldSuppressGripBlockClick() const { return bDraggingGripBlockViewport || bSuppressNextGripBlockClick; }

	/** @brief 残余 HandleClick の遮蔽フラグをクリアする。 */
	void ClearSuppressGripBlockClick() { bSuppressNextGripBlockClick = false; }
	// 2026.12.10 Lee end

private:
	// モード・拾取状態
	bool bModeActive = false;                              //!< エディタモード有効フラグ
	LeeMapEditor::ELeePickMode PickMode = LeeMapEditor::ELeePickMode::None; //!< 拾取モード
	LeeMapEditor::ELeePlacementKind PlacementKind = LeeMapEditor::ELeePlacementKind::Hold; //!< 配置種別

	// パラメータ
	LeeMapEditor::ELeeHoldType HoldType = LeeMapEditor::ELeeHoldType::Strong; //!< 強弱種別
	FVector Size = LeeMapEditor::StrongPresetSize;         //!< 全寸法（幅・厚さ・高さ、cm）
	double AngleDeg = 0.0;                                 //!< 法線回り回転角（度）
	double OffsetU = 0.0;                                  //!< 接線横方向オフセット（cm）
	double OffsetV = 0.0;                                  //!< 接線縦方向オフセット（cm）
	double OffsetN = 0.0;                                  //!< 面外オフセット（cm）
	double StepCm = LeeMapEditor::DefaultStepCm;           //!< 接線ステップ（cm）

	// プレビュー状態
	LeeMapEditor::FLeeSurfaceAnchor Anchor;                //!< 面アンカー
	FVector ValidatedSurfacePoint = FVector::ZeroVector;   //!< 検証済みの面上基準点（数値オフセット投影結果）
	double ValidOffsetU = 0.0;                             //!< 検証済み横方向オフセット（cm）
	double ValidOffsetV = 0.0;                             //!< 検証済み縦方向オフセット（cm）
	bool bPreviewActive = false;                           //!< プレビュー表示中
	bool bDragging = false;                                //!< 左ボタン押下で貼面ドラッグ中
	TWeakObjectPtr<UPrimitiveComponent> AttachOverride;    //!< 明示指定の貼り付け先
	TWeakObjectPtr<AActor> EditTarget;                     //!< 編集中の既存抓点
	FTransform EditTargetOriginalTransform = FTransform::Identity; //!< 編集対象の元姿勢

	// 2026.12.01 李奕勋 start
	// 2026.12.05 李奕勋 start
	// 基準設定（基準元抓点・基準 X）は廃止。平面 X はレベル内の抓点に保存済みの値から毎回解決する。
	// 元のコードは消さない
	//bool bRoutePlaneEnabled = false;                       //!< 路線抓握平面機能（既定 OFF）
	//bool bRoutePlaneHasBase = false;                       //!< 基準設定済みフラグ
	//double RoutePlaneBaseX = 0.0;                          //!< 基準面の世界 X（cm）
	//TWeakObjectPtr<AActor> RoutePlaneSourceHold;           //!< 基準元抓点（切図・PIE で解除）
	bool bGripPlaneVisible = true;                         //!< 抓握平面プレビューの表示（既定 ON・表示専用）
	bool bGripPlaneUpdating = false;                       //!< 自動移行・再烘焙中の再入防止
	// 2026.12.05 李奕勋 end
	// 2026.12.01 李奕勋 end

	// 測量
	LeeMapEditor::ELeeRefMode RefMode = LeeMapEditor::ELeeRefMode::Nearest3; //!< 参照モード
	TArray<TWeakObjectPtr<AActor>> SpecifiedRefs;          //!< 指定参照
	TArray<LeeMapEditor::FLeeMeasureEntry> Measurements;   //!< 最新測量結果

	// 検査
	// 2026.12.10 Lee start
	// 検査は単一モードへ統合したため CheckMode は使用しない。元のコードは消さない
	//LeeMapEditor::ELeeCheckMode CheckMode = LeeMapEditor::ELeeCheckMode::Climbable; //!< 検査モード
	// 2026.12.10 Lee end
	LeeMapEditor::FLeeCheckResult LastCheck;               //!< 直近の検査結果

	// アセット（GCObject で TObjectPtr により保護する）
	TObjectPtr<UBlueprint> HoldBlueprint = nullptr;        //!< BP_ClimbHold
	bool bUsingFallbackHoldClass = false;                  //!< BP 欠損フラグ
	// 2026.12.10 Lee start
	// 普通岩体配置モード廃止に伴い未使用。元のコードは消さない
	//int32 RockEntryIndex = INDEX_NONE;                     //!< 選択中の原生配置エントリ
	//
	//TObjectPtr<UStaticMesh> RockMesh = nullptr;            //!< 選択中の原生配置メッシュ
	// 2026.12.10 Lee end
	// 2026.12.05 李奕勋 start
	TObjectPtr<UStaticMesh> DecorationMesh = nullptr;      //!< 選択中の装飾用静的メッシュ
	FString LastNoticeMessage;                             //!< 直近の操作拒否・警告メッセージ（状態欄表示用）
	// 2026.12.05 李奕勋 end

	// 2026.12.10 Lee start
	FString LastActionResult;                              //!< 直近の適用操作結果（パネル結果欄表示用）
	FString LastGripBlockFeedback;                         //!< 区块操作の統一フィードバック文
	FGuid PreviewGripBlockId;                              //!< リアルタイム伸縮・深度プレビュー中の区块 ID
	TOptional<FBox2D> PreviewGripBlockBounds;              //!< リアルタイム伸縮プレビュー中の世界 YZ 範囲
	TOptional<double> PreviewGripBlockPlaneX;              //!< リアルタイム深度プレビュー中の世界 X（cm）
	bool bDraggingGripBlockViewport = false;               //!< ビューポートで区块ハンドルをドラッグ中か
	bool bSuppressNextGripBlockClick = false;              //!< ハンドル解放直後の HandleClick 遮蔽用
	int32 DragGripBlockEdgeMask = 0;                       //!< ドラッグ中の辺・深度マスク
	double DragGripBlockPlaneX = 0.0;                      //!< ドラッグ開始時の区块世界 X
	double DragGripBlockDepthGrabOffset = 0.0;             //!< 深度ドラッグ開始時の X 軸基準オフセット
	FBox2D DragGripBlockStartBounds = FBox2D(ForceInit);   //!< ドラッグ開始時の世界 YZ 範囲
	FVector2D DragGripBlockGrabOffset = FVector2D::ZeroVector; //!< ドラッグ開始時のハンドル基準オフセット
	// 2026.12.10 Lee end

	// 2026.12.05 李奕勋 start
	FGuid ActiveGripBlockId;                               //!< 現在の抓握区块（無効 GUID = 既定）。取得時は同層マーカーを検証
	// 2026.12.05 李奕勋 end

	// イベント購読ハンドル
	FDelegateHandle MapChangeHandle;                       //!< 切図イベント
	FDelegateHandle PreBeginPIEHandle;                     //!< PIE 開始前イベント
	FDelegateHandle PrePIEEndedHandle;                     //!< PIE 終了前イベント
	// 2026.12.05 李奕勋 start
	FDelegateHandle MapOpenedHandle;                       //!< レベルを開いたイベント
	FDelegateHandle ObjectPropertyChangedHandle;           //!< オブジェクトのプロパティ変更イベント
	// 2026.12.05 李奕勋 end
};
// 2026.12.18 李奕勋 end
