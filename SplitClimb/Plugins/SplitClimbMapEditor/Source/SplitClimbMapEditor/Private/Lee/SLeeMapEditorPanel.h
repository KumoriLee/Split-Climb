#pragma once
// 2026.12.18 李奕勋 start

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
// 2026.12.11 Lee start
#include "Lee/LeeMeshKind.h"
// 2026.12.11 Lee end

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
	// 2026.12.10 Lee start
	// 座標表示の代わりに所属区块名を表示する（元の Position メンバーは残す）
	FString Position;             //!< 位置（XYZ・旧表示用）
	FString BlockName;            //!< 所属する抓握区块の表示名
	// 2026.12.10 Lee end
};
typedef TSharedPtr<FLeeHoldListRow> FLeeHoldListRowPtr;

// 2026.12.10 Lee start
// 主パネルの岩体ドロップダウンおよび検査モード切替の廃止に伴い未使用。元のコードは消さない
///** @brief 原生配置コンボボックス用のラップ。 */
//typedef TSharedPtr<FLeeRockAssetEntry> FLeeRockEntryPtr;
// 2026.12.10 Lee end

/** @brief 参照モードコンボボックス用のラップ。 */
typedef TSharedPtr<LeeMapEditor::ELeeRefMode> FLeeRefModePtr;

// 2026.12.10 Lee start
///** @brief 検査モードコンボボックス用のラップ。 */
//typedef TSharedPtr<LeeMapEditor::ELeeCheckMode> FLeeCheckModePtr;
// 2026.12.10 Lee end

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
	 * @param InArgs ウィジェット構築時の引数。
	 */
	void Construct(const FArguments& InArgs, TSharedRef<FLeeMapEditorTool> InTool);

	/** @brief デストラクタ。状態通知の購読を解除する。 */
	virtual ~SLeeMapEditorPanel() override;

private:
	/** @brief 各種表示テキストとチェック状態をツールの現在値へ同期する。 */
	void UpdateDynamicText();

	/** @brief 抓点リストを再構築する。 */
	void RefreshHoldList();

	/// @return 入力の処理結果を Slate に返す応答。
	/** @brief 刷新ボタン（FReply 版）。 */
	FReply HandleRefreshList();

	/// @param InCurrentTime 現在の Slate 時刻（秒）。
	/// @param InDeltaTime 前回の更新からの経過秒数。
	/// @return 定期更新を続けるための Continue。
	/** @brief アクティブタイマーのコールバック。 */
	EActiveTimerReturnType HandlePanelTick(double InCurrentTime, float InDeltaTime);

	// UI ハンドラ
	/**
	 * @brief 配置入力を受け付ける状態と通常選択を切り替える。
	 * @param NewState 操作後のチェック状態。
	 */
	void HandleArmToggled(ECheckBoxState NewState);
	/**
	 * @brief チェックされた配置種別に応じて操作欄を切り替える。
	 * @param NewState 操作後のチェック状態。
	 * @param InKind 選択肢に対応する配置対象の種類。
	 */
	void HandlePlacementKindToggled(ECheckBoxState NewState, LeeMapEditor::ELeePlacementKind InKind);
	/**
	 * @brief 有効にした強度を次のホールド設定に反映する。
	 * @param NewState 操作後のチェック状態。
	 * @param InType ホールドの強度区分。
	 */
	void HandleHoldTypeToggled(ECheckBoxState NewState, LeeMapEditor::ELeeHoldType InType);
	/**
	 * @brief 現在の強度に対応する標準寸法へ戻す。
	 * @return 入力の処理結果を Slate に返す応答。
	 */
	FReply HandleRestorePreset();
	/**
	 * @brief 接線の横方向の移動量をプレビューに反映する。
	 * @param InValue 入力欄の値（cm）。
	 */
	void HandleOffsetUChanged(double InValue);
	/**
	 * @brief 接線の縦方向の移動量をプレビューに反映する。
	 * @param InValue 入力欄の値（cm）。
	 */
	void HandleOffsetVChanged(double InValue);
	/**
	 * @brief 面の法線を軸とする回転角を更新する。
	 * @param InValue 法線回りの回転角（度）。
	 */
	void HandleAngleChanged(double InValue);
	/**
	 * @brief 面から法線方向へ離す距離を更新する。
	 * @param InValue 入力欄の値（cm）。
	 */
	void HandleOffsetNChanged(double InValue);
	/**
	 * @brief プレビューの幅を変更する。
	 * @param InValue 入力欄の値（cm）。
	 */
	void HandleSizeXChanged(double InValue);
	/**
	 * @brief プレビューの厚みを変更する。
	 * @param InValue 入力欄の値（cm）。
	 */
	void HandleSizeYChanged(double InValue);
	/**
	 * @brief プレビューの高さを変更する。
	 * @param InValue 入力欄の値（cm）。
	 */
	void HandleSizeZChanged(double InValue);
	// 2026.12.10 Lee start
	// 步进行および重複拾取・旧検査モード・旧岩体ドロップダウン用ハンドラは廃止。元のコードは消さない
	//void HandleStepChanged(double InValue);
	// 2026.12.10 Lee end
	/**
	 * @brief 現在の配置種別に合わせてプレビューをレベルに反映する。
	 * @return 入力の処理結果を Slate に返す応答。
	 */
	FReply HandleApply();
	/**
	 * @brief 未適用の配置プレビューを取り消す。
	 * @return 入力の処理結果を Slate に返す応答。
	 */
	FReply HandleCancel();
	/**
	 * @brief 貼り付け先の岩をビューポートから選ぶ状態にする。
	 * @return 入力の処理結果を Slate に返す応答。
	 */
	FReply HandlePickRock();
	/**
	 * @brief 対象ホールドをビューポートから選ぶ状態にする。
	 * @return 入力の処理結果を Slate に返す応答。
	 */
	FReply HandlePickHold();
	// 2026.12.10 Lee start
	//FReply HandlePickReference();
	// 2026.12.10 Lee end
	/**
	 * @brief 手動指定した貼り付け先を解除する。
	 * @return 入力の処理結果を Slate に返す応答。
	 */
	FReply HandleClearAttach();
	/**
	 * @brief 測定用に指定した参照ホールドをすべて外す。
	 * @return 入力の処理結果を Slate に返す応答。
	 */
	FReply HandleClearRefs();
	/**
	 * @brief ホールドの判定を検査して結果欄に反映する。
	 * @return 入力の処理結果を Slate に返す応答。
	 */
	FReply HandleRunCheck();
	// 2026.12.10 Lee start
	//FReply HandleRunReverseProbe();
	//void HandleRockSelected(FLeeRockEntryPtr InEntry, ESelectInfo::Type InSelectInfo);
	// 2026.12.10 Lee end
	/**
	 * @brief 測定対象を近傍から選ぶか手動で指定するかを切り替える。
	 * @param InMode 測定の参照先を選ぶ方式。
	 * @param InSelectInfo 選択が確定した経緯。
	 */
	void HandleRefModeSelected(FLeeRefModePtr InMode, ESelectInfo::Type InSelectInfo);
	// 2026.12.10 Lee start
	//void HandleCheckModeSelected(FLeeCheckModePtr InMode, ESelectInfo::Type InSelectInfo);
	//TSharedRef<SWidget> MakeRockOptionWidget(FLeeRockEntryPtr InEntry);
	// 2026.12.10 Lee end
	/**
	 * @brief 参照先の選択方法をメニュー用の文言に変換する。
	 * @param InMode 測定の参照先を選ぶ方式。
	 * @return 参照方法を示す選択肢。
	 */
	TSharedRef<SWidget> MakeRefModeOptionWidget(FLeeRefModePtr InMode);
	// 2026.12.10 Lee start
	//TSharedRef<SWidget> MakeCheckModeOptionWidget(FLeeCheckModePtr InMode);
	// 2026.12.10 Lee end
	/**
	 * @brief 行に対応するホールドをビューポートで表示する。
	 * @param InRow 操作対象となるホールド行。
	 * @return 入力の処理結果を Slate に返す応答。
	 */
	FReply HandleLocateHoldClicked(FLeeHoldListRowPtr InRow);
	/**
	 * @brief 行に対応する既存ホールドを編集対象として読み込む。
	 * @param InRow 操作対象となるホールド行。
	 * @return 入力の処理結果を Slate に返す応答。
	 */
	FReply HandleEditHoldClicked(FLeeHoldListRowPtr InRow);
	/**
	 * @brief チェック状態に応じて測定の参照先を追加または解除する。
	 * @param NewState 操作後のチェック状態。
	 * @param InRow 操作対象となるホールド行。
	 */
	void HandleRowReferenceToggled(ECheckBoxState NewState, FLeeHoldListRowPtr InRow);
	/**
	 * @brief ホールドの位置情報と編集・参照操作を一行にまとめる。
	 * @param InRow 操作対象となるホールド行。
	 * @param OwnerTable 行を表示する親リスト。
	 * @return 一覧に追加するホールド行。
	 */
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

	/// @param NewState 操作後のチェック状態。
	/** @brief 抓握平面（固定 X 平面）のグリッドとラインの表示 ON/OFF を切り替える（既定 ON・表示専用）。 */
	void HandleGripPlaneVisibleToggled(ECheckBoxState NewState);
	// 2026.12.05 李奕勋 end
	// 2026.12.01 李奕勋 end

	// 2026.12.05 李奕勋 start
	/// @return 最新のブロック一覧から作成したメニュー。
	/** @brief 抓握区块コンボのメニュー内容。展開するたびに GetGripBlocks で作り直す。 */
	TSharedRef<SWidget> MakeGripBlockMenu();

	/// @param InId 操作対象のブロック識別子。
	/** @brief 区块メニューの項目選択。アクティブ区块を切り替える。 */
	void HandleGripBlockSelected(FGuid InId);

	/// @return 入力の処理結果を Slate に返す応答。
	/** @brief 「从选中抓点创建区块」ボタン。選択中の抓点から新しい区块を作る。 */
	FReply HandleCreateGripBlockClicked();

	/// @return 入力の処理結果を Slate に返す応答。
	/** @brief 「将选中抓点转入当前区块」ボタン。選択中の抓点を現在の区块へ移す。 */
	FReply HandleMoveHoldsToBlockClicked();

	/// @param InValue 入力欄の値（cm）。
	/// @param InCommitType 入力が確定した理由。
	/** @brief 世界 X（cm）の確定入力。コミット時のみツールへ渡す（スライダーは使わない）。 */
	void HandleGripPlaneDepthCommitted(double InValue, ETextCommit::Type InCommitType);

	/// @return 現在の平面のワールド X 座標（cm）。未確定なら未設定。
	/** @brief アクティブ区块の平面 X。確定していない区块のときは無効値を返す。 */
	TOptional<double> GetGripPlaneDepthValue() const;

	/// @return 深度を編集できる場合は true。
	/** @brief 有効な明示区块（平面 X が確定済み）のときだけ入力を有効化する。 */
	bool IsGripPlaneDepthEnabled() const;
	// 2026.12.05 李奕勋 end

	// 2026.12.10 Lee start
	/** @brief 抓握区块の幅・高さスピンボックス用：スライダードラッグ開始。 */
	void HandleGripBlockSizeSliderBegin();

	/** @brief 抓握区块の深度（世界 X）スピンボックス用：スライダードラッグ開始。 */
	void HandleGripPlaneDepthSliderBegin();

	/// @param InValue 入力欄の値（cm）。
	/** @brief 抓握区块の深度（世界 X）スピンボックス変更（スライダードラッグ中のみリアルタイムプレビュー）。 */
	void HandleGripPlaneDepthChanged(double InValue);

	/// @param InValue 入力欄の値（cm）。
	/** @brief 抓握区块の深度（世界 X）スピンボックスのスライダー終了（単一トランザクションで適用）。 */
	void HandleGripPlaneDepthSliderEnd(double InValue);

	/// @return 編集欄に表示するワールド X 座標（cm）。
	/** @brief パネル表示用の抓握区块の世界 X（cm・スピンボックス用）。 */
	double GetGripPlaneDepthSpinValue() const;

	/// @param InValue 入力欄の値（cm）。
	/** @brief 抓握区块の幅スピンボックス変更（スライダードラッグ中のみリアルタイムプレビュー）。 */
	void HandleGripBlockWidthChanged(double InValue);

	/// @param InValue 入力欄の値（cm）。
	/** @brief 抓握区块の高さスピンボックス変更（スライダードラッグ中のみリアルタイムプレビュー）。 */
	void HandleGripBlockHeightChanged(double InValue);

	/// @param InValue 入力欄の値（cm）。
	/** @brief 抓握区块の幅スピンボックスのスライダー終了（単一トランザクションで適用）。 */
	void HandleGripBlockWidthSliderEnd(double InValue);

	/// @param InValue 入力欄の値（cm）。
	/** @brief 抓握区块の高さスピンボックスのスライダー終了（単一トランザクションで適用）。 */
	void HandleGripBlockHeightSliderEnd(double InValue);

	/// @param InValue 入力欄の値（cm）。
	/// @param InCommitType 入力が確定した理由。
	/** @brief 抓握区块の幅スピンボックスのキーボード確定。 */
	void HandleGripBlockWidthCommitted(double InValue, ETextCommit::Type InCommitType);

	/// @param InValue 入力欄の値（cm）。
	/// @param InCommitType 入力が確定した理由。
	/** @brief 抓握区块の高さスピンボックスのキーボード確定。 */
	void HandleGripBlockHeightCommitted(double InValue, ETextCommit::Type InCommitType);

	/// @return 入力の処理結果を Slate に返す応答。
	/** @brief 抓握区块の自動範囲復帰ボタン。 */
	FReply HandleResetGripBlockSizeClicked();

	/// @return 表示中の Y 方向の幅（cm）。
	/** @brief パネル表示用の抓握区块の幅（cm）。 */
	double GetGripBlockWidthValue() const;

	/// @return 表示中の Z 方向の高さ（cm）。
	/** @brief パネル表示用の抓握区块の高さ（cm）。 */
	double GetGripBlockHeightValue() const;

	/// @return ホールド専用欄の表示状態。
	/** @brief 抓点モード専用セクションの表示切替を返す。 */
	EVisibility GetHoldOnlyVisibility() const;

	/// @return 装飾専用欄の表示状態。
	/** @brief 装飾モデルモード専用セクションの表示切替を返す。 */
	EVisibility GetDecorationOnlyVisibility() const;
	// 2026.12.10 Lee end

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

	// 2026.12.11 Lee start
	/// @param InKind 設定対象のメッシュ分類。
	/// @return 入力の処理結果を Slate に返す応答。
	/** @brief 選択アクタへ指定の 4 分類を一括／個別設定する。 */
	FReply HandleSetSelectedMeshKind(LeeMeshKind::EKind InKind);

	/// @param NewState 操作後のチェック状態。
	/** @brief 分類変更時に既定衝突も同時適用するかのチェック切り替え。 */
	void HandleApplyDefaultCollisionOnKindToggled(ECheckBoxState NewState);

	/// @param InMode プレイヤーに対する衝突応答。
	/// @return 入力の処理結果を Slate に返す応答。
	/** @brief 選択アクタの対プレイヤー衝突関係を一括／個別設定する。 */
	FReply HandleApplySelectedPawnCollision(LeeMeshKind::EPawnCollision InMode);

	/// @return 入力の処理結果を Slate に返す応答。
	/** @brief 選択アクタをそれぞれの分類既定のプレイヤー衝突へ戻す。 */
	FReply HandleRestoreSelectedDefaultCollision();

	/// @param InKind 選択するメッシュの分類。
	/// @return 入力の処理結果を Slate に返す応答。
	/** @brief レベル内の指定分類（または未分類）静的メッシュを全選択する。 */
	FReply HandleSelectAllMeshKind(LeeMeshKind::EKind InKind);

	/// @return 入力の処理結果を Slate に返す応答。
	/** @brief レベル内の未分類静的メッシュへ分類タグのみを付与する（衝突は変更しない）。 */
	FReply HandleTagUnclassifiedMeshes();

	/// @param InSelectionObject 変更されたエディタの選択オブジェクト。
	/** @brief エディタのアクタ選択変化通知を受けて分類・衝突集計表示を即時更新する。 */
	void HandleEditorSelectionChanged(UObject* InSelectionObject);
	// 2026.12.11 Lee end

	/** @brief 共有ツール実体。 */
	TSharedPtr<FLeeMapEditorTool> Tool;

	/** @brief 状態変化購読ハンドル。 */
	FDelegateHandle StateChangedHandle;

	// 動的ウィジェット参照（UpdateDynamicText で更新する）
	TSharedPtr<SCheckBox> ArmCheckBox;          //!< 工具有効チェック
	TSharedPtr<SCheckBox> HoldKindCheckBox;     //!< 抓点配置チェック
	// 2026.12.10 Lee start
	// 普通岩体モード・重複寸法テキスト・步进・旧検査コンボ・旧岩体コンボは廃止。元のコードは消さない
	//TSharedPtr<SCheckBox> RockKindCheckBox;     //!< 岩体配置チェック
	// 2026.12.10 Lee end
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
	// 2026.12.10 Lee start
	//TSharedPtr<SSpinBox<double>> StepSpin;      //!< 接線ステップ
	//TSharedPtr<STextBlock> SizeText;            //!< 現在寸法表示
	TSharedPtr<STextBlock> ActionResultText;    //!< 直近の適用結果表示（状態欄とは分離）
	// 2026.12.10 Lee end
	TSharedPtr<STextBlock> ResultText;          //!< 状態表示
	TSharedPtr<STextBlock> MeasureText;         //!< 測量結果表示
	TSharedPtr<STextBlock> CheckText;           //!< 検査結果表示
	// 2026.12.10 Lee start
	//TSharedPtr<STextBlock> RockComboText;       //!< 原生配置の選択表示
	// 2026.12.10 Lee end
	// 2026.12.05 李奕勋 start
	TSharedPtr<STextBlock> DecorationStatusText; //!< 装飾モデル選択時の状態表示
	// 2026.12.05 李奕勋 end
	TSharedPtr<STextBlock> RefModeComboText;    //!< 参照モードの選択表示
	// 2026.12.10 Lee start
	//TSharedPtr<STextBlock> CheckModeComboText;  //!< 検査モードの選択表示
	// 2026.12.10 Lee end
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

	// 2026.12.10 Lee start
	TSharedPtr<SSpinBox<double>> GripPlaneDepthSpin;          //!< 世界 X（cm）のリアルタイムドラッグ用スピンボックス
	TSharedPtr<SSpinBox<double>> GripBlockWidthSpin;          //!< 区块幅 Y（cm）のリアルタイム伸縮スピンボックス
	TSharedPtr<SSpinBox<double>> GripBlockHeightSpin;         //!< 区块高さ Z（cm）のリアルタイム伸縮スピンボックス
	bool bDraggingBlockDepthSlider = false;                   //!< パネルの世界 X スライダーをドラッグ中か
	double LastBlockDepthSliderCommitTime = 0.0;              //!< 世界 X スライダー終了直後の重複コミット抑止用タイムスタンプ
	double DraggingBlockDepthX = 0.0;                         //!< 世界 X スライダードラッグ中の仮値
	bool bDraggingBlockSizeSlider = false;                    //!< パネルの区块幅・高さスライダーをドラッグ中か
	double LastBlockSizeSliderCommitTime = 0.0;               //!< スライダー終了直後の重複コミット抑止用タイムスタンプ
	FVector2D DraggingBlockSize = FVector2D(200.0, 200.0);    //!< スライダードラッグ中の仮サイズ（幅 Y, 高さ Z）
	TOptional<double> CachedGripBlockPlaneX;                  //!< キャッシュ済みの活動区块 X（毎フレーム走査の回避用）
	TOptional<FVector2D> CachedGripBlockEffectiveSize;        //!< キャッシュ済みの活動区块表示サイズ（幅 Y, 高さ Z）
	bool bCachedGripBlockHasManualSize = false;               //!< 活動区块が手動範囲を持つか
	FString LastDisplayedGripBlockFeedback;                   //!< 同期済みのツール側区块フィードバック文
	// 2026.12.10 Lee end

	TSharedPtr<SListView<FLeeHoldListRowPtr>> HoldListView; //!< 抓点リスト
	TArray<FLeeHoldListRowPtr> HoldRows;        //!< 抓点リストの行データ
	// 2026.12.10 Lee start
	//TArray<FLeeRockEntryPtr> RockOptions;       //!< 原生配置オプション
	// 2026.12.10 Lee end
	TArray<FLeeRefModePtr> RefModeOptions;      //!< 参照モードオプション
	// 2026.12.10 Lee start
	//TArray<FLeeCheckModePtr> CheckModeOptions;  //!< 検査モードオプション
	// 2026.12.10 Lee end

	// 2026.12.11 Lee start
	FDelegateHandle EditorSelectionChangedHandle;        //!< USelection::SelectionChangedEvent 購読ハンドル
	TSharedPtr<STextBlock> MeshKindSelectionText;        //!< 選択中の分類内訳テキスト
	TSharedPtr<STextBlock> MeshKindCollisionText;        //!< 選択中のプレイヤー衝突内訳テキスト
	TSharedPtr<SCheckBox> ApplyDefaultColOnKindCheckBox; //!< 分類設定時に既定衝突も適用するチェック
	TSharedPtr<STextBlock> MeshKindWarningText;          //!< 非装飾で無衝突がある場合の注意表示
	TSharedPtr<STextBlock> MeshKindFeedbackText;         //!< 分類・衝突操作の直近結果表示
	bool bApplyDefaultCollisionOnSetKind = true;         //!< 「同时套用默认碰撞」チェック状態
	int32 CachedManagedSelectionCount = 0;               //!< 現在選択中の管理対象静的メッシュ数
	bool bCachedHasNonDecorNoCollision = false;          //!< 非装飾かつ無衝突の選択アクタが含まれるか
	// 2026.12.11 Lee end
};
// 2026.12.18 李奕勋 end
