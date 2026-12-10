#pragma once

#include "CoreMinimal.h"
#include "Types/SlateEnums.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Input/SCheckBox.h"
// 2026.12.05 李奕勋 start
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SNumericEntryBox.h"
// 2026.12.05 李奕勋 end
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Views/SListView.h"

#include "Lee/LeeMapEditorTypes.h"

class FLeeMapEditorTool;
class STextBlock;
// 2026.12.05 李奕勋 start
struct FAssetData;
// 2026.12.05 李奕勋 end

/** @brief 抓点リストの 1 行分のデータ。 */
struct FLeeHoldListRow
{
	TWeakObjectPtr<AActor> Actor; //!< 対応する抓点アクタ
	FString Label;                //!< アクタラベル
	FString Tags;                 //!< 強弱タグ
	FString Position;             //!< 位置（XYZ）
};
typedef TSharedPtr<FLeeHoldListRow> FLeeHoldListRowPtr;

/** @brief 原生配置コンボボックス用のラップ。 */
typedef TSharedPtr<FLeeRockAssetEntry> FLeeRockEntryPtr;

/** @brief 参照モードコンボボックス用のラップ。 */
typedef TSharedPtr<LeeMapEditor::ELeeRefMode> FLeeRefModePtr;

/** @brief 検査モードコンボボックス用のラップ。 */
typedef TSharedPtr<LeeMapEditor::ELeeCheckMode> FLeeCheckModePtr;

/**
 * @brief SplitClimb マップエディタの中国語パネル（ドッキング可能なタブ）。
 *
 *        配置パラメータ・拾取・適用・測量・検査・抓点リストを
 *        一つのスクロールパネルにまとめる。状態表示は 0.25 秒間隔で更新する。
 */
class SLeeMapEditorPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLeeMapEditorPanel) {}
	SLATE_END_ARGS()

	/**
	 * @brief パネルを構築する。
	 * @param InTool 共有ツール実体
	 */
	void Construct(const FArguments& InArgs, TSharedRef<FLeeMapEditorTool> InTool);

	/** @brief デストラクタ。状態通知の購読を解除する。 */
	virtual ~SLeeMapEditorPanel() override;

private:
	/** @brief 各種表示テキストとチェック状態をツールの現在値へ同期する。 */
	void UpdateDynamicText();

	/** @brief 抓点リストを再構築する。 */
	void RefreshHoldList();

	/** @brief 刷新ボタン（FReply 版）。 */
	FReply HandleRefreshList();

	/** @brief アクティブタイマーのコールバック。 */
	EActiveTimerReturnType HandlePanelTick(double InCurrentTime, float InDeltaTime);

	// UI ハンドラ
	void HandleArmToggled(ECheckBoxState NewState);
	void HandlePlacementKindToggled(ECheckBoxState NewState, LeeMapEditor::ELeePlacementKind InKind);
	void HandleHoldTypeToggled(ECheckBoxState NewState, LeeMapEditor::ELeeHoldType InType);
	FReply HandleRestorePreset();
	void HandleOffsetUChanged(double InValue);
	void HandleOffsetVChanged(double InValue);
	void HandleAngleChanged(double InValue);
	void HandleOffsetNChanged(double InValue);
	void HandleSizeXChanged(double InValue);
	void HandleSizeYChanged(double InValue);
	void HandleSizeZChanged(double InValue);
	void HandleStepChanged(double InValue);
	FReply HandleApply();
	FReply HandleCancel();
	FReply HandlePickRock();
	FReply HandlePickHold();
	FReply HandlePickReference();
	FReply HandleClearAttach();
	FReply HandleClearRefs();
	FReply HandleRunCheck();
	FReply HandleRunReverseProbe();
	void HandleRockSelected(FLeeRockEntryPtr InEntry, ESelectInfo::Type InSelectInfo);
	void HandleRefModeSelected(FLeeRefModePtr InMode, ESelectInfo::Type InSelectInfo);
	void HandleCheckModeSelected(FLeeCheckModePtr InMode, ESelectInfo::Type InSelectInfo);
	TSharedRef<SWidget> MakeRockOptionWidget(FLeeRockEntryPtr InEntry);
	TSharedRef<SWidget> MakeRefModeOptionWidget(FLeeRefModePtr InMode);
	TSharedRef<SWidget> MakeCheckModeOptionWidget(FLeeCheckModePtr InMode);
	FReply HandleLocateHoldClicked(FLeeHoldListRowPtr InRow);
	FReply HandleEditHoldClicked(FLeeHoldListRowPtr InRow);
	void HandleRowReferenceToggled(ECheckBoxState NewState, FLeeHoldListRowPtr InRow);
	TSharedRef<ITableRow> OnGenerateHoldRow(FLeeHoldListRowPtr InRow, const TSharedRef<STableViewBase>& OwnerTable);
	// 2026.12.01 李奕勋 start
	// 2026.12.05 李奕勋 start
	// 「設基准」「清除基准」は廃止した。平面 X はレベル内の抓点に保存済みの値から自動で決まる。
	// パネルが持つのは表示スイッチだけ。元のコードは消さない
	///** @brief 路線抓握平面機能の ON/OFF を切り替える。 */
	//void HandleRoutePlaneEnabledToggled(ECheckBoxState NewState);
	//
	///** @brief 基準を解除する（機能の ON/OFF は保持）。 */
	//FReply HandleClearRoutePlaneBase();
	//
	///** @brief 抓点リスト行の「設基准」ボタン。その抓点を基準元に設定する。 */
	//FReply HandleSetRoutePlaneBaseClicked(FLeeHoldListRowPtr InRow);

	/** @brief 抓握平面（固定 X 平面）のグリッドとラインの表示 ON/OFF を切り替える（既定 ON・表示専用）。 */
	void HandleGripPlaneVisibleToggled(ECheckBoxState NewState);
	// 2026.12.05 李奕勋 end
	// 2026.12.01 李奕勋 end

	// 2026.12.05 李奕勋 start
	/** @brief 抓握区块コンボのメニュー内容。展開するたびに GetGripBlocks で作り直す。 */
	TSharedRef<SWidget> MakeGripBlockMenu();

	/** @brief 区块メニューの項目選択。アクティブ区块を切り替える。 */
	void HandleGripBlockSelected(FGuid InId);

	/** @brief 「从选中抓点创建区块」ボタン。選択中の抓点から新しい区块を作る。 */
	FReply HandleCreateGripBlockClicked();

	/** @brief 「将选中抓点转入当前区块」ボタン。選択中の抓点を現在の区块へ移す。 */
	FReply HandleMoveHoldsToBlockClicked();

	/** @brief 世界 X（cm）の確定入力。コミット時のみツールへ渡す（スライダーは使わない）。 */
	void HandleGripPlaneDepthCommitted(double InValue, ETextCommit::Type InCommitType);

	/** @brief アクティブ区块の平面 X。確定していない区块のときは無効値を返す。 */
	TOptional<double> GetGripPlaneDepthValue() const;

	/** @brief 有効な明示区块（平面 X が確定済み）のときだけ入力を有効化する。 */
	bool IsGripPlaneDepthEnabled() const;
	// 2026.12.05 李奕勋 end

	// 2026.12.05 李奕勋 start
	/**
	 * @brief 装飾モデルのアセット選択が変更されたときのハンドラ。
	 * @param InAssetData 選択されたアセット情報
	 */
	void HandleDecorationAssetChanged(const FAssetData& InAssetData);

	/**
	 * @brief コンテンツブラウザで選択中の静的メッシュを装飾モデルとして取得する。
	 * @return Slate イベント処理結果
	 */
	FReply HandlePickDecorationFromContentBrowser();
	// 2026.12.05 李奕勋 end

	/** @brief 共有ツール実体。 */
	TSharedPtr<FLeeMapEditorTool> Tool;

	/** @brief 状態変化購読ハンドル。 */
	FDelegateHandle StateChangedHandle;

	// 動的ウィジェット参照（UpdateDynamicText で更新する）
	TSharedPtr<SCheckBox> ArmCheckBox;          //!< 工具有効チェック
	TSharedPtr<SCheckBox> HoldKindCheckBox;     //!< 抓点配置チェック
	TSharedPtr<SCheckBox> RockKindCheckBox;     //!< 岩体配置チェック
	// 2026.12.05 李奕勋 start
	TSharedPtr<SCheckBox> DecorationKindCheckBox; //!< 装飾モデル配置チェック
	// 2026.12.05 李奕勋 end
	TSharedPtr<SCheckBox> StrongTypeCheckBox;   //!< 強チェック
	TSharedPtr<SCheckBox> WeakTypeCheckBox;     //!< 弱チェック
	TSharedPtr<SSpinBox<double>> OffsetUSpin;   //!< 横方向オフセット
	TSharedPtr<SSpinBox<double>> OffsetVSpin;   //!< 縦方向オフセット
	TSharedPtr<SSpinBox<double>> AngleSpin;     //!< 法線回り回転角
	TSharedPtr<SSpinBox<double>> OffsetNSpin;   //!< 面外オフセット
	TSharedPtr<SSpinBox<double>> SizeXSpin;     //!< 幅
	TSharedPtr<SSpinBox<double>> SizeYSpin;     //!< 厚さ
	TSharedPtr<SSpinBox<double>> SizeZSpin;     //!< 高さ
	TSharedPtr<SSpinBox<double>> StepSpin;      //!< 接線ステップ
	TSharedPtr<STextBlock> SizeText;            //!< 現在寸法表示
	TSharedPtr<STextBlock> ResultText;          //!< 適用・操作結果表示
	TSharedPtr<STextBlock> MeasureText;         //!< 測量結果表示
	TSharedPtr<STextBlock> CheckText;           //!< 検査結果表示
	TSharedPtr<STextBlock> RockComboText;       //!< 原生配置の選択表示
	// 2026.12.05 李奕勋 start
	TSharedPtr<STextBlock> DecorationStatusText; //!< 装飾モデル選択時の状態表示
	// 2026.12.05 李奕勋 end
	TSharedPtr<STextBlock> RefModeComboText;    //!< 参照モードの選択表示
	TSharedPtr<STextBlock> CheckModeComboText;  //!< 検査モードの選択表示
	// 2026.12.01 李奕勋 start
	// 2026.12.05 李奕勋 start
	// 名称は従来のまま。路線抓握平面の「启用／基準」から、抓握平面（固定 X 平面）の「表示／平面 X」へ意味を変えた。
	// 元のコードは消さない
	//TSharedPtr<SCheckBox> RoutePlaneCheckBox;   //!< 路線抓握平面の有効チェック
	//TSharedPtr<STextBlock> RoutePlaneText;      //!< 路線抓握平面の状態表示（基準元・基準 X）
	TSharedPtr<SCheckBox> RoutePlaneCheckBox;   //!< 抓握平面プレビューの表示チェック（既定 ON・表示専用）
	TSharedPtr<STextBlock> RoutePlaneText;      //!< 抓握平面の状態表示（平面 X とその由来）
	// 2026.12.05 李奕勋 end
	// 2026.12.01 李奕勋 end

	// 2026.12.05 李奕勋 start
	TSharedPtr<SComboButton> GripBlockCombo;                  //!< 抓握区块の選択コンボボタン
	TSharedPtr<STextBlock> GripBlockComboText;                //!< コンボボタンの表示名（アクティブ区块名）
	TSharedPtr<SNumericEntryBox<double>> GripPlaneDepthEntry; //!< 抓握平面の世界 X（cm）入力
	TSharedPtr<STextBlock> GripBlockFeedbackText;             //!< 区块操作の結果フィードバック表示
	// 2026.12.05 李奕勋 end

	TSharedPtr<SListView<FLeeHoldListRowPtr>> HoldListView; //!< 抓点リスト
	TArray<FLeeHoldListRowPtr> HoldRows;        //!< 抓点リストの行データ
	TArray<FLeeRockEntryPtr> RockOptions;       //!< 原生配置オプション
	TArray<FLeeRefModePtr> RefModeOptions;      //!< 参照モードオプション
	TArray<FLeeCheckModePtr> CheckModeOptions;  //!< 検査モードオプション
};
