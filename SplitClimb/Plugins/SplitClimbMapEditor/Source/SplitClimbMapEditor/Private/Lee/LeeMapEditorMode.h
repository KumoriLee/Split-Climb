#pragma once
// 2026.12.18 李奕勋 start

#include "CoreMinimal.h"
#include "EdMode.h"

#include "Lee/LeeMapEditorTypes.h"

class FCanvas;
class FEditorViewportClient;
class FLeeMapEditorTool;
class FPrimitiveDrawInterface;
class FSceneView;
class FViewport;
class HHitProxy;
struct FViewportClick;

/**
 * @brief SplitClimb マップエディタ用のレベルエディタモード。
 *
 *        モード有効時のみ左クリックとドラッグをツールへ委譲して消費し、
 *        プレビュー・測量線の描画と Esc 取消を担う。アイドル時は標準の選択操作を妨げない。
 *        ツール実体はモジュールのシングルトンから取得する（モードは既定コンストラクタで生成される）。
 */
class FLeeMapEditorMode : public FEdMode
{
public:
	/** @brief コンストラクタ（モジュールのツール実体を取得する）。 */
	FLeeMapEditorMode();

	//~ FEdMode
	/** @brief 共有ツールにビューポート操作の開始を通知する。 */
	virtual void Enter() override;
	/** @brief 共有ツールにモード終了を通知して標準の終了処理に戻る。 */
	virtual void Exit() override;
	/**
	 * @brief 配置ツールで扱わないクリックを標準の選択処理に渡す。
	 * @param InViewportClient 操作対象のビューポートクライアント。
	 * @param InHitProxy クリック位置に描画された対象の識別情報。
	 * @param InClick クリック位置、ボタンと修飾キーの状態。
	 * @return クリックを処理した場合は true。
	 */
	virtual bool HandleClick(FEditorViewportClient* InViewportClient, HHitProxy* InHitProxy, const FViewportClick& InClick) override;
	/**
	 * @brief ブロック操作を優先し、配置の開始・終了と取消を振り分ける。
	 * @param InViewportClient 操作対象のビューポートクライアント。
	 * @param InViewport 対象のビューポート。
	 * @param InKey 入力されたキーまたはボタン。
	 * @param InEvent 押下や解放などの入力種別。
	 * @return キー入力を処理した場合は true。
	 */
	virtual bool InputKey(FEditorViewportClient* InViewportClient, FViewport* InViewport, FKey InKey, EInputEvent InEvent) override;
	/**
	 * @brief マウス移動をブロックの調整または配置プレビューに渡す。
	 * @param InViewportClient 操作対象のビューポートクライアント。
	 * @param InViewport 対象のビューポート。
	 * @param InMouseX ビューポート内のマウス X 座標（ピクセル）。
	 * @param InMouseY ビューポート内のマウス Y 座標（ピクセル）。
	 * @return 移動を処理した場合は true。
	 */
	virtual bool MouseMove(FEditorViewportClient* InViewportClient, FViewport* InViewport, int32 InMouseX, int32 InMouseY) override;
	/**
	 * @brief マウス捕捉中もドラッグ先に応じてプレビューを更新する。
	 * @param InViewportClient 操作対象のビューポートクライアント。
	 * @param InViewport 対象のビューポート。
	 * @param InMouseX ビューポート内のマウス X 座標（ピクセル）。
	 * @param InMouseY ビューポート内のマウス Y 座標（ピクセル）。
	 * @return ドラッグ操作を処理した場合は true。
	 */
	virtual bool CapturedMouseMove(FEditorViewportClient* InViewportClient, FViewport* InViewport, int32 InMouseX, int32 InMouseY) override;
	/**
	 * @brief エディタモードのフレーム更新を処理する。
	 * @param InViewportClient 操作対象のビューポートクライアント。
	 * @param DeltaTime 前回の更新からの経過秒数。
	 */
	virtual void Tick(FEditorViewportClient* InViewportClient, float DeltaTime) override;
	/**
	 * @brief 配置候補と測定用の補助図形をワールドに描く。
	 * @param InView 描画に使用するシーンビュー。
	 * @param InViewport 対象のビューポート。
	 * @param PDI ワールド空間の図形を描くインターフェース。
	 */
	virtual void Render(const FSceneView* InView, FViewport* InViewport, FPrimitiveDrawInterface* PDI) override;
	/**
	 * @brief 画面座標で表示する配置情報を共有ツールに描画させる。
	 * @param InViewportClient 操作対象のビューポートクライアント。
	 * @param InViewport 対象のビューポート。
	 * @param InView 描画に使用するシーンビュー。
	 * @param Canvas 画面上に文字や補助線を描くキャンバス。
	 */
	virtual void DrawHUD(FEditorViewportClient* InViewportClient, FViewport* InViewport, const FSceneView* InView, FCanvas* Canvas) override;
	/**
	 * @brief ツールのドラッグと標準のマウス追跡が競合するか判定する。
	 * @return ツールが操作を占有していれば true。
	 */
	virtual bool DisallowMouseDeltaTracking() const override;
	/**
	 * @brief 配置中は標準の変換ギズモを使わない。
	 * @return 常に false。
	 */
	virtual bool UsesTransformWidget() const override;
	/**
	 * @brief 指定の変換モードでも独自の配置操作を優先する。
	 * @param CheckMode 判定対象の変換モード。
	 * @return 変換の種類によらず false。
	 */
	virtual bool UsesTransformWidget(UE::Widget::EWidgetMode CheckMode) const override;

private:
	/** @brief モジュールの共有ツール実体。 */
	TSharedPtr<FLeeMapEditorTool> Tool;
};
// 2026.12.18 李奕勋 end
