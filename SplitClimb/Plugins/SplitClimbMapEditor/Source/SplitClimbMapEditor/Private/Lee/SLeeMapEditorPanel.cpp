// 2026.12.18 李奕勋 start
#include "Lee/SLeeMapEditorPanel.h"
// 2026.12.17 Lee start
#include "Lee/SLeeTowerPanel.h"
// 2026.12.17 Lee end

#include "Lee/LeeSplitClimbMapEditorModule.h"
#include "Lee/LeeMapEditorTool.h"
// 2026.11.25 Lee start
#include "Engine/StaticMesh.h"
// 2026.11.25 Lee end
// 2026.12.05 李奕勋 start
#include "AssetRegistry/AssetData.h"
#include "ContentBrowserModule.h"
#include "IContentBrowserSingleton.h"
#include "Modules/ModuleManager.h"
#include "PropertyCustomizationHelpers.h"
// 2026.12.05 李奕勋 end

// 2026.12.05 李奕勋 start
#include "Framework/MultiBox/MultiBoxBuilder.h"
// 2026.12.05 李奕勋 end
// 2026.12.11 Lee start
#include "Editor.h"
#include "EditorModeManager.h"
#include "Engine/Selection.h"
// 2026.12.11 Lee end

#include "Types/SlateEnums.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboBox.h"
// 2026.12.05 李奕勋 start
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SNumericEntryBox.h"
// 2026.12.05 李奕勋 end
#include "Widgets/Input/SSpinBox.h"
// 2026.12.09 李奕勋 start
#include "Misc/DefaultValueHelper.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
// 2026.12.09 李奕勋 end
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/STableRow.h"
#include "Widgets/Views/SListView.h"

#define LOCTEXT_NAMESPACE "LeeSplitClimbMapEditorPanel"

namespace
{
	// 2026.12.09 李奕勋 start
	// 2026.12.10 Lee start
	// 抓握区块の幅・高さコントロールは主パネルのリアルタイム伸縮スピンボックスへ統合し、
	// 二重 ActiveTimer と重複フィードバック欄を解消したため退避する。元のコードは消さない
	//class SLeeGripBlockSizeControls : public SCompoundWidget { ... };
	// 2026.12.10 Lee end
	// 2026.12.09 李奕勋 end

	/// @param InText 見出しに表示する文言。
	/// @return 区切りに使用する見出し。
	/** @brief 区切り見出しテキストを生成する。 */
	TSharedRef<SWidget> MakeSectionHeader(const FText& InText)
	{
		return SNew(STextBlock)
			.Text(InText)
			.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 10));
	}

	// 2026.12.11 Lee start
	/// @return 編集用ワールド。利用できなければ nullptr。
	/** @brief 現在編集中のエディタワールドを安全に取得する。 */
	UWorld* GetPanelEditorWorldSafe()
	{
		if (UWorld* ModeWorld = GLevelEditorModeTools().GetWorld(); ModeWorld && ModeWorld->IsEditorWorld())
		{
			return ModeWorld;
		}
		if (GEditor)
		{
			if (UWorld* CtxWorld = GEditor->GetEditorWorldContext(/*bEnsureExists*/ false).World(); CtxWorld && CtxWorld->IsEditorWorld())
			{
				return CtxWorld;
			}
		}
		return nullptr;
	}
	// 2026.12.11 Lee end

	/// @param InLabel 項目名の表示テキスト。
	/// @param InSpinBox 値を調整する数値入力欄。
	/// @param InUnit 数値に添える単位。
	/// @return ラベルと数値入力欄を並べた行。
	/** @brief ラベル付きスピンボックス行を生成する。 */
	TSharedRef<SWidget> MakeSpinBoxRow(const FText& InLabel, const TSharedRef<SSpinBox<double>>& InSpinBox, const FText& InUnit)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(0.0f, 2.0f, 8.0f, 2.0f)
			[
				SNew(STextBlock)
				.Text(InLabel)
				.MinDesiredWidth(110.0f)
			]
			+ SHorizontalBox::Slot()
			.FillWidth(1.0f)
			.VAlign(VAlign_Center)
			[
				InSpinBox
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(6.0f, 0.0f, 0.0f, 0.0f)
			[
				SNew(STextBlock)
				.Text(InUnit)
			];
	}

	// 2026.12.10 Lee start
	// 未使用ヘルパー MakeLabelCheckBox / MakePanelButton を廃止。元のコードは消さない
	///** @brief チェックボックス（テキストラベル付き）を生成する。 */
	//TSharedRef<SCheckBox> MakeLabelCheckBox(const TSharedRef<STextBlock>& LabelWidget)
	//{
	//	return SNew(SCheckBox)
	//		[
	//			LabelWidget
	//		];
	//}
	//
	///** @brief 汎用ボタンを生成する。 */
	//TSharedRef<SButton> MakePanelButton(const FText& InText, const FOnClicked& InOnClicked)
	//{
	//	return SNew(SButton)
	//		.Text(InText)
	//		.OnClicked(InOnClicked);
	//}
	// 2026.12.10 Lee end
}

/** @brief 配置、測定、分類の操作欄を組み立てて選択変更の監視を開始する。 */
void SLeeMapEditorPanel::Construct(const FArguments& InArgs, TSharedRef<FLeeMapEditorTool> InTool)
{
	Tool = InTool;

	// 2026.12.05 李奕勋 start
	// パネルを開いた時点で、レベルの抓点がみんな抓握平面（固定 X）を持つようにする（済みなら何もしない・自動保存なし）。
	// まだ状態通知を購読していないため、ここからの通知はパネルに届かない（Construct の末尾で初回更新する）
	Tool->EnsureLevelGripPlane();
	// 2026.12.05 李奕勋 end

	// コンボボックス用のオプションを作成する
	// 2026.12.10 Lee start
	// RockOptions / CheckModeOptions は廃止し、測量参照モードのみ保持する。元のコードは消さない
	//for (const FLeeRockAssetEntry& Entry : FLeeMapEditorTool::GetRockEntries())
	//{
	//	RockOptions.Add(MakeShared<FLeeRockAssetEntry>(Entry));
	//}
	RefModeOptions.Add(MakeShared<LeeMapEditor::ELeeRefMode>(LeeMapEditor::ELeeRefMode::Nearest3));
	RefModeOptions.Add(MakeShared<LeeMapEditor::ELeeRefMode>(LeeMapEditor::ELeeRefMode::Specified));
	//CheckModeOptions.Add(MakeShared<LeeMapEditor::ELeeCheckMode>(LeeMapEditor::ELeeCheckMode::Climbable));
	//CheckModeOptions.Add(MakeShared<LeeMapEditor::ELeeCheckMode>(LeeMapEditor::ELeeCheckMode::BlockPawn));
	//CheckModeOptions.Add(MakeShared<LeeMapEditor::ELeeCheckMode>(LeeMapEditor::ELeeCheckMode::IgnoreCollision));
	// 2026.12.10 Lee end

	// スピンボックス（ステップは既定 1cm を使用）
	// 2026.12.11 Lee start
	// オフセット・抓点寸法も上限固定による過敏なドラッグを解消し、無制限＋LinearDeltaSensitivity(6)（6px=1cm）へ統一する。元のコードは消さない
	//SAssignNew(OffsetUSpin, SSpinBox<double>)
	//	.MinValue(-100000.0)
	//	.MaxValue(100000.0)
	//	.Delta_Lambda([this]() { return Tool->GetStepCm(); })
	//	.Value_Lambda([this]() { return Tool->GetOffsetU(); })
	//	.OnValueChanged(this, &SLeeMapEditorPanel::HandleOffsetUChanged);
	//SAssignNew(OffsetVSpin, SSpinBox<double>)
	//	.MinValue(-100000.0)
	//	.MaxValue(100000.0)
	//	.Delta_Lambda([this]() { return Tool->GetStepCm(); })
	//	.Value_Lambda([this]() { return Tool->GetOffsetV(); })
	//	.OnValueChanged(this, &SLeeMapEditorPanel::HandleOffsetVChanged);
	SAssignNew(OffsetUSpin, SSpinBox<double>)
		.Delta_Lambda([this]() { return Tool->GetStepCm(); })
		.LinearDeltaSensitivity(6)
		.Value_Lambda([this]() { return Tool->GetOffsetU(); })
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleOffsetUChanged);
	SAssignNew(OffsetVSpin, SSpinBox<double>)
		.Delta_Lambda([this]() { return Tool->GetStepCm(); })
		.LinearDeltaSensitivity(6)
		.Value_Lambda([this]() { return Tool->GetOffsetV(); })
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleOffsetVChanged);
	SAssignNew(AngleSpin, SSpinBox<double>)
		.MinValue(-360.0)
		.MaxValue(360.0)
		.Delta_Lambda([]() { return LeeMapEditor::DefaultAngleStepDeg; })
		.Value_Lambda([this]() { return Tool->GetAngleDeg(); })
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleAngleChanged);
	//SAssignNew(OffsetNSpin, SSpinBox<double>)
	//	.MinValue(-10000.0)
	//	.MaxValue(10000.0)
	//	.Delta_Lambda([this]() { return Tool->GetStepCm(); })
	//	.Value_Lambda([this]() { return Tool->GetOffsetN(); })
	//	.OnValueChanged(this, &SLeeMapEditorPanel::HandleOffsetNChanged);
	//SAssignNew(SizeXSpin, SSpinBox<double>)
	//	.MinValue(1.0)
	//	.MaxValue(100000.0)
	//	.Delta_Lambda([this]() { return Tool->GetStepCm(); })
	//	.Value_Lambda([this]() { return Tool->GetSize().X; })
	//	.OnValueChanged(this, &SLeeMapEditorPanel::HandleSizeXChanged);
	//SAssignNew(SizeYSpin, SSpinBox<double>)
	//	.MinValue(1.0)
	//	.MaxValue(100000.0)
	//	.Delta_Lambda([this]() { return Tool->GetStepCm(); })
	//	.Value_Lambda([this]() { return Tool->GetSize().Y; })
	//	.OnValueChanged(this, &SLeeMapEditorPanel::HandleSizeYChanged);
	//SAssignNew(SizeZSpin, SSpinBox<double>)
	//	.MinValue(1.0)
	//	.MaxValue(100000.0)
	//	.Delta_Lambda([this]() { return Tool->GetStepCm(); })
	//	.Value_Lambda([this]() { return Tool->GetSize().Z; })
	//	.OnValueChanged(this, &SLeeMapEditorPanel::HandleSizeZChanged);
	SAssignNew(OffsetNSpin, SSpinBox<double>)
		.Delta_Lambda([this]() { return Tool->GetStepCm(); })
		.LinearDeltaSensitivity(6)
		.Value_Lambda([this]() { return Tool->GetOffsetN(); })
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleOffsetNChanged);
	SAssignNew(SizeXSpin, SSpinBox<double>)
		.MinValue(1.0)
		.Delta_Lambda([this]() { return Tool->GetStepCm(); })
		.LinearDeltaSensitivity(6)
		.Value_Lambda([this]() { return Tool->GetSize().X; })
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleSizeXChanged);
	SAssignNew(SizeYSpin, SSpinBox<double>)
		.MinValue(1.0)
		.Delta_Lambda([this]() { return Tool->GetStepCm(); })
		.LinearDeltaSensitivity(6)
		.Value_Lambda([this]() { return Tool->GetSize().Y; })
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleSizeYChanged);
	SAssignNew(SizeZSpin, SSpinBox<double>)
		.MinValue(1.0)
		.Delta_Lambda([this]() { return Tool->GetStepCm(); })
		.LinearDeltaSensitivity(6)
		.Value_Lambda([this]() { return Tool->GetSize().Z; })
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleSizeZChanged);
	// 2026.12.11 Lee end
	// 2026.12.10 Lee start
	// 抓握区块の世界 X・幅 Y・高さ Z 用リアルタイムドラッグスピンボックス（ドラッグ中はプレビューのみ、解放で単一トランザクション適用）
	// 2026.12.11 Lee start
	// MinValue/MaxValue を両方設定すると SSpinBox の bUnlimitedSpinRange が false になり、
	// 大座標レベルで上限に張り付いて調整不能になる（幅・高さも 1px あたりの変化量が過大になる）。
	// 世界 X は上下限なし、幅・高さは下限（MinGripBlockSizeCm）のみとし、LinearDeltaSensitivity(1) で
	// UE 標準の詳細パネルと同じ無制限・1cm 単位の滑らかなドラッグにする。元のコードは消さない
	//SAssignNew(GripPlaneDepthSpin, SSpinBox<double>)
	//	.MinValue(-100000.0)
	//	.MaxValue(100000.0)
	//	.Delta(1.0)
	//	.Value(this, &SLeeMapEditorPanel::GetGripPlaneDepthSpinValue)
	//	.OnBeginSliderMovement(this, &SLeeMapEditorPanel::HandleGripPlaneDepthSliderBegin)
	//	.OnValueChanged(this, &SLeeMapEditorPanel::HandleGripPlaneDepthChanged)
	//	.OnEndSliderMovement(this, &SLeeMapEditorPanel::HandleGripPlaneDepthSliderEnd)
	//	.OnValueCommitted(this, &SLeeMapEditorPanel::HandleGripPlaneDepthCommitted);
	//SAssignNew(GripBlockWidthSpin, SSpinBox<double>)
	//	.MinValue(LeeMapEditor::MinGripBlockSizeCm)
	//	.MaxValue(100000.0)
	//	.Delta(1.0)
	//	.Value(this, &SLeeMapEditorPanel::GetGripBlockWidthValue)
	//	.OnBeginSliderMovement(this, &SLeeMapEditorPanel::HandleGripBlockSizeSliderBegin)
	//	.OnValueChanged(this, &SLeeMapEditorPanel::HandleGripBlockWidthChanged)
	//	.OnEndSliderMovement(this, &SLeeMapEditorPanel::HandleGripBlockWidthSliderEnd)
	//	.OnValueCommitted(this, &SLeeMapEditorPanel::HandleGripBlockWidthCommitted);
	//SAssignNew(GripBlockHeightSpin, SSpinBox<double>)
	//	.MinValue(LeeMapEditor::MinGripBlockSizeCm)
	//	.MaxValue(100000.0)
	//	.Delta(1.0)
	//	.Value(this, &SLeeMapEditorPanel::GetGripBlockHeightValue)
	//	.OnBeginSliderMovement(this, &SLeeMapEditorPanel::HandleGripBlockSizeSliderBegin)
	//	.OnValueChanged(this, &SLeeMapEditorPanel::HandleGripBlockHeightChanged)
	//	.OnEndSliderMovement(this, &SLeeMapEditorPanel::HandleGripBlockHeightSliderEnd)
	//	.OnValueCommitted(this, &SLeeMapEditorPanel::HandleGripBlockHeightCommitted);
	SAssignNew(GripPlaneDepthSpin, SSpinBox<double>)
		.Delta(1.0)
		.LinearDeltaSensitivity(6)
		.Value(this, &SLeeMapEditorPanel::GetGripPlaneDepthSpinValue)
		.OnBeginSliderMovement(this, &SLeeMapEditorPanel::HandleGripPlaneDepthSliderBegin)
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleGripPlaneDepthChanged)
		.OnEndSliderMovement(this, &SLeeMapEditorPanel::HandleGripPlaneDepthSliderEnd)
		.OnValueCommitted(this, &SLeeMapEditorPanel::HandleGripPlaneDepthCommitted);
	SAssignNew(GripBlockWidthSpin, SSpinBox<double>)
		.MinValue(LeeMapEditor::MinGripBlockSizeCm)
		.Delta(1.0)
		.LinearDeltaSensitivity(4)
		.Value(this, &SLeeMapEditorPanel::GetGripBlockWidthValue)
		.OnBeginSliderMovement(this, &SLeeMapEditorPanel::HandleGripBlockSizeSliderBegin)
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleGripBlockWidthChanged)
		.OnEndSliderMovement(this, &SLeeMapEditorPanel::HandleGripBlockWidthSliderEnd)
		.OnValueCommitted(this, &SLeeMapEditorPanel::HandleGripBlockWidthCommitted);
	SAssignNew(GripBlockHeightSpin, SSpinBox<double>)
		.MinValue(LeeMapEditor::MinGripBlockSizeCm)
		.Delta(1.0)
		.LinearDeltaSensitivity(4)
		.Value(this, &SLeeMapEditorPanel::GetGripBlockHeightValue)
		.OnBeginSliderMovement(this, &SLeeMapEditorPanel::HandleGripBlockSizeSliderBegin)
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleGripBlockHeightChanged)
		.OnEndSliderMovement(this, &SLeeMapEditorPanel::HandleGripBlockHeightSliderEnd)
		.OnValueCommitted(this, &SLeeMapEditorPanel::HandleGripBlockHeightCommitted);
	// 2026.12.11 Lee end
	// 2026.12.10 Lee end

	// 2026.12.10 Lee start
	// 放置モード（抓点 / 装飾モデル）に応じて無関係なセクションを動的折りたたみし、
	// 重複した寸法表示・步进・旧岩体ドロップダウン・旧検査 3 モード・独立拾取セクションを整理する。
	ChildSlot
	[
		// 2026.12.17 Lee start
		SNew(SLeeTowerPanel, Tool)
		.OnReturnToSurface(this, &SLeeMapEditorPanel::RefreshHoldList)
		[
		// 2026.12.17 Lee end
		SNew(SScrollBox)
		// 工具有効化＋岩壁素材ウィンドウへのショートカット
		+ SScrollBox::Slot().Padding(6.0f, 6.0f, 6.0f, 2.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SAssignNew(ArmCheckBox, SCheckBox)
				.OnCheckStateChanged(this, &SLeeMapEditorPanel::HandleArmToggled)
				[
					SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "ArmTool", "启用视口放置工具"))
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "OpenRockLibrary", "打开岩壁素材窗口"))
				.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "OpenRockLibraryTip", "在素材窗口查看岩壁缩略图，拖入视口摆放普通岩体或选用为无碰撞装饰模型"))
				.OnClicked_Lambda([]
				{
					FGlobalTabmanager::Get()->TryInvokeTab(LeeMapEditor::RockLibraryTabID);
					return FReply::Handled();
				})
			]
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SNew(STextBlock)
			.ColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.6f, 0.6f)))
			.Text(NSLOCTEXT("SplitClimbMapEditor", "ArmHintCompact", "启用后左键点击岩面预览、按住拖动沿面滑动、Esc 取消；普通岩体请直接从「岩壁素材窗口」或「放置 Actor」拖入。"))
			.AutoWrapText(true)
		]

		// 放置对象（抓点 / 装饰模型）
		+ SScrollBox::Slot().Padding(6.0f, 8.0f, 6.0f, 2.0f)
		[
			MakeSectionHeader(NSLOCTEXT("SplitClimbMapEditor", "SectionPlacement", "放置对象"))
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SNew(SWrapBox)
			.UseAllottedSize(true)
			+ SWrapBox::Slot().Padding(0.0f, 2.0f, 12.0f, 2.0f)
			[
				SAssignNew(HoldKindCheckBox, SCheckBox)
				.OnCheckStateChanged(this, &SLeeMapEditorPanel::HandlePlacementKindToggled, LeeMapEditor::ELeePlacementKind::Hold)
				[
					SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "KindHold", "抓点"))
				]
			]
			+ SWrapBox::Slot().Padding(0.0f, 2.0f)
			[
				SAssignNew(DecorationKindCheckBox, SCheckBox)
				.OnCheckStateChanged(this, &SLeeMapEditorPanel::HandlePlacementKindToggled, LeeMapEditor::ELeePlacementKind::Decoration)
				[
					SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "KindDecoration", "装饰模型（无碰撞）"))
				]
			]
		]

		// 装飾モデル専用：選材ブロック（装飾モード時のみ先頭付近へ表示）
		+ SScrollBox::Slot().Padding(6.0f, 6.0f, 6.0f, 0.0f)
		[
			SNew(SVerticalBox)
			.Visibility(this, &SLeeMapEditorPanel::GetDecorationOnlyVisibility)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
			[
				MakeSectionHeader(NSLOCTEXT("SplitClimbMapEditor", "SectionDecoration", "装饰模型选材（无碰撞 / 不可布置抓点）"))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(SObjectPropertyEntryBox)
					.AllowedClass(UStaticMesh::StaticClass())
					.ObjectPath_Lambda([this]()
					{
						const UStaticMesh* Mesh = Tool.IsValid() ? Tool->GetDecorationMesh() : nullptr;
						return Mesh ? Mesh->GetPathName() : FString();
					})
					.OnObjectChanged(this, &SLeeMapEditorPanel::HandleDecorationAssetChanged)
					.DisplayUseSelected(false)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6.0f, 0.0f, 0.0f, 0.0f)
				[
					SNew(SButton)
					.Text(NSLOCTEXT("SplitClimbMapEditor", "PickDecorationFromBrowser", "取内容浏览器选中项"))
					.OnClicked(this, &SLeeMapEditorPanel::HandlePickDecorationFromContentBrowser)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 2.0f)
			[
				SAssignNew(DecorationStatusText, STextBlock)
				.AutoWrapText(true)
				.Text(FText::GetEmpty())
				.Visibility_Lambda([this]()
				{
					return (DecorationStatusText.IsValid() && !DecorationStatusText->GetText().IsEmpty())
						? EVisibility::Visible
						: EVisibility::Collapsed;
				})
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock)
				.ColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.6f, 0.6f)))
				.AutoWrapText(true)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "DecorationHintCompact", "生成后自动关闭碰撞并附着到父岩体，随后可用 UE 原生工具调整位置、旋转和缩放。"))
			]
		]

		// 抓点専用：強弱種別・プリセット復帰・貼附ロック／編集拾取
		+ SScrollBox::Slot().Padding(6.0f, 4.0f, 6.0f, 0.0f)
		[
			SNew(SVerticalBox)
			.Visibility(this, &SLeeMapEditorPanel::GetHoldOnlyVisibility)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f)
			[
				SNew(SWrapBox)
				.UseAllottedSize(true)
				+ SWrapBox::Slot().Padding(0.0f, 2.0f, 12.0f, 2.0f)
				[
					SAssignNew(StrongTypeCheckBox, SCheckBox)
					.OnCheckStateChanged(this, &SLeeMapEditorPanel::HandleHoldTypeToggled, LeeMapEditor::ELeeHoldType::Strong)
					[
						SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "HoldStrong", "强（44×26×56）"))
					]
				]
				+ SWrapBox::Slot().Padding(0.0f, 2.0f, 12.0f, 2.0f)
				[
					SAssignNew(WeakTypeCheckBox, SCheckBox)
					.OnCheckStateChanged(this, &SLeeMapEditorPanel::HandleHoldTypeToggled, LeeMapEditor::ELeeHoldType::Weak)
					[
						SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "HoldWeak", "弱（300×40×36）"))
					]
				]
				+ SWrapBox::Slot().Padding(0.0f, 2.0f)
				[
					SNew(SButton)
					.Text(NSLOCTEXT("SplitClimbMapEditor", "RestorePreset", "恢复预设尺寸"))
					.OnClicked(this, &SLeeMapEditorPanel::HandleRestorePreset)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f)
			[
				SNew(SWrapBox)
				.UseAllottedSize(true)
				+ SWrapBox::Slot().Padding(0.0f, 2.0f, 8.0f, 2.0f)
				[
					SNew(SButton)
					.Text(NSLOCTEXT("SplitClimbMapEditor", "PickRock", "锁定贴附岩体"))
					.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "PickRockTip", "点击后在视口中选择岩体，锁定后续抓点的贴附目标"))
					.OnClicked(this, &SLeeMapEditorPanel::HandlePickRock)
				]
				+ SWrapBox::Slot().Padding(0.0f, 2.0f, 8.0f, 2.0f)
				[
					SNew(SButton)
					.Text(NSLOCTEXT("SplitClimbMapEditor", "ClearAttach", "清除贴附锁定"))
					.IsEnabled_Lambda([this]() { return Tool.IsValid() && Tool->GetAttachOverride() != nullptr; })
					.OnClicked(this, &SLeeMapEditorPanel::HandleClearAttach)
				]
				+ SWrapBox::Slot().Padding(0.0f, 2.0f)
				[
					SNew(SButton)
					.Text(NSLOCTEXT("SplitClimbMapEditor", "PickHold", "拾取已有抓点编辑"))
					.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "PickHoldTip", "点击后在视口中点击已有抓点载入编辑"))
					.OnClicked(this, &SLeeMapEditorPanel::HandlePickHold)
				]
			]
		]

		// 数値パラメータ（位置・角度は共通、幅・厚・高は抓点モードのみ表示）
		+ SScrollBox::Slot().Padding(6.0f, 8.0f, 6.0f, 2.0f)
		[
			MakeSectionHeader(NSLOCTEXT("SplitClimbMapEditor", "SectionParams", "调整参数"))
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				MakeSpinBoxRow(NSLOCTEXT("SplitClimbMapEditor", "OffsetULabel", "横向偏移"), OffsetUSpin.ToSharedRef(), NSLOCTEXT("SplitClimbMapEditor", "UnitCm", "cm"))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				MakeSpinBoxRow(NSLOCTEXT("SplitClimbMapEditor", "OffsetVLabel", "纵向偏移"), OffsetVSpin.ToSharedRef(), NSLOCTEXT("SplitClimbMapEditor", "UnitCm2", "cm"))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				MakeSpinBoxRow(NSLOCTEXT("SplitClimbMapEditor", "AngleLabel", "绕法线角"), AngleSpin.ToSharedRef(), NSLOCTEXT("SplitClimbMapEditor", "UnitDeg", "°"))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				MakeSpinBoxRow(NSLOCTEXT("SplitClimbMapEditor", "OffsetNLabel", "离面偏移"), OffsetNSpin.ToSharedRef(), NSLOCTEXT("SplitClimbMapEditor", "UnitCm3", "cm"))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SVerticalBox)
				.Visibility(this, &SLeeMapEditorPanel::GetHoldOnlyVisibility)
				+ SVerticalBox::Slot().AutoHeight()
				[
					MakeSpinBoxRow(NSLOCTEXT("SplitClimbMapEditor", "SizeXLabel", "宽"), SizeXSpin.ToSharedRef(), NSLOCTEXT("SplitClimbMapEditor", "UnitCm4", "cm"))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					MakeSpinBoxRow(NSLOCTEXT("SplitClimbMapEditor", "SizeYLabel", "厚"), SizeYSpin.ToSharedRef(), NSLOCTEXT("SplitClimbMapEditor", "UnitCm5", "cm"))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					MakeSpinBoxRow(NSLOCTEXT("SplitClimbMapEditor", "SizeZLabel", "高"), SizeZSpin.ToSharedRef(), NSLOCTEXT("SplitClimbMapEditor", "UnitCm6", "cm"))
				]
			]
		]

		// 適用と結果表示（状態欄と分離して直近の烘焙結果を必ず残す）
		+ SScrollBox::Slot().Padding(6.0f, 8.0f, 6.0f, 2.0f)
		[
			MakeSectionHeader(NSLOCTEXT("SplitClimbMapEditor", "SectionApply", "应用"))
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 2.0f, 8.0f, 2.0f)
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "Apply", "应用（生成 / 修改）"))
				.OnClicked(this, &SLeeMapEditorPanel::HandleApply)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 2.0f, 8.0f, 2.0f)
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "CancelPreview", "取消（Esc）"))
				.OnClicked(this, &SLeeMapEditorPanel::HandleCancel)
			]
		]
		+ SScrollBox::Slot().Padding(6.0f, 2.0f)
		[
			SAssignNew(ActionResultText, STextBlock)
			.ColorAndOpacity(FSlateColor(FLinearColor(0.35f, 0.85f, 1.0f)))
			.AutoWrapText(true)
			.Text(FText::GetEmpty())
			.Visibility_Lambda([this]()
			{
				return (ActionResultText.IsValid() && !ActionResultText->GetText().IsEmpty())
					? EVisibility::Visible
					: EVisibility::Collapsed;
			})
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SAssignNew(ResultText, STextBlock)
			.AutoWrapText(true)
			.Text(NSLOCTEXT("SplitClimbMapEditor", "ResultPlaceholder", " "))
		]

		// 2026.12.11 Lee start
		// 常駐セクション：物体分類（平台 / 岩壁 / 抓点 / 装飾）とプレイヤー衝突の一括・個別管理
		+ SScrollBox::Slot().Padding(6.0f, 8.0f, 6.0f, 4.0f)
		[
			SNew(SSeparator)
		]
		+ SScrollBox::Slot().Padding(6.0f, 2.0f, 6.0f, 2.0f)
		[
			MakeSectionHeader(NSLOCTEXT("SplitClimbMapEditor", "SectionMeshKindCollision", "物体分类与玩家碰撞"))
		]
		+ SScrollBox::Slot().Padding(6.0f, 2.0f)
		[
			SAssignNew(MeshKindSelectionText, STextBlock)
			.AutoWrapText(true)
			.Text(NSLOCTEXT("SplitClimbMapEditor", "MeshKindSelEmpty", "当前未选中静态网格（选中单个可单独修改，框选多个可批量修改）"))
		]
		+ SScrollBox::Slot().Padding(6.0f, 1.0f)
		[
			SAssignNew(MeshKindCollisionText, STextBlock)
			.AutoWrapText(true)
			.ColorAndOpacity(FSlateColor(FLinearColor(0.8f, 0.8f, 0.8f)))
			.Visibility_Lambda([this]()
			{
				return (CachedManagedSelectionCount > 0) ? EVisibility::Visible : EVisibility::Collapsed;
			})
		]
		+ SScrollBox::Slot().Padding(6.0f, 4.0f, 6.0f, 2.0f)
		[
			SNew(SWrapBox)
			.UseAllottedSize(true)
			.InnerSlotPadding(FVector2D(6.0f, 2.0f))
			+ SWrapBox::Slot().VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "SetMeshKindLabel", "设为分类："))
			]
			+ SWrapBox::Slot()
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "BtnSetKindPlatform", "平台"))
				.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "BtnSetKindPlatformTip", "将当前选中的静态网格设为「平台」（默认玩家碰撞：阻挡，可踏上）"))
				.IsEnabled_Lambda([this]() { return CachedManagedSelectionCount > 0; })
				.OnClicked(this, &SLeeMapEditorPanel::HandleSetSelectedMeshKind, LeeMeshKind::EKind::Platform)
			]
			+ SWrapBox::Slot()
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "BtnSetKindWall", "岩壁"))
				.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "BtnSetKindWallTip", "将当前选中的静态网格设为「岩壁」（默认玩家碰撞：阻挡）"))
				.IsEnabled_Lambda([this]() { return CachedManagedSelectionCount > 0; })
				.OnClicked(this, &SLeeMapEditorPanel::HandleSetSelectedMeshKind, LeeMeshKind::EKind::Wall)
			]
			+ SWrapBox::Slot()
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "BtnSetKindHold", "抓点"))
				.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "BtnSetKindHoldTip", "将当前选中的静态网格设为「抓点」小岩块（默认玩家碰撞：阻挡；实际可抓握面仍由 BP_ClimbHold 烘焙生成）"))
				.IsEnabled_Lambda([this]() { return CachedManagedSelectionCount > 0; })
				.OnClicked(this, &SLeeMapEditorPanel::HandleSetSelectedMeshKind, LeeMeshKind::EKind::Hold)
			]
			+ SWrapBox::Slot()
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "BtnSetKindDecor", "装饰"))
				.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "BtnSetKindDecorTip", "将当前选中的静态网格设为「装饰」（默认无碰撞，且禁止在其表面布置或烘焙抓点）"))
				.IsEnabled_Lambda([this]() { return CachedManagedSelectionCount > 0; })
				.OnClicked(this, &SLeeMapEditorPanel::HandleSetSelectedMeshKind, LeeMeshKind::EKind::Decoration)
			]
			+ SWrapBox::Slot().VAlign(VAlign_Center)
			[
				SAssignNew(ApplyDefaultColOnKindCheckBox, SCheckBox)
				.IsChecked(ECheckBoxState::Checked)
				.OnCheckStateChanged(this, &SLeeMapEditorPanel::HandleApplyDefaultCollisionOnKindToggled)
				[
					SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "ApplyDefColOnKind", "同时套用默认碰撞"))
				]
			]
		]
		+ SScrollBox::Slot().Padding(6.0f, 2.0f)
		[
			SNew(SWrapBox)
			.UseAllottedSize(true)
			.InnerSlotPadding(FVector2D(6.0f, 2.0f))
			+ SWrapBox::Slot().VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "SetPawnColLabel", "玩家碰撞："))
			]
			+ SWrapBox::Slot()
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "BtnPawnBlock", "阻挡"))
				.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "BtnPawnBlockTip", "启用碰撞并将 Pawn 通道设为 Block（阻挡玩家角色胶囊）"))
				.IsEnabled_Lambda([this]() { return CachedManagedSelectionCount > 0; })
				.OnClicked(this, &SLeeMapEditorPanel::HandleApplySelectedPawnCollision, LeeMeshKind::EPawnCollision::Block)
			]
			+ SWrapBox::Slot()
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "BtnPawnIgnore", "穿透"))
				.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "BtnPawnIgnoreTip", "将 Pawn 通道设为 Ignore（玩家角色可穿过，其余通道保持不变，抓点工具仍可拾取贴附与烘焙）"))
				.IsEnabled_Lambda([this]() { return CachedManagedSelectionCount > 0; })
				.OnClicked(this, &SLeeMapEditorPanel::HandleApplySelectedPawnCollision, LeeMeshKind::EPawnCollision::Ignore)
			]
			+ SWrapBox::Slot()
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "BtnPawnNoCol", "无碰撞"))
				.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "BtnPawnNoColTip", "整体关闭碰撞（NoCollision，不可作为抓点贴附或烘焙源）"))
				.IsEnabled_Lambda([this]() { return CachedManagedSelectionCount > 0; })
				.OnClicked(this, &SLeeMapEditorPanel::HandleApplySelectedPawnCollision, LeeMeshKind::EPawnCollision::NoCollision)
			]
			+ SWrapBox::Slot()
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "BtnRestoreDefCol", "恢复分类默认碰撞"))
				.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "BtnRestoreDefColTip", "按每个选中对象自身的分类恢复默认玩家碰撞"))
				.IsEnabled_Lambda([this]() { return CachedManagedSelectionCount > 0; })
				.OnClicked(this, &SLeeMapEditorPanel::HandleRestoreSelectedDefaultCollision)
			]
		]
		+ SScrollBox::Slot().Padding(6.0f, 2.0f)
		[
			SNew(SWrapBox)
			.UseAllottedSize(true)
			.InnerSlotPadding(FVector2D(6.0f, 2.0f))
			+ SWrapBox::Slot().VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "SelectAllKindLabel", "选择全部："))
			]
			+ SWrapBox::Slot()
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "BtnSelAllPlatform", "平台"))
				.OnClicked(this, &SLeeMapEditorPanel::HandleSelectAllMeshKind, LeeMeshKind::EKind::Platform)
			]
			+ SWrapBox::Slot()
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "BtnSelAllWall", "岩壁"))
				.OnClicked(this, &SLeeMapEditorPanel::HandleSelectAllMeshKind, LeeMeshKind::EKind::Wall)
			]
			+ SWrapBox::Slot()
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "BtnSelAllHold", "抓点"))
				.OnClicked(this, &SLeeMapEditorPanel::HandleSelectAllMeshKind, LeeMeshKind::EKind::Hold)
			]
			+ SWrapBox::Slot()
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "BtnSelAllDecor", "装饰"))
				.OnClicked(this, &SLeeMapEditorPanel::HandleSelectAllMeshKind, LeeMeshKind::EKind::Decoration)
			]
			+ SWrapBox::Slot()
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "BtnSelAllNone", "未分类"))
				.OnClicked(this, &SLeeMapEditorPanel::HandleSelectAllMeshKind, LeeMeshKind::EKind::None)
			]
		]
		+ SScrollBox::Slot().Padding(6.0f, 2.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "BtnTagUnclassified", "识别未分类（仅写标签）"))
				.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "BtnTagUnclassifiedTip", "按项目网格分类映射为当前关卡尚未写入分类标签的静态网格补写标签，保持原有碰撞配置不变"))
				.OnClicked(this, &SLeeMapEditorPanel::HandleTagUnclassifiedMeshes)
			]
		]
		+ SScrollBox::Slot().Padding(6.0f, 2.0f)
		[
			SAssignNew(MeshKindWarningText, STextBlock)
			.AutoWrapText(true)
			.ColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.75f, 0.2f)))
			.Text(NSLOCTEXT("SplitClimbMapEditor", "NonDecorNoColWarning", "注意：所选中有非装饰分类设为「无碰撞」，将无法贴附或烘焙抓点（若仅需角色穿过请改用「穿透」）。"))
			.Visibility_Lambda([this]()
			{
				return bCachedHasNonDecorNoCollision ? EVisibility::Visible : EVisibility::Collapsed;
			})
		]
		+ SScrollBox::Slot().Padding(6.0f, 2.0f)
		[
			SAssignNew(MeshKindFeedbackText, STextBlock)
			.AutoWrapText(true)
			.ColorAndOpacity(FSlateColor(FLinearColor(0.35f, 0.85f, 1.0f)))
			.Text(FText::GetEmpty())
			.Visibility_Lambda([this]()
			{
				return (MeshKindFeedbackText.IsValid() && !MeshKindFeedbackText->GetText().IsEmpty())
					? EVisibility::Visible
					: EVisibility::Collapsed;
			})
		]
		+ SScrollBox::Slot().Padding(6.0f, 4.0f, 6.0f, 2.0f)
		[
			SNew(SSeparator)
		]
		// 2026.12.11 Lee end

		// 以下は抓点モード専用セクション（装飾モードでは自動非表示）
		+ SScrollBox::Slot().Padding(0.0f)
		[
			SNew(SVerticalBox)
			.Visibility(this, &SLeeMapEditorPanel::GetHoldOnlyVisibility)

			// 抓握平面と区块（リアルタイムドラッグ伸縮対応）
			+ SVerticalBox::Slot().AutoHeight().Padding(6.0f, 8.0f, 6.0f, 2.0f)
			[
				MakeSectionHeader(NSLOCTEXT("SplitClimbMapEditor", "SectionRoutePlane", "抓握平面与区块"))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(6.0f, 0.0f)
			[
				SNew(SWrapBox)
				.UseAllottedSize(true)
				+ SWrapBox::Slot().VAlign(VAlign_Center).Padding(0.0f, 2.0f, 12.0f, 2.0f)
				[
					SAssignNew(RoutePlaneCheckBox, SCheckBox)
					.OnCheckStateChanged(this, &SLeeMapEditorPanel::HandleGripPlaneVisibleToggled)
					[
						SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "RoutePlaneEnable", "显示抓握平面"))
					]
				]
				+ SWrapBox::Slot().VAlign(VAlign_Center).Padding(0.0f, 2.0f)
				[
					SAssignNew(GripBlockCombo, SComboButton)
					.ContentPadding(FMargin(6.0f, 2.0f))
					.ButtonContent()
					[
						SAssignNew(GripBlockComboText, STextBlock)
						.Text(NSLOCTEXT("SplitClimbMapEditor", "GripBlockComboNone", "默认（无区块）"))
					]
					.OnGetMenuContent(this, &SLeeMapEditorPanel::MakeGripBlockMenu)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(6.0f, 2.0f)
			[
				SAssignNew(RoutePlaneText, STextBlock)
				.AutoWrapText(true)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "RoutePlaneNoBase", "抓握平面：尚未确定"))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(6.0f, 2.0f)
			[
				SNew(SWrapBox)
				.UseAllottedSize(true)
				+ SWrapBox::Slot().Padding(0.0f, 2.0f, 8.0f, 2.0f)
				[
					SNew(SButton)
					.Text(NSLOCTEXT("SplitClimbMapEditor", "GripBlockCreateFromSelection", "从选中抓点创建区块"))
					.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "GripBlockCreateFromSelectionTip", "把当前选中的抓点创建为一个新的抓握区块"))
					.OnClicked(this, &SLeeMapEditorPanel::HandleCreateGripBlockClicked)
				]
				+ SWrapBox::Slot().Padding(0.0f, 2.0f)
				[
					SNew(SButton)
					.Text(NSLOCTEXT("SplitClimbMapEditor", "GripBlockMoveToActive", "将选中抓点转入当前区块"))
					.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "GripBlockMoveToActiveTip", "把当前选中的抓点移动到当前活动区块"))
					.OnClicked(this, &SLeeMapEditorPanel::HandleMoveHoldsToBlockClicked)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(6.0f, 2.0f)
			[
				SNew(SVerticalBox)
				.IsEnabled(this, &SLeeMapEditorPanel::IsGripPlaneDepthEnabled)
				// 2026.12.10 Lee start
				// 世界 X（cm）もリアルタイムドラッグ可能なスピンボックスへ統一する。元の SNumericEntryBox は下にコメントで残す
				//+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f)
				//[
				//	SAssignNew(GripPlaneDepthEntry, SNumericEntryBox<double>)
				//	.IsEnabled(this, &SLeeMapEditorPanel::IsGripPlaneDepthEnabled)
				//	.Value(this, &SLeeMapEditorPanel::GetGripPlaneDepthValue)
				//	.OnValueCommitted(this, &SLeeMapEditorPanel::HandleGripPlaneDepthCommitted)
				//]
				+ SVerticalBox::Slot().AutoHeight()
				[
					MakeSpinBoxRow(NSLOCTEXT("SplitClimbMapEditor", "GripPlaneDepthLabel", "世界 X"), GripPlaneDepthSpin.ToSharedRef(), NSLOCTEXT("SplitClimbMapEditor", "UnitCmBlockX", "cm"))
				]
				// 2026.12.10 Lee end
				+ SVerticalBox::Slot().AutoHeight()
				[
					MakeSpinBoxRow(NSLOCTEXT("SplitClimbMapEditor", "GripBlockWidth", "区块宽 Y"), GripBlockWidthSpin.ToSharedRef(), NSLOCTEXT("SplitClimbMapEditor", "UnitCmBlockW", "cm"))
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					MakeSpinBoxRow(NSLOCTEXT("SplitClimbMapEditor", "GripBlockHeight", "区块高 Z"), GripBlockHeightSpin.ToSharedRef(), NSLOCTEXT("SplitClimbMapEditor", "UnitCmBlockH", "cm"))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SButton)
						.Text(NSLOCTEXT("SplitClimbMapEditor", "ResetGripBlockSize", "恢复自动范围"))
						.IsEnabled_Lambda([this]() { return bCachedGripBlockHasManualSize; })
						.OnClicked(this, &SLeeMapEditorPanel::HandleResetGripBlockSizeClicked)
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(6.0f, 2.0f)
			[
				SNew(STextBlock)
				.ColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.6f, 0.6f)))
				.AutoWrapText(true)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "GripBlockDragHint", "拖动世界 X / 宽 / 高滑条，或在视口直接拖拽中心青色深度柄和橙色边框 8 控制柄可实时预览，松手应用（Esc 取消）。"))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(6.0f, 2.0f)
			[
				SAssignNew(GripBlockFeedbackText, STextBlock)
				.ColorAndOpacity(FSlateColor(FLinearColor(0.75f, 0.75f, 0.75f)))
				.AutoWrapText(true)
			]

			// 統合された衝突検査（1 ボタンで盒体設定＋抓握平面の ±X 往復命中を一括確認）
			+ SVerticalBox::Slot().AutoHeight().Padding(6.0f, 8.0f, 6.0f, 2.0f)
			[
				MakeSectionHeader(NSLOCTEXT("SplitClimbMapEditor", "SectionCheck", "碰撞检查"))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(6.0f, 2.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SButton)
					.Text(NSLOCTEXT("SplitClimbMapEditor", "RunCheckUnified", "检查抓点碰撞"))
					.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "RunCheckUnifiedTip", "核验盒体碰撞配置以及抓握平面在 ±X 方向上的 Climbable 首次命中"))
					.OnClicked(this, &SLeeMapEditorPanel::HandleRunCheck)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(6.0f, 2.0f)
			[
				SAssignNew(CheckText, STextBlock)
				.AutoWrapText(true)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "CheckPlaceholder", "载入已有抓点后点击「检查抓点碰撞」"))
			]

			// 測量
			+ SVerticalBox::Slot().AutoHeight().Padding(6.0f, 8.0f, 6.0f, 2.0f)
			[
				MakeSectionHeader(NSLOCTEXT("SplitClimbMapEditor", "SectionMeasure", "测量"))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(6.0f, 0.0f, 6.0f, 4.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 6.0f, 0.0f)
				[
					SNew(SComboBox<FLeeRefModePtr>)
					.OptionsSource(&RefModeOptions)
					.OnSelectionChanged(this, &SLeeMapEditorPanel::HandleRefModeSelected)
					.OnGenerateWidget(this, &SLeeMapEditorPanel::MakeRefModeOptionWidget)
					[
						SAssignNew(RefModeComboText, STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "RefModeCurrent", "最近三个抓点（忽略自身）"))
					]
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SButton)
					.Text(NSLOCTEXT("SplitClimbMapEditor", "ClearRefs", "清除参照"))
					.IsEnabled_Lambda([this]() { return Tool.IsValid() && Tool->GetSpecifiedRefs().Num() > 0; })
					.OnClicked(this, &SLeeMapEditorPanel::HandleClearRefs)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(6.0f, 0.0f)
			[
				SAssignNew(MeasureText, STextBlock)
				.AutoWrapText(true)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "MeasurePlaceholder", "建立预览后显示到最近抓点的距离与高差"))
			]

			// 抓点リスト（高さ上限付き・所属区块名を表示）
			+ SVerticalBox::Slot().AutoHeight().Padding(6.0f, 8.0f, 6.0f, 2.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					MakeSectionHeader(NSLOCTEXT("SplitClimbMapEditor", "SectionHoldList", "当前关卡抓点"))
				]
				+ SHorizontalBox::Slot().FillWidth(1.0f)
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SButton)
					.Text(NSLOCTEXT("SplitClimbMapEditor", "RefreshList", "刷新"))
					.OnClicked(this, &SLeeMapEditorPanel::HandleRefreshList)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(6.0f, 0.0f, 6.0f, 8.0f)
			[
				SNew(SBox)
				.MaxDesiredHeight(260.0f)
				[
					SAssignNew(HoldListView, SListView<FLeeHoldListRowPtr>)
					.ListItemsSource(&HoldRows)
					.OnGenerateRow(this, &SLeeMapEditorPanel::OnGenerateHoldRow)
					.SelectionMode(ESelectionMode::None)
				]
			]
		]
		// 2026.12.17 Lee start
		]
		// 2026.12.17 Lee end
	];
	// 2026.12.10 Lee end

	// 状態変化を購読して UI を同期する
	StateChangedHandle = Tool->OnStateChanged.Add(
		FLeeToolStateChanged::FDelegate::CreateSP(this, &SLeeMapEditorPanel::UpdateDynamicText));
	// 2026.12.11 Lee start
	EditorSelectionChangedHandle = USelection::SelectionChangedEvent.AddSP(
		this, &SLeeMapEditorPanel::HandleEditorSelectionChanged);
	// 2026.12.11 Lee end

	// 状態表示は 0.25 秒間隔で更新する
	RegisterActiveTimer(0.25f, FWidgetActiveTimerDelegate::CreateSP(this, &SLeeMapEditorPanel::HandlePanelTick));

	UpdateDynamicText();
	RefreshHoldList();
}

/** @brief パネルが登録した選択変更の購読を解除する。 */
SLeeMapEditorPanel::~SLeeMapEditorPanel()
{
	// 2026.12.11 Lee start
	USelection::SelectionChangedEvent.Remove(EditorSelectionChangedHandle);
	// 2026.12.11 Lee end
	if (Tool.IsValid())
	{
		Tool->OnStateChanged.Remove(StateChangedHandle);
	}
}

/** @brief 定期的にツールの状態を取り込み、表示の変化を反映する。 */
EActiveTimerReturnType SLeeMapEditorPanel::HandlePanelTick(double InCurrentTime, float InDeltaTime)
{
	UpdateDynamicText();
	return EActiveTimerReturnType::Continue;
}

/** @brief プレビューの数値、測定結果と選択内容を表示欄に同期する。 */
void SLeeMapEditorPanel::UpdateDynamicText()
{
	if (!Tool.IsValid())
	{
		return;
	}

	ArmCheckBox->SetIsChecked(Tool->IsModeActive() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked);
	HoldKindCheckBox->SetIsChecked(Tool->GetPlacementKind() == LeeMapEditor::ELeePlacementKind::Hold ? ECheckBoxState::Checked : ECheckBoxState::Unchecked);
	// 2026.12.10 Lee start
	// 普通岩体配置チェック・重複寸法行・旧岩体コンボは廃止。元のコードは消さない
	//RockKindCheckBox->SetIsChecked(Tool->GetPlacementKind() == LeeMapEditor::ELeePlacementKind::Rock ? ECheckBoxState::Checked : ECheckBoxState::Unchecked);
	// 2026.12.10 Lee end
	// 2026.12.05 李奕勋 start
	if (DecorationKindCheckBox.IsValid())
	{
		DecorationKindCheckBox->SetIsChecked(Tool->GetPlacementKind() == LeeMapEditor::ELeePlacementKind::Decoration ? ECheckBoxState::Checked : ECheckBoxState::Unchecked);
	}
	// 2026.12.05 李奕勋 end
	StrongTypeCheckBox->SetIsChecked(Tool->GetHoldType() == LeeMapEditor::ELeeHoldType::Strong ? ECheckBoxState::Checked : ECheckBoxState::Unchecked);
	WeakTypeCheckBox->SetIsChecked(Tool->GetHoldType() == LeeMapEditor::ELeeHoldType::Weak ? ECheckBoxState::Checked : ECheckBoxState::Unchecked);

	// 2026.12.10 Lee start
	// SizeText / RockComboText は廃止し、直近の適用結果（ActionResultText）を状態欄（ResultText）と分離して表示する。元のコードは消さない
	//const FVector CurrentSize = Tool->GetSize();
	//SizeText->SetText(FText::FromString(FString::Printf(TEXT("当前尺寸（宽×厚×高）：%.0f × %.0f × %.0f cm"), CurrentSize.X, CurrentSize.Y, CurrentSize.Z)));
	//const UStaticMesh* CurrentRockMesh = Tool->GetRockMesh();
	//RockComboText->SetText(CurrentRockMesh
	//	? FText::FromName(CurrentRockMesh->GetFName())
	//	: NSLOCTEXT("SplitClimbMapEditor", "RockCurrent", "选择岩体资产"));
	if (ActionResultText.IsValid())
	{
		const FString& ActionResult = Tool->GetLastActionResult();
		ActionResultText->SetText(ActionResult.IsEmpty()
			? FText::GetEmpty()
			: FText::FromString(FString::Printf(TEXT("最近应用：%s"), *ActionResult)));
	}
	// 2026.12.10 Lee end
	ResultText->SetText(FText::FromString(Tool->BuildStatusText()));

	// 測量表示
	FString MeasureLines;
	for (const LeeMapEditor::FLeeMeasureEntry& Entry : Tool->GetMeasurements())
	{
		const AActor* Target = Entry.Target.Get();
		if (!Target)
		{
			continue;
		}
		MeasureLines += FString::Printf(TEXT("→ %s%s：距离 %.1f cm，高差 %+.1f cm\n"),
			*Target->GetActorLabel(),
			Entry.bSpecified ? TEXT("（指定参照）") : TEXT(""),
			Entry.Distance, Entry.DeltaZ);
	}
	MeasureText->SetText(MeasureLines.IsEmpty()
		? NSLOCTEXT("SplitClimbMapEditor", "MeasureEmpty", "建立预览后显示到最近抓点的距离与高差")
		: FText::FromString(MeasureLines));

	// 検査表示
	const LeeMapEditor::FLeeCheckResult& CheckResult = Tool->GetLastCheckResult();
	if (!CheckResult.bRan)
	{
		CheckText->SetText(NSLOCTEXT("SplitClimbMapEditor", "CheckEmpty", "尚未运行检查"));
	}
	else
	{
		CheckText->SetText(FText::FromString(FString::Printf(TEXT("%s%s\n%s"),
			CheckResult.bSuccess ? TEXT("[通过] ") : TEXT("[注意] "),
			*CheckResult.FirstHitName,
			*CheckResult.Detail)));
	}

	// 2026.12.01 李奕勋 start
	// 2026.12.05 李奕勋 start
	// 抓握平面：表示スイッチと平面 X をツールの現在値へ同期する。
	// 平面 X は基準設定ではなく、レベル内の抓点に保存済みの値から解決したものを表示する。
	// （SetIsChecked はユーザー操作時のみ OnCheckStateChanged を出すため、既存チェックボックスと同じ書き方でよい）
	// 元のコードは消さない
	//RoutePlaneCheckBox->SetIsChecked(Tool->IsRoutePlaneEnabled() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked);
	//FString RoutePlaneLine;
	//if (Tool->HasRoutePlaneBase())
	//{
	//	const AActor* SourceHold = Tool->GetRoutePlaneSourceHold();
	//	RoutePlaneLine = FString::Printf(TEXT("基准：%s · 基准面 X = %.1f cm"),
	//		SourceHold ? *SourceHold->GetActorLabel() : TEXT("？"), Tool->GetRoutePlaneBaseX());
	//}
	//else
	//{
	//	RoutePlaneLine = Tool->IsRoutePlaneEnabled()
	//		? TEXT("基准：未设置（功能已启用，在下方抓点列表点「设基准」）")
	//		: TEXT("基准：未设置");
	//}
	//RoutePlaneText->SetText(FText::FromString(RoutePlaneLine));
	RoutePlaneCheckBox->SetIsChecked(Tool->IsGripPlaneVisible() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked);
	// 抓握区块の導入に伴い、状態行は GetGripBlockStatus の結果へ切り替える。元のコードは消さない
	//double PlaneX = 0.0;
	//FString PlaneSource;
	//FString RoutePlaneLine;
	//if (Tool->ResolveGripPlane(PlaneX, PlaneSource))
	//{
	//	RoutePlaneLine = FString::Printf(TEXT("抓握平面：X = %.2f cm（%s）"), PlaneX, *PlaneSource);
	//}
	//else
	//{
	//	RoutePlaneLine = TEXT("抓握平面：尚未确定（关卡内还没有已迁移的抓点）");
	//}
	//RoutePlaneText->SetText(FText::FromString(RoutePlaneLine));
	RoutePlaneText->SetText(FText::FromString(Tool->GetGripBlockStatus()));

	// 区块コンボの表示名を現在有効な区块へ同期する
	// 2026.12.10 Lee start
	// 毎 0.25 秒の全レベル投票（GetGripBlocks）をやめ、軽量な GetActiveGripBlockName を使用する。
	// また、ビューポートドラッグ等で更新されたツール側フィードバックも統一欄へ反映する。元のコードは消さない
	//const FGuid ActiveBlockId = Tool->GetActiveGripBlockId();
	//TArray<FLeeMapEditorTool::FGripBlockOption> GripBlocks;
	//Tool->GetGripBlocks(GripBlocks);
	//FText GripBlockLabel = NSLOCTEXT("SplitClimbMapEditor", "GripBlockComboNone", "抓握区块：未选择");
	//for (const FLeeMapEditorTool::FGripBlockOption& BlockOption : GripBlocks)
	//{
	//	if (ActiveBlockId.IsValid() && BlockOption.Id == ActiveBlockId)
	//	{
	//		GripBlockLabel = FText::FromString(BlockOption.Name);
	//		break;
	//	}
	//}
	if (GripBlockComboText.IsValid())
	{
		GripBlockComboText->SetText(FText::FromString(Tool->GetActiveGripBlockName()));
	}
	CachedGripBlockPlaneX = Tool->GetActiveGripBlockPlaneX();
	CachedGripBlockEffectiveSize = Tool->GetActiveGripBlockEffectiveSize();
	bCachedGripBlockHasManualSize = Tool->GetActiveGripBlockSize().IsSet();
	if (GripBlockFeedbackText.IsValid())
	{
		const FString& ToolFeedback = Tool->GetLastGripBlockFeedback();
		if (ToolFeedback != LastDisplayedGripBlockFeedback)
		{
			LastDisplayedGripBlockFeedback = ToolFeedback;
			GripBlockFeedbackText->SetText(FText::FromString(ToolFeedback));
		}
	}
	// 2026.12.10 Lee end
	// 2026.12.05 李奕勋 end
	// 2026.12.01 李奕勋 end

	// 2026.12.11 Lee start
	// 現在選択中の静的メッシュの分類・対プレイヤー衝突を実コンポーネント状態から集計表示する
	const LeeMeshKind::FSelectionSummary SelSummary = LeeMeshKind::SummarizeSelection();
	CachedManagedSelectionCount = SelSummary.TotalManaged;
	bCachedHasNonDecorNoCollision = SelSummary.bHasNonDecorNoCollision;

	if (ApplyDefaultColOnKindCheckBox.IsValid())
	{
		ApplyDefaultColOnKindCheckBox->SetIsChecked(
			bApplyDefaultCollisionOnSetKind ? ECheckBoxState::Checked : ECheckBoxState::Unchecked);
	}

	if (MeshKindSelectionText.IsValid())
	{
		if (SelSummary.TotalManaged == 0)
		{
			const FString EmptyLine = (SelSummary.SkippedNonManaged > 0)
				? FString::Printf(TEXT("当前未选中可管理的静态网格（已跳过 %d 个非静态网格对象）"), SelSummary.SkippedNonManaged)
				: TEXT("当前未选中静态网格（选中单个可单独修改，框选多个可批量修改）");
			MeshKindSelectionText->SetText(FText::FromString(EmptyLine));
		}
		else
		{
			const FString SkipNote = (SelSummary.SkippedNonManaged > 0)
				? FString::Printf(TEXT("（另跳过 %d 个）"), SelSummary.SkippedNonManaged)
				: TEXT("");
			MeshKindSelectionText->SetText(FText::FromString(FString::Printf(
				TEXT("已选 %d 个静态网格%s：平台 %d · 岩壁 %d · 抓点 %d · 装饰 %d · 未分类 %d"),
				SelSummary.TotalManaged,
				*SkipNote,
				SelSummary.KindCounts[static_cast<uint8>(LeeMeshKind::EKind::Platform)],
				SelSummary.KindCounts[static_cast<uint8>(LeeMeshKind::EKind::Wall)],
				SelSummary.KindCounts[static_cast<uint8>(LeeMeshKind::EKind::Hold)],
				SelSummary.KindCounts[static_cast<uint8>(LeeMeshKind::EKind::Decoration)],
				SelSummary.KindCounts[static_cast<uint8>(LeeMeshKind::EKind::None)])));
		}
	}

	if (MeshKindCollisionText.IsValid() && SelSummary.TotalManaged > 0)
	{
		MeshKindCollisionText->SetText(FText::FromString(FString::Printf(
			TEXT("玩家碰撞：阻挡 %d · 穿透 %d · 无碰撞 %d · 其他 %d"),
			SelSummary.CollisionCounts[static_cast<uint8>(LeeMeshKind::EPawnCollision::Block)],
			SelSummary.CollisionCounts[static_cast<uint8>(LeeMeshKind::EPawnCollision::Ignore)],
			SelSummary.CollisionCounts[static_cast<uint8>(LeeMeshKind::EPawnCollision::NoCollision)],
			SelSummary.CollisionCounts[static_cast<uint8>(LeeMeshKind::EPawnCollision::Other)])));
	}
	// 2026.12.11 Lee end
}

/** @brief レベルのホールドを読み直して一覧行を再構成する。 */
void SLeeMapEditorPanel::RefreshHoldList()
{
	HoldRows.Reset();
	for (AActor* HoldActor : Tool->CollectHoldActors())
	{
		const FLeeHoldListRowPtr Row = MakeShared<FLeeHoldListRow>();
		Row->Actor = HoldActor;
		Row->Label = HoldActor->GetActorLabel();
		Row->Tags = HoldActor->Tags.Contains(LeeMapEditor::HoldStrongTag) ? TEXT("GripStrong") : TEXT("GripWeak");
		const FVector Location = HoldActor->GetActorLocation();
		Row->Position = FString::Printf(TEXT("(%.0f, %.0f, %.0f)"), Location.X, Location.Y, Location.Z);
		// 2026.12.10 Lee start
		Row->BlockName = Tool->GetHoldBlockDisplayName(HoldActor);
		// 2026.12.10 Lee end
		HoldRows.Add(Row);
	}
	if (HoldListView.IsValid())
	{
		HoldListView->RequestListRefresh();
	}
}

/** @brief 手動更新ボタンからホールド一覧を再取得する。 */
FReply SLeeMapEditorPanel::HandleRefreshList()
{
	RefreshHoldList();
	return FReply::Handled();
}

/** @brief 配置入力を受け付ける状態と通常選択を切り替える。 */
void SLeeMapEditorPanel::HandleArmToggled(ECheckBoxState NewState)
{
	Tool->SetArmed(NewState == ECheckBoxState::Checked);
}

/** @brief チェックされた配置種別に応じて操作欄を切り替える。 */
void SLeeMapEditorPanel::HandlePlacementKindToggled(ECheckBoxState NewState, LeeMapEditor::ELeePlacementKind InKind)
{
	if (NewState == ECheckBoxState::Checked)
	{
		Tool->SetPlacementKind(InKind);
	}
	UpdateDynamicText();
}

/** @brief 有効にした強度を次のホールド設定に反映する。 */
void SLeeMapEditorPanel::HandleHoldTypeToggled(ECheckBoxState NewState, LeeMapEditor::ELeeHoldType InType)
{
	if (NewState == ECheckBoxState::Checked)
	{
		Tool->SetHoldType(InType);
	}
	UpdateDynamicText();
}

/** @brief 現在の強度に対応する標準寸法へ戻す。 */
FReply SLeeMapEditorPanel::HandleRestorePreset()
{
	Tool->RestorePresetSize();
	return FReply::Handled();
}

/** @brief 接線の横方向の移動量をプレビューに反映する。 */
void SLeeMapEditorPanel::HandleOffsetUChanged(double InValue)
{
	Tool->SetOffsetU(InValue);
}

/** @brief 接線の縦方向の移動量をプレビューに反映する。 */
void SLeeMapEditorPanel::HandleOffsetVChanged(double InValue)
{
	Tool->SetOffsetV(InValue);
}

/** @brief 面の法線を軸とする回転角を更新する。 */
void SLeeMapEditorPanel::HandleAngleChanged(double InValue)
{
	Tool->SetAngleDeg(InValue);
}

/** @brief 面から法線方向へ離す距離を更新する。 */
void SLeeMapEditorPanel::HandleOffsetNChanged(double InValue)
{
	Tool->SetOffsetN(InValue);
}

/** @brief プレビューの幅を変更する。 */
void SLeeMapEditorPanel::HandleSizeXChanged(double InValue)
{
	Tool->SetSizeX(InValue);
}

/** @brief プレビューの厚みを変更する。 */
void SLeeMapEditorPanel::HandleSizeYChanged(double InValue)
{
	Tool->SetSizeY(InValue);
}

/** @brief プレビューの高さを変更する。 */
void SLeeMapEditorPanel::HandleSizeZChanged(double InValue)
{
	Tool->SetSizeZ(InValue);
}

// 2026.12.10 Lee start
// 步进行廃止に伴い未使用。元のコードは消さない
//void SLeeMapEditorPanel::HandleStepChanged(double InValue)
//{
//	Tool->SetStepCm(InValue);
//}
// 2026.12.10 Lee end

/** @brief 現在の配置種別に合わせてプレビューをレベルに反映する。 */
FReply SLeeMapEditorPanel::HandleApply()
{
	// 2026.12.05 李奕勋 start
	// 2026.12.10 Lee start
	// 普通岩体配置モード廃止に伴い Decoration と Hold のみ分岐し、早期拒否も含め結果を ActionResultText へ確実に表示する。元のコードは消さない
	//FString ResultMessage;
	//switch (Tool->GetPlacementKind())
	//{
	//	case LeeMapEditor::ELeePlacementKind::Rock:
	//		ResultMessage = Tool->ApplyRock();
	//		break;
	//	case LeeMapEditor::ELeePlacementKind::Decoration:
	//		ResultMessage = Tool->ApplyDecoration();
	//		break;
	//	case LeeMapEditor::ELeePlacementKind::Hold:
	//	default:
	//		ResultMessage = Tool->ApplyHold();
	//		break;
	//}
	const FString ResultMessage = (Tool->GetPlacementKind() == LeeMapEditor::ELeePlacementKind::Decoration)
		? Tool->ApplyDecoration()
		: Tool->ApplyHold();
	// 2026.12.10 Lee end
	// 2026.12.05 李奕勋 end
	UE_LOG(LogLeeSplitClimbMapEditor, Log, TEXT("%s"), *ResultMessage);
	RefreshHoldList();
	UpdateDynamicText();
	// 2026.12.10 Lee start
	if (ActionResultText.IsValid() && !ResultMessage.IsEmpty())
	{
		ActionResultText->SetText(FText::FromString(FString::Printf(TEXT("最近应用：%s"), *ResultMessage)));
	}
	// 2026.12.10 Lee end
	return FReply::Handled();
}

/** @brief 未適用の配置プレビューを取り消す。 */
FReply SLeeMapEditorPanel::HandleCancel()
{
	Tool->CancelPreview();
	UpdateDynamicText();
	return FReply::Handled();
}

/** @brief 貼り付け先の岩をビューポートから選ぶ状態にする。 */
FReply SLeeMapEditorPanel::HandlePickRock()
{
	Tool->SetPickMode(LeeMapEditor::ELeePickMode::Rock);
	UpdateDynamicText();
	return FReply::Handled();
}

/** @brief 対象ホールドをビューポートから選ぶ状態にする。 */
FReply SLeeMapEditorPanel::HandlePickHold()
{
	Tool->SetPickMode(LeeMapEditor::ELeePickMode::Hold);
	UpdateDynamicText();
	return FReply::Handled();
}

// 2026.12.10 Lee start
// 参照拾取・外側逆引き・岩体コンボ・検査モードコンボの各ハンドラは統合・廃止のため退避する。元のコードは消さない
//FReply SLeeMapEditorPanel::HandlePickReference()
//{
//	Tool->SetPickMode(LeeMapEditor::ELeePickMode::Reference);
//	UpdateDynamicText();
//	return FReply::Handled();
//}
// 2026.12.10 Lee end

/** @brief 手動指定した貼り付け先を解除する。 */
FReply SLeeMapEditorPanel::HandleClearAttach()
{
	Tool->ClearAttachOverride();
	UpdateDynamicText();
	return FReply::Handled();
}

/** @brief 測定用に指定した参照ホールドをすべて外す。 */
FReply SLeeMapEditorPanel::HandleClearRefs()
{
	Tool->ClearSpecifiedRefs();
	UpdateDynamicText();
	return FReply::Handled();
}

/** @brief ホールドの判定を検査して結果欄に反映する。 */
FReply SLeeMapEditorPanel::HandleRunCheck()
{
	Tool->RunCheck();
	UpdateDynamicText();
	return FReply::Handled();
}

// 2026.12.10 Lee start
//FReply SLeeMapEditorPanel::HandleRunReverseProbe()
//{
//	Tool->RunReverseProbe();
//	UpdateDynamicText();
//	return FReply::Handled();
//}
//
//void SLeeMapEditorPanel::HandleRockSelected(FLeeRockEntryPtr InEntry, ESelectInfo::Type InSelectInfo)
//{
//	if (InEntry.IsValid())
//	{
//		Tool->SetRockMesh(*InEntry);
//	}
//	UpdateDynamicText();
//}
// 2026.12.10 Lee end

/** @brief 測定対象を近傍から選ぶか手動で指定するかを切り替える。 */
void SLeeMapEditorPanel::HandleRefModeSelected(FLeeRefModePtr InMode, ESelectInfo::Type InSelectInfo)
{
	if (InMode.IsValid())
	{
		Tool->SetRefMode(*InMode);
		RefModeComboText->SetText((*InMode == LeeMapEditor::ELeeRefMode::Nearest3)
			? NSLOCTEXT("SplitClimbMapEditor", "RefNearest3", "最近三个抓点（忽略自身）")
			: NSLOCTEXT("SplitClimbMapEditor", "RefSpecified", "指定参照"));
	}
	UpdateDynamicText();
}

// 2026.12.10 Lee start
//void SLeeMapEditorPanel::HandleCheckModeSelected(FLeeCheckModePtr InMode, ESelectInfo::Type InSelectInfo)
//{
//	...
//}
//
//TSharedRef<SWidget> SLeeMapEditorPanel::MakeRockOptionWidget(FLeeRockEntryPtr InEntry)
//{
//	...
//}
// 2026.12.10 Lee end

/** @brief 参照先の選択方法をメニュー用の文言に変換する。 */
TSharedRef<SWidget> SLeeMapEditorPanel::MakeRefModeOptionWidget(FLeeRefModePtr InMode)
{
	if (!InMode.IsValid())
	{
		return SNullWidget::NullWidget;
	}
	return SNew(STextBlock).Text((*InMode == LeeMapEditor::ELeeRefMode::Nearest3)
		? NSLOCTEXT("SplitClimbMapEditor", "RefNearest3Opt", "最近三个抓点（忽略自身）")
		: NSLOCTEXT("SplitClimbMapEditor", "RefSpecifiedOpt", "指定参照"));
}

// 2026.12.10 Lee start
//TSharedRef<SWidget> SLeeMapEditorPanel::MakeCheckModeOptionWidget(FLeeCheckModePtr InMode)
//{
//	...
//}
// 2026.12.10 Lee end

/** @brief 行に対応するホールドをビューポートで表示する。 */
FReply SLeeMapEditorPanel::HandleLocateHoldClicked(FLeeHoldListRowPtr InRow)
{
	if (InRow.IsValid() && InRow->Actor.IsValid())
	{
		Tool->LocateHold(InRow->Actor.Get());
	}
	return FReply::Handled();
}

/** @brief 行に対応する既存ホールドを編集対象として読み込む。 */
FReply SLeeMapEditorPanel::HandleEditHoldClicked(FLeeHoldListRowPtr InRow)
{
	if (InRow.IsValid() && InRow->Actor.IsValid())
	{
		Tool->StartEditHold(InRow->Actor.Get());
	}
	UpdateDynamicText();
	return FReply::Handled();
}

/** @brief チェック状態に応じて測定の参照先を追加または解除する。 */
void SLeeMapEditorPanel::HandleRowReferenceToggled(ECheckBoxState NewState, FLeeHoldListRowPtr InRow)
{
	if (!InRow.IsValid() || !InRow->Actor.IsValid())
	{
		return;
	}
	if (NewState == ECheckBoxState::Checked)
	{
		Tool->AddSpecifiedRef(InRow->Actor.Get());
	}
	else
	{
		Tool->RemoveSpecifiedRef(InRow->Actor.Get());
	}
	UpdateDynamicText();
}

/** @brief ホールドの位置情報と編集・参照操作を一行にまとめる。 */
TSharedRef<ITableRow> SLeeMapEditorPanel::OnGenerateHoldRow(FLeeHoldListRowPtr InRow, const TSharedRef<STableViewBase>& OwnerTable)
{
	const bool bIsReference = Tool->GetSpecifiedRefs().Contains(InRow->Actor.Get());
	// 2026.12.01 李奕勋 start
	// 2026.12.05 李奕勋 start
	// 基準設定は廃止した（行の「基准中」表示は使わない）。元のコードは消さない
	// この行が路線抓握平面の基準元抓点か（設基准・解除後に RefreshHoldList で再構築されて反映される）
	//const bool bIsRoutePlaneBase = (Tool->GetRoutePlaneSourceHold() == InRow->Actor.Get());
	// 2026.12.05 李奕勋 end
	// 2026.12.01 李奕勋 end
	return SNew(STableRow<FLeeHoldListRowPtr>, OwnerTable)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2.0f, 2.0f, 8.0f, 2.0f)
			[
				SNew(STextBlock).Text(FText::FromString(InRow->Label))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 2.0f, 8.0f, 2.0f)
			[
				SNew(STextBlock)
				.ColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.6f, 0.6f)))
				.Text(FText::FromString(InRow->Tags))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 2.0f, 8.0f, 2.0f)
			[
				SNew(STextBlock)
				.ColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.6f, 0.6f)))
				// 2026.12.10 Lee start
				// 座標の代わりに所属区块名を表示する（ツールチップで元座標を確認可能）。元のコードは消さない
				//.Text(FText::FromString(InRow->Position))
				.Text(FText::FromString(FString::Printf(TEXT("[%s]"), *InRow->BlockName)))
				.ToolTipText(FText::FromString(InRow->Position))
				// 2026.12.10 Lee end
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 2.0f, 4.0f, 2.0f)
			[
				SNew(SCheckBox)
				.IsChecked(bIsReference ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
				.OnCheckStateChanged(this, &SLeeMapEditorPanel::HandleRowReferenceToggled, InRow)
				[
					SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "RowRef", "参照"))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 2.0f, 4.0f, 2.0f)
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "RowLocate", "定位"))
				.OnClicked(this, &SLeeMapEditorPanel::HandleLocateHoldClicked, InRow)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 2.0f)
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "RowEdit", "编辑"))
				.OnClicked(this, &SLeeMapEditorPanel::HandleEditHoldClicked, InRow)
			]
			// 2026.12.01 李奕勋 start
			// 2026.12.05 李奕勋 start
			// 行の「设基准」ボタンは廃止した。元のコードは消さない
			// 基準元の行は「基準中」表示（再クリックで同じ基準を再設定できる）
			//+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 2.0f)
			//[
			//	SNew(SButton)
			//	.Text(bIsRoutePlaneBase
			//		? NSLOCTEXT("SplitClimbMapEditor", "RowRoutePlaneBaseCurrent", "基准中")
			//		: NSLOCTEXT("SplitClimbMapEditor", "RowRoutePlaneBase", "设基准"))
			//	.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "RowRoutePlaneBaseTip", "以该抓点外正面的世界 X 作为路线抓握平面基准，并自动启用该功能"))
			//	.OnClicked(this, &SLeeMapEditorPanel::HandleSetRoutePlaneBaseClicked, InRow)
			//]
			// 2026.12.05 李奕勋 end
			// 2026.12.01 李奕勋 end
		];
}

// 2026.12.01 李奕勋 start
// 2026.12.05 李奕勋 start
/** @brief 登攀面の重ね描きだけを切り替える。 */
void SLeeMapEditorPanel::HandleGripPlaneVisibleToggled(ECheckBoxState NewState)
{
	// 表示専用のスイッチ。適用・烘焙・衝突には使わない
	Tool->SetGripPlaneVisible(NewState == ECheckBoxState::Checked);
	UpdateDynamicText();
}
// 2026.12.05 李奕勋 end

// 2026.12.05 李奕勋 start
// 旧ハンドラ：「启用」チェック・「清除基准」・行の「设基准」。基準設定の廃止に伴い使わない。元のコードは消さない
//void SLeeMapEditorPanel::HandleRoutePlaneEnabledToggled(ECheckBoxState NewState)
//{
//	Tool->SetRoutePlaneEnabled(NewState == ECheckBoxState::Checked);
//	UpdateDynamicText();
//}
//
//FReply SLeeMapEditorPanel::HandleClearRoutePlaneBase()
//{
//	Tool->ClearRoutePlaneBase();
//	// 行表示の「基準中」を外すためリストを再構築する
//	RefreshHoldList();
//	UpdateDynamicText();
//	return FReply::Handled();
//}
//
//FReply SLeeMapEditorPanel::HandleSetRoutePlaneBaseClicked(FLeeHoldListRowPtr InRow)
//{
//	if (InRow.IsValid() && InRow->Actor.IsValid())
//	{
//		Tool->SetRoutePlaneBaseFromHold(InRow->Actor.Get());
//	}
//	// 行表示の「基準中」を反映するためリストを再構築する
//	RefreshHoldList();
//	UpdateDynamicText();
//	return FReply::Handled();
//}
// 2026.12.05 李奕勋 end
// 2026.12.01 李奕勋 end

// 2026.12.05 李奕勋 start
/** @brief メニューを開いた時点のブロック一覧を選択肢にする。 */
TSharedRef<SWidget> SLeeMapEditorPanel::MakeGripBlockMenu()
{
	// コンボを開くたびに現在の区块一覧を取得して作り直す
	const FGuid ActiveBlockId = Tool->GetActiveGripBlockId();
	TArray<FLeeMapEditorTool::FGripBlockOption> GripBlocks;
	Tool->GetGripBlocks(GripBlocks);

	FMenuBuilder MenuBuilder(true, nullptr);
	if (GripBlocks.Num() == 0)
	{
		MenuBuilder.AddMenuEntry(
			NSLOCTEXT("SplitClimbMapEditor", "GripBlockMenuEmpty", "暂无区块（先用下方按钮创建）"),
			NSLOCTEXT("SplitClimbMapEditor", "GripBlockMenuEmptyTip", "关卡中还没有抓握区块"),
			FSlateIcon(),
			FUIAction(FExecuteAction::CreateLambda([]() {})));
	}
	else
	{
		for (const FLeeMapEditorTool::FGripBlockOption& BlockOption : GripBlocks)
		{
			const bool bIsActive = ActiveBlockId.IsValid() && BlockOption.Id == ActiveBlockId;
			FString EntryLabel = BlockOption.Name;
			if (bIsActive)
			{
				EntryLabel += TEXT("（当前）");
			}
			if (BlockOption.PlaneX.IsSet())
			{
				EntryLabel += FString::Printf(TEXT("  X = %.2f cm"), BlockOption.PlaneX.GetValue());
			}
			MenuBuilder.AddMenuEntry(
				FText::FromString(EntryLabel),
				FText::FromString(BlockOption.Name),
				FSlateIcon(),
				FUIAction(FExecuteAction::CreateSP(this, &SLeeMapEditorPanel::HandleGripBlockSelected, BlockOption.Id)));
		}
	}
	return MenuBuilder.MakeWidget();
}

/** @brief 選択したブロックに調整対象を切り替える。 */
void SLeeMapEditorPanel::HandleGripBlockSelected(FGuid InId)
{
	Tool->SetActiveGripBlockId(InId);
	UpdateDynamicText();
}

/** @brief 選択中のホールドから新しいブロックを作成する。 */
FReply SLeeMapEditorPanel::HandleCreateGripBlockClicked()
{
	if (GripBlockFeedbackText.IsValid())
	{
		const FString Result = Tool->CreateGripBlockFromSelection();
		LastDisplayedGripBlockFeedback = Tool->GetLastGripBlockFeedback();
		GripBlockFeedbackText->SetText(FText::FromString(Result));
	}
	RefreshHoldList();
	UpdateDynamicText();
	return FReply::Handled();
}

/** @brief 選択したホールドの所属を現在のブロックへ変更する。 */
FReply SLeeMapEditorPanel::HandleMoveHoldsToBlockClicked()
{
	if (GripBlockFeedbackText.IsValid())
	{
		const FString Result = Tool->MoveSelectedHoldsToActiveGripBlock();
		LastDisplayedGripBlockFeedback = Tool->GetLastGripBlockFeedback();
		GripBlockFeedbackText->SetText(FText::FromString(Result));
	}
	RefreshHoldList();
	UpdateDynamicText();
	return FReply::Handled();
}

/** @brief 入力を確定して登攀面のワールド X 座標を更新する。 */
void SLeeMapEditorPanel::HandleGripPlaneDepthCommitted(double InValue, ETextCommit::Type InCommitType)
{
	// 2026.12.10 Lee start
	if ((FPlatformTime::Seconds() - LastBlockDepthSliderCommitTime) < 0.05)
	{
		return;
	}
	if (bDraggingBlockDepthSlider || !Tool.IsValid())
	{
		return;
	}
	// 2026.12.10 Lee end
	// キャンセル（Esc）は反映しない
	// 2026.12.05 李奕勋 start
	//（UE 5.9 に ETextCommit::Cancel は存在しない。Esc によるクリアは OnCleared として届く）
	//if (InCommitType == ETextCommit::Cancel)
	if (InCommitType == ETextCommit::OnCleared)
	// 2026.12.05 李奕勋 end
	{
		Tool->CancelGripBlockSizePreview();
		return;
	}

	// 現在の平面 X とほぼ同じ入力はトランザクションを起こさない
	const TOptional<double> CurrentX = GetGripPlaneDepthValue();
	if (CurrentX.IsSet() && FMath::IsNearlyEqual(CurrentX.GetValue(), InValue, 0.01))
	{
		return;
	}

	if (GripBlockFeedbackText.IsValid())
	{
		const FString Result = Tool->SetActiveGripBlockDepth(InValue);
		LastDisplayedGripBlockFeedback = Tool->GetLastGripBlockFeedback();
		GripBlockFeedbackText->SetText(FText::FromString(Result));
	}
	UpdateDynamicText();
}

/** @brief 編集中のブロックから表示可能な深度を取得する。 */
TOptional<double> SLeeMapEditorPanel::GetGripPlaneDepthValue() const
{
	// 2026.12.10 Lee start
	// Slate 毎フレーム評価時の全レベル走査をやめ、UpdateDynamicText で同期済みのキャッシュ値を O(1) で返す。元のコードは消さない
	//const FGuid ActiveBlockId = Tool->GetActiveGripBlockId();
	//TArray<FLeeMapEditorTool::FGripBlockOption> GripBlocks;
	//Tool->GetGripBlocks(GripBlocks);
	//for (const FLeeMapEditorTool::FGripBlockOption& BlockOption : GripBlocks)
	//{
	//	if (ActiveBlockId.IsValid() && BlockOption.Id == ActiveBlockId)
	//	{
	//		return BlockOption.PlaneX;
	//	}
	//}
	//return TOptional<double>();
	return CachedGripBlockPlaneX;
	// 2026.12.10 Lee end
}

/** @brief 現在のブロックで深度を編集できるか判定する。 */
bool SLeeMapEditorPanel::IsGripPlaneDepthEnabled() const
{
	// 有効な明示区块（平面 X が確定済み）のときだけ入力を許可する
	return GetGripPlaneDepthValue().IsSet();
}
// 2026.12.05 李奕勋 end

// 2026.12.10 Lee start
/** @brief ドラッグ開始時の深度を一時値に取り込む。 */
void SLeeMapEditorPanel::HandleGripPlaneDepthSliderBegin()
{
	if (!Tool.IsValid())
	{
		return;
	}
	bDraggingBlockDepthSlider = true;
	DraggingBlockDepthX = CachedGripBlockPlaneX.Get(0.0);
}

/** @brief 確定前の深度で平面をプレビューする。 */
void SLeeMapEditorPanel::HandleGripPlaneDepthChanged(double InValue)
{
	if (!bDraggingBlockDepthSlider || !Tool.IsValid())
	{
		return;
	}
	DraggingBlockDepthX = InValue;
	Tool->PreviewActiveGripBlockDepth(DraggingBlockDepthX);
}

/** @brief ドラッグ中の深度変更を一度だけ確定する。 */
void SLeeMapEditorPanel::HandleGripPlaneDepthSliderEnd(double InValue)
{
	if (!Tool.IsValid())
	{
		bDraggingBlockDepthSlider = false;
		return;
	}
	DraggingBlockDepthX = InValue;
	bDraggingBlockDepthSlider = false;
	LastBlockDepthSliderCommitTime = FPlatformTime::Seconds();
	Tool->PreviewActiveGripBlockDepth(DraggingBlockDepthX);
	const FString Result = Tool->CommitGripBlockDepthPreview();
	if (GripBlockFeedbackText.IsValid() && !Result.IsEmpty())
	{
		LastDisplayedGripBlockFeedback = Tool->GetLastGripBlockFeedback();
		GripBlockFeedbackText->SetText(FText::FromString(Result));
	}
	UpdateDynamicText();
}

/** @brief ドラッグ中の仮値または確定した深度を表示する。 */
double SLeeMapEditorPanel::GetGripPlaneDepthSpinValue() const
{
	if (bDraggingBlockDepthSlider)
	{
		return DraggingBlockDepthX;
	}
	return CachedGripBlockPlaneX.Get(0.0);
}

/** @brief 幅と高さのドラッグに使う初期寸法を保持する。 */
void SLeeMapEditorPanel::HandleGripBlockSizeSliderBegin()
{
	if (!Tool.IsValid())
	{
		return;
	}
	bDraggingBlockSizeSlider = true;
	const TOptional<FVector2D> CurrentSize = Tool->GetActiveGripBlockEffectiveSize();
	DraggingBlockSize = CurrentSize.Get(FVector2D(200.0, 200.0));
}

/** @brief 高さを保ったまま幅の変更をプレビューする。 */
void SLeeMapEditorPanel::HandleGripBlockWidthChanged(double InValue)
{
	if (!bDraggingBlockSizeSlider || !Tool.IsValid())
	{
		return;
	}
	DraggingBlockSize.X = FMath::Max(InValue, LeeMapEditor::MinGripBlockSizeCm);
	Tool->PreviewActiveGripBlockSize(DraggingBlockSize);
}

/** @brief 幅を保ったまま高さの変更をプレビューする。 */
void SLeeMapEditorPanel::HandleGripBlockHeightChanged(double InValue)
{
	if (!bDraggingBlockSizeSlider || !Tool.IsValid())
	{
		return;
	}
	DraggingBlockSize.Y = FMath::Max(InValue, LeeMapEditor::MinGripBlockSizeCm);
	Tool->PreviewActiveGripBlockSize(DraggingBlockSize);
}

/** @brief 幅のドラッグ終了時に表示範囲を確定する。 */
void SLeeMapEditorPanel::HandleGripBlockWidthSliderEnd(double InValue)
{
	if (!Tool.IsValid())
	{
		bDraggingBlockSizeSlider = false;
		return;
	}
	DraggingBlockSize.X = FMath::Max(InValue, LeeMapEditor::MinGripBlockSizeCm);
	bDraggingBlockSizeSlider = false;
	LastBlockSizeSliderCommitTime = FPlatformTime::Seconds();
	Tool->PreviewActiveGripBlockSize(DraggingBlockSize);
	const FString Result = Tool->CommitGripBlockSizePreview();
	if (GripBlockFeedbackText.IsValid() && !Result.IsEmpty())
	{
		LastDisplayedGripBlockFeedback = Tool->GetLastGripBlockFeedback();
		GripBlockFeedbackText->SetText(FText::FromString(Result));
	}
	UpdateDynamicText();
}

/** @brief 高さのドラッグ終了時に表示範囲を確定する。 */
void SLeeMapEditorPanel::HandleGripBlockHeightSliderEnd(double InValue)
{
	if (!Tool.IsValid())
	{
		bDraggingBlockSizeSlider = false;
		return;
	}
	DraggingBlockSize.Y = FMath::Max(InValue, LeeMapEditor::MinGripBlockSizeCm);
	bDraggingBlockSizeSlider = false;
	LastBlockSizeSliderCommitTime = FPlatformTime::Seconds();
	Tool->PreviewActiveGripBlockSize(DraggingBlockSize);
	const FString Result = Tool->CommitGripBlockSizePreview();
	if (GripBlockFeedbackText.IsValid() && !Result.IsEmpty())
	{
		LastDisplayedGripBlockFeedback = Tool->GetLastGripBlockFeedback();
		GripBlockFeedbackText->SetText(FText::FromString(Result));
	}
	UpdateDynamicText();
}

/** @brief ドラッグ終了直後の重複を避けて入力した幅を確定する。 */
void SLeeMapEditorPanel::HandleGripBlockWidthCommitted(double InValue, ETextCommit::Type InCommitType)
{
	if ((FPlatformTime::Seconds() - LastBlockSizeSliderCommitTime) < 0.05)
	{
		return;
	}
	if (bDraggingBlockSizeSlider || !Tool.IsValid())
	{
		return;
	}
	if (InCommitType == ETextCommit::OnCleared)
	{
		Tool->CancelGripBlockSizePreview();
		return;
	}
	const TOptional<FVector2D> CurrentSize = Tool->GetActiveGripBlockEffectiveSize();
	if (!CurrentSize.IsSet())
	{
		return;
	}
	const double ClampedW = FMath::Max(InValue, LeeMapEditor::MinGripBlockSizeCm);
	if (Tool->GetActiveGripBlockSize().IsSet() && FMath::IsNearlyEqual(CurrentSize->X, ClampedW, 0.01))
	{
		return;
	}
	const FString Result = Tool->SetActiveGripBlockSize(FVector2D(ClampedW, CurrentSize->Y));
	if (GripBlockFeedbackText.IsValid())
	{
		LastDisplayedGripBlockFeedback = Tool->GetLastGripBlockFeedback();
		GripBlockFeedbackText->SetText(FText::FromString(Result));
	}
	UpdateDynamicText();
}

/** @brief ドラッグ終了直後の重複を避けて入力した高さを確定する。 */
void SLeeMapEditorPanel::HandleGripBlockHeightCommitted(double InValue, ETextCommit::Type InCommitType)
{
	if ((FPlatformTime::Seconds() - LastBlockSizeSliderCommitTime) < 0.05)
	{
		return;
	}
	if (bDraggingBlockSizeSlider || !Tool.IsValid())
	{
		return;
	}
	if (InCommitType == ETextCommit::OnCleared)
	{
		Tool->CancelGripBlockSizePreview();
		return;
	}
	const TOptional<FVector2D> CurrentSize = Tool->GetActiveGripBlockEffectiveSize();
	if (!CurrentSize.IsSet())
	{
		return;
	}
	const double ClampedH = FMath::Max(InValue, LeeMapEditor::MinGripBlockSizeCm);
	if (Tool->GetActiveGripBlockSize().IsSet() && FMath::IsNearlyEqual(CurrentSize->Y, ClampedH, 0.01))
	{
		return;
	}
	const FString Result = Tool->SetActiveGripBlockSize(FVector2D(CurrentSize->X, ClampedH));
	if (GripBlockFeedbackText.IsValid())
	{
		LastDisplayedGripBlockFeedback = Tool->GetLastGripBlockFeedback();
		GripBlockFeedbackText->SetText(FText::FromString(Result));
	}
	UpdateDynamicText();
}

/** @brief 手動指定の表示範囲を解除して自動計算に戻す。 */
FReply SLeeMapEditorPanel::HandleResetGripBlockSizeClicked()
{
	if (Tool.IsValid())
	{
		Tool->CancelGripBlockSizePreview();
		const FString Result = Tool->SetActiveGripBlockBounds(TOptional<FBox2D>());
		if (GripBlockFeedbackText.IsValid())
		{
			LastDisplayedGripBlockFeedback = Tool->GetLastGripBlockFeedback();
			GripBlockFeedbackText->SetText(FText::FromString(Result));
		}
		UpdateDynamicText();
	}
	return FReply::Handled();
}

/** @brief 表示する幅を編集中の値と保持値から選ぶ。 */
double SLeeMapEditorPanel::GetGripBlockWidthValue() const
{
	if (bDraggingBlockSizeSlider)
	{
		return DraggingBlockSize.X;
	}
	return CachedGripBlockEffectiveSize.IsSet() ? CachedGripBlockEffectiveSize->X : 0.0;
}

/** @brief 表示する高さを編集中の値と保持値から選ぶ。 */
double SLeeMapEditorPanel::GetGripBlockHeightValue() const
{
	if (bDraggingBlockSizeSlider)
	{
		return DraggingBlockSize.Y;
	}
	return CachedGripBlockEffectiveSize.IsSet() ? CachedGripBlockEffectiveSize->Y : 0.0;
}

/** @brief 配置対象がホールドの時だけ専用欄を表示する。 */
EVisibility SLeeMapEditorPanel::GetHoldOnlyVisibility() const
{
	return (!Tool.IsValid() || Tool->GetPlacementKind() == LeeMapEditor::ELeePlacementKind::Hold)
		? EVisibility::Visible
		: EVisibility::Collapsed;
}

/** @brief 配置対象が装飾の時だけメッシュ選択欄を表示する。 */
EVisibility SLeeMapEditorPanel::GetDecorationOnlyVisibility() const
{
	return (Tool.IsValid() && Tool->GetPlacementKind() == LeeMapEditor::ELeePlacementKind::Decoration)
		? EVisibility::Visible
		: EVisibility::Collapsed;
}
// 2026.12.10 Lee end

// 2026.12.05 李奕勋 start
/** @brief アセット選択欄から装飾用のメッシュを受け取る。 */
void SLeeMapEditorPanel::HandleDecorationAssetChanged(const FAssetData& InAssetData)
{
	if (!Tool.IsValid())
	{
		return;
	}

	if (!InAssetData.IsValid())
	{
		Tool->SetDecorationMesh(nullptr);
		if (DecorationStatusText.IsValid())
		{
			DecorationStatusText->SetText(FText::GetEmpty());
		}
	}
	else if (UStaticMesh* Mesh = Cast<UStaticMesh>(InAssetData.GetAsset()))
	{
		Tool->SetDecorationMesh(Mesh);
		Tool->SetPlacementKind(LeeMapEditor::ELeePlacementKind::Decoration);
		if (DecorationStatusText.IsValid())
		{
			DecorationStatusText->SetText(FText::Format(
				NSLOCTEXT("SplitClimbMapEditor", "DecorationAssetSelected", "已选用装饰模型：{0}"),
				FText::FromName(Mesh->GetFName())));
		}
	}
	else if (DecorationStatusText.IsValid())
	{
		DecorationStatusText->SetText(NSLOCTEXT("SplitClimbMapEditor", "DecorationAssetInvalid", "无法加载该静态网格"));
	}

	UpdateDynamicText();
}

/** @brief コンテンツブラウザで選んだメッシュを装飾に使う。 */
FReply SLeeMapEditorPanel::HandlePickDecorationFromContentBrowser()
{
	if (!Tool.IsValid())
	{
		return FReply::Handled();
	}

	// 2026.12.10 Lee start
	// 岩壁素材ウィンドウと共通の FLeeMapEditorTool::TryGetSelectedContentBrowserStaticMesh を使用する。元のコードは消さない
	//TArray<FAssetData> Assets;
	//FModuleManager::LoadModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser"))
	//	.Get().GetSelectedAssets(Assets);
	//if (Assets.Num() == 1 && Assets[0].AssetClassPath == UStaticMesh::StaticClass()->GetClassPathName())
	//{
	//	if (UStaticMesh* Mesh = Cast<UStaticMesh>(Assets[0].GetAsset()))
	FAssetData SelectedAsset;
	if (FLeeMapEditorTool::TryGetSelectedContentBrowserStaticMesh(SelectedAsset))
	{
		if (UStaticMesh* Mesh = Cast<UStaticMesh>(SelectedAsset.GetAsset()))
	// 2026.12.10 Lee end
		{
			Tool->SetDecorationMesh(Mesh);
			Tool->SetPlacementKind(LeeMapEditor::ELeePlacementKind::Decoration);
			if (DecorationStatusText.IsValid())
			{
				DecorationStatusText->SetText(FText::Format(
					NSLOCTEXT("SplitClimbMapEditor", "DecorationPicked", "已选用装饰模型：{0}"),
					FText::FromName(Mesh->GetFName())));
			}
		}
		else if (DecorationStatusText.IsValid())
		{
			DecorationStatusText->SetText(NSLOCTEXT("SplitClimbMapEditor", "DecorationLoadFailed", "无法加载该静态网格"));
		}
	}
	else if (DecorationStatusText.IsValid())
	{
		DecorationStatusText->SetText(NSLOCTEXT("SplitClimbMapEditor", "DecorationBrowserSelectionRequired", "请在内容浏览器中选中一个静态网格"));
	}

	UpdateDynamicText();
	return FReply::Handled();
}
// 2026.12.05 李奕勋 end

// 2026.12.11 Lee start
/** @brief 選択中のアクタへ分類と必要に応じて既定の衝突設定を適用する。 */
FReply SLeeMapEditorPanel::HandleSetSelectedMeshKind(const LeeMeshKind::EKind InKind)
{
	const FString Result = LeeMeshKind::SetKindOnSelection(InKind, bApplyDefaultCollisionOnSetKind);
	if (MeshKindFeedbackText.IsValid())
	{
		MeshKindFeedbackText->SetText(FText::FromString(Result));
	}
	UpdateDynamicText();
	return FReply::Handled();
}

/** @brief 分類変更と同時に衝突設定を更新するか記録する。 */
void SLeeMapEditorPanel::HandleApplyDefaultCollisionOnKindToggled(const ECheckBoxState NewState)
{
	bApplyDefaultCollisionOnSetKind = (NewState == ECheckBoxState::Checked);
	UpdateDynamicText();
}

/** @brief 選択したメッシュのプレイヤーに対する衝突応答を変更する。 */
FReply SLeeMapEditorPanel::HandleApplySelectedPawnCollision(const LeeMeshKind::EPawnCollision InMode)
{
	const FString Result = LeeMeshKind::ApplyPawnCollisionOnSelection(InMode);
	if (MeshKindFeedbackText.IsValid())
	{
		MeshKindFeedbackText->SetText(FText::FromString(Result));
	}
	UpdateDynamicText();
	return FReply::Handled();
}

/** @brief 各アクタの分類に対応する標準の衝突設定を復元する。 */
FReply SLeeMapEditorPanel::HandleRestoreSelectedDefaultCollision()
{
	const FString Result = LeeMeshKind::RestoreDefaultCollisionOnSelection();
	if (MeshKindFeedbackText.IsValid())
	{
		MeshKindFeedbackText->SetText(FText::FromString(Result));
	}
	UpdateDynamicText();
	return FReply::Handled();
}

/** @brief 指定した分類のメッシュをレベル内から選択する。 */
FReply SLeeMapEditorPanel::HandleSelectAllMeshKind(const LeeMeshKind::EKind InKind)
{
	FString Result;
	LeeMeshKind::SelectAllOfKind(GetPanelEditorWorldSafe(), InKind, &Result);
	if (MeshKindFeedbackText.IsValid())
	{
		MeshKindFeedbackText->SetText(FText::FromString(Result));
	}
	UpdateDynamicText();
	return FReply::Handled();
}

/** @brief 既存の衝突を維持したまま未分類メッシュにタグを補う。 */
FReply SLeeMapEditorPanel::HandleTagUnclassifiedMeshes()
{
	FString Result;
	LeeMeshKind::TagUnclassifiedInLevel(GetPanelEditorWorldSafe(), &Result);
	if (MeshKindFeedbackText.IsValid())
	{
		MeshKindFeedbackText->SetText(FText::FromString(Result));
	}
	UpdateDynamicText();
	return FReply::Handled();
}

/** @brief エディタの選択に合わせて分類と衝突の集計を更新する。 */
void SLeeMapEditorPanel::HandleEditorSelectionChanged(UObject* /*InSelectionObject*/)
{
	UpdateDynamicText();
}
// 2026.12.11 Lee end

#undef LOCTEXT_NAMESPACE
// 2026.12.18 李奕勋 end
