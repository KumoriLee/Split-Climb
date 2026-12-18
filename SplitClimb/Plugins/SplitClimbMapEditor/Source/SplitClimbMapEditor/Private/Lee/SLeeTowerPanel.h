// 2026.12.18 李奕勋 start
#pragma once

#include "Lee/LeeTowerHolds.h"
#include "Widgets/SCompoundWidget.h"

class FLeeMapEditorTool;
class SBox;

// 2026.12.17 Lee start
/** @brief 貼り付けツールと垂直ルートの機能別パレットを切り替える。 */
class SLeeTowerPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLeeTowerPanel) {}
		/** @brief 通常の貼り付け配置画面を受け取るスロット。 */
		SLATE_DEFAULT_SLOT(FArguments, Content)
		/** @brief 通常の配置画面に戻った時の通知。 */
		SLATE_EVENT(FSimpleDelegate, OnReturnToSurface)
	SLATE_END_ARGS()

	/**
	 * @brief 貼り付け配置の画面と塔用ホールドの編集画面を切り替える枠を作る。
	 * @param Args ウィジェット構築時の引数。
	 * @param InTool 配置状態を共有する編集ツール。
	 */
	void Construct(const FArguments& Args, TSharedPtr<FLeeMapEditorTool> InTool);

private:
#if WITH_DEV_AUTOMATION_TESTS
	friend class FLeeTowerHoldTest;
#endif
	using EKind = LeeTowerHolds::EKind;
	using FSettings = LeeTowerHolds::FSettings;
	using FPreset = LeeTowerHolds::FPreset;

	/**
	 * @brief プリセットを新規配置の初期値にするか、通常の配置画面へ戻る。
	 * @param Preset 選択したプリセット。通常画面に戻る場合は nullptr。
	 */
	void Show(const FPreset* Preset);
	/**
	 * @brief 既存ホールドの設定を編集用と変更検出用に分けて読み込む。
	 * @param Actor 編集対象のアクタ。
	 */
	void Load(AActor* Actor);
	/** @brief 配置種別と編集状態に合わせて入力欄と適用操作を組み直す。 */
	void Refresh();
	/**
	 * @brief 既存の動的ホールドを高さ順に並べて選択できるようにする。
	 * @return 対象の読込メニュー。
	 */
	TSharedRef<SWidget> Menu();
	/**
	 * @brief 選択と元の値が変わっていないかを確認して更新し、新規なら配置後に選択する。
	 * @return 入力の処理結果を Slate に返す応答。
	 */
	FReply Commit();
	/** @brief ホールドクラスやビューポート情報を取得する共有ツール。 */
	TSharedPtr<FLeeMapEditorTool> Tool;
	/** @brief 塔の専用操作から戻る通常の配置画面。 */
	TSharedPtr<SWidget> Surface;
	/** @brief 通常画面への復帰時に呼び出す処理。 */
	FSimpleDelegate ReturnToSurface;
	/** @brief 表示中の操作欄を入れ替える枠。 */
	TSharedPtr<SBox> Body;
	/** @brief 現在のプリセット。通常画面では nullptr。 */
	const FPreset* Active = nullptr;
	/** @brief 確定前に入力欄で変更する設定。 */
	FSettings Draft;
	/** @brief 外部編集を検出するため読込時に保持する設定。 */
	FSettings Original;
	/** @brief 新規配置先のワールド座標。 */
	FVector Point = FVector(0, 0, 150);
	/** @brief 既存の設定を変更する対象アクタ。 */
	TWeakObjectPtr<AActor> Target;
	/** @brief 新規配置ではなく既存の値を編集中か。 */
	bool bEditing = false;
	/** @brief 入力エラーまたは直近の適用結果。 */
	FString Status;
};
// 2026.12.17 Lee end
// 2026.12.18 李奕勋 end
