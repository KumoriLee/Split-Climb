// 2026.12.18 李奕勋 start
#pragma once

#include "EdMode.h"
#include "Lee/LeeCheckpointEditor.h"

/** @brief ビューポートのクリック位置に進行トリガーを配置するモード。 */
class FLeeCheckpointPlacementMode final : public FEdMode
{
public:
	/** @brief モードの登録と起動状態の照合に使う識別子。 */
	static const FEditorModeID Id;
	/** @brief 配置したアクタと処理結果の説明を返す通知型。 */
	DECLARE_DELEGATE_TwoParams(FOnPlacement, AActor*, const FText&);
	/**
	 * @brief 配置先と結果通知を登録して次のクリックを待つ。
	 * @param World 対象マップのワールド。
	 * @param Kind 配置するオブジェクトの種類。
	 * @param Callback 処理結果を受け取る通知先。
	 */
	static void Start(UWorld& World, LeeCheckpointEditor::EPlacementKind Kind, FOnPlacement Callback);
	/** @brief 進行中の配置モードを終了する。 */
	static void Stop();
	/**
	 * @brief 終了処理中のエディタに触れず配置モードの状態を調べる。
	 * @return 配置モードが有効なら true。
	 */
	static bool IsActive();
	/**
	 * @brief 現在の配置モードが指定の対象を待っているか調べる。
	 * @param Kind 配置するオブジェクトの種類。
	 * @return 配置対象が一致すれば true。
	 */
	static bool IsPlacing(LeeCheckpointEditor::EPlacementKind Kind);

	/**
	 * @brief 編集対象のビューで左ボタンを離した時に配置し、成功時にモードを閉じる。
	 * @param Client 入力を受けたビューポートクライアント。
	 * @param HitProxy クリック位置にある描画対象の識別情報。
	 * @param Click クリック位置と入力状態。
	 * @return クリックを処理した場合は true。
	 */
	virtual bool HandleClick(FEditorViewportClient* Client, HHitProxy* HitProxy, const FViewportClick& Click) override;
	/**
	 * @brief Escape で配置を取り消し、呼び出し元に結果を知らせる。
	 * @param Client 入力を受けたビューポートクライアント。
	 * @param Viewport 入力対象のビューポート。
	 * @param Key 入力されたキーまたはボタン。
	 * @param Event 入力イベントの種類。
	 * @return 入力を処理した場合は true。
	 */
	virtual bool InputKey(FEditorViewportClient* Client, FViewport* Viewport, FKey Key, EInputEvent Event) override;
	/**
	 * @brief 配置待ちの間は変換ギズモを使用しない。
	 * @return 操作モードによらず false。
	 */
	virtual bool UsesTransformWidget() const override { return false; }
	/**
	 * @brief 配置待ちの間は変換ギズモを使用しない。
	 * @param Mode 問い合わせ対象の変換モード。
	 * @return 操作モードによらず false。
	 */
	virtual bool UsesTransformWidget(UE::Widget::EWidgetMode Mode) const override { return false; }
	/** @brief 編集ワールドへの参照と結果通知の結び付きを解除する。 */
	virtual void Exit() override;

private:
	/** @brief 配置開始時のワールド。マップ切替後の誤配置を防ぐ。 */
	TWeakObjectPtr<UWorld> EditingWorld;
	/** @brief 次のクリックで作成する対象の種類。 */
	LeeCheckpointEditor::EPlacementKind PlacementKind = LeeCheckpointEditor::EPlacementKind::Checkpoint;
	/** @brief 配置の成否または取消をパネルに伝える通知先。 */
	FOnPlacement OnPlacement;
};
// 2026.12.18 李奕勋 end
