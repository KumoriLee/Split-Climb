#include "Lee/SLeeMapEditorPanel.h"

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
	/** @brief 抓握区块の寸法入力と編集中の値を管理する。 */
	class SLeeGripBlockSizeControls : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SLeeGripBlockSizeControls) {}
			SLATE_ARGUMENT(TSharedPtr<FLeeMapEditorTool>, Tool)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Tool = InArgs._Tool;
			ChildSlot
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f)
				[
					SNew(SHorizontalBox)
					.IsEnabled_Lambda([this] { return Tool->GetActiveGripBlockId().IsValid(); })
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 6.0f, 0.0f)
					[
						SNew(STextBlock).Text(LOCTEXT("GripBlockWidth", "宽 Y（cm）"))
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SBox).WidthOverride(76.0f)
						[
							SAssignNew(WidthInput, SEditableTextBox)
							.HintText(LOCTEXT("GripBlockAutoWidth", "自动"))
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12.0f, 0.0f, 6.0f, 0.0f)
					[
						SNew(STextBlock).Text(LOCTEXT("GripBlockHeight", "高 Z（cm）"))
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SBox).WidthOverride(76.0f)
						[
							SAssignNew(HeightInput, SEditableTextBox)
							.HintText(LOCTEXT("GripBlockAutoHeight", "自动"))
						]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f)
				[
					SNew(SHorizontalBox)
					.IsEnabled_Lambda([this] { return Tool->GetActiveGripBlockId().IsValid(); })
					+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
					[
						SNew(SButton)
						.Text(LOCTEXT("ApplyGripBlockSize", "应用宽高"))
						.ToolTipText(LOCTEXT("ApplyGripBlockSizeTip", "按宽高裁切当前区块的抓握碰撞"))
						.OnClicked(this, &SLeeGripBlockSizeControls::ApplySize, false)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SButton)
						.Text(LOCTEXT("ResetGripBlockSize", "恢复自动范围"))
						.IsEnabled_Lambda([this] { return Tool->GetActiveGripBlockSize().IsSet(); })
						.OnClicked(this, &SLeeGripBlockSizeControls::ApplySize, true)
					]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SAssignNew(FeedbackText, STextBlock).AutoWrapText(true)
				]
			];
			RefreshInputs();
			RegisterActiveTimer(0.25f, FWidgetActiveTimerDelegate::CreateSP(this, &SLeeGripBlockSizeControls::PollSize));
		}

	private:
		/** @brief 選択や Undo/Redo 後の値を反映し、未適用の入力は保持する。 */
		EActiveTimerReturnType PollSize(double, float)
		{
			RefreshInputs();
			return EActiveTimerReturnType::Continue;
		}

		void RefreshInputs()
		{
			const FGuid BlockId = Tool->GetActiveGripBlockId();
			const TOptional<FVector2D> Size = Tool->GetActiveGripBlockSize();
			if (BlockId == DisplayedBlockId && Size == DisplayedBlockSize)
			{
				return;
			}

			DisplayedBlockId = BlockId;
			DisplayedBlockSize = Size;
			WidthInput->SetText(Size.IsSet() ? FText::FromString(FString::Printf(TEXT("%.17g"), Size->X)) : FText::GetEmpty());
			HeightInput->SetText(Size.IsSet() ? FText::FromString(FString::Printf(TEXT("%.17g"), Size->Y)) : FText::GetEmpty());
		}

		FReply ApplySize(bool bUseAutomatic)
		{
			if (Tool->GetActiveGripBlockId() != DisplayedBlockId)
			{
				RefreshInputs();
				return FReply::Handled();
			}

			TOptional<FVector2D> Size;
			if (!bUseAutomatic)
			{
				double Width = 0.0;
				double Height = 0.0;
				if (!FDefaultValueHelper::ParseDouble(WidthInput->GetText().ToString(), Width)
					|| !FDefaultValueHelper::ParseDouble(HeightInput->GetText().ToString(), Height))
				{
					FeedbackText->SetText(LOCTEXT("InvalidGripBlockSize", "请输入宽和高，单位为厘米"));
					return FReply::Handled();
				}
				Size.Emplace(Width, Height);
			}

			FeedbackText->SetText(FText::FromString(Tool->SetActiveGripBlockSize(Size)));
			RefreshInputs();
			return FReply::Handled();
		}

		TSharedPtr<FLeeMapEditorTool> Tool;
		TSharedPtr<SEditableTextBox> WidthInput;
		TSharedPtr<SEditableTextBox> HeightInput;
		TSharedPtr<STextBlock> FeedbackText;
		FGuid DisplayedBlockId;
		TOptional<FVector2D> DisplayedBlockSize;
	};
	// 2026.12.09 李奕勋 end

	/** @brief 区切り見出しテキストを生成する。 */
	TSharedRef<SWidget> MakeSectionHeader(const FText& InText)
	{
		return SNew(STextBlock)
			.Text(InText)
			.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 10));
	}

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

	/** @brief チェックボックス（テキストラベル付き）を生成する。 */
	TSharedRef<SCheckBox> MakeLabelCheckBox(const TSharedRef<STextBlock>& LabelWidget)
	{
		return SNew(SCheckBox)
			[
				LabelWidget
			];
	}

	/** @brief 汎用ボタンを生成する。 */
	TSharedRef<SButton> MakePanelButton(const FText& InText, const FOnClicked& InOnClicked)
	{
		return SNew(SButton)
			.Text(InText)
			.OnClicked(InOnClicked);
	}
}

void SLeeMapEditorPanel::Construct(const FArguments& InArgs, TSharedRef<FLeeMapEditorTool> InTool)
{
	Tool = InTool;

	// 2026.12.05 李奕勋 start
	// パネルを開いた時点で、レベルの抓点がみんな抓握平面（固定 X）を持つようにする（済みなら何もしない・自動保存なし）。
	// まだ状態通知を購読していないため、ここからの通知はパネルに届かない（Construct の末尾で初回更新する）
	Tool->EnsureLevelGripPlane();
	// 2026.12.05 李奕勋 end

	// コンボボックス用のオプションを作成する
	for (const FLeeRockAssetEntry& Entry : FLeeMapEditorTool::GetRockEntries())
	{
		RockOptions.Add(MakeShared<FLeeRockAssetEntry>(Entry));
	}
	RefModeOptions.Add(MakeShared<LeeMapEditor::ELeeRefMode>(LeeMapEditor::ELeeRefMode::Nearest3));
	RefModeOptions.Add(MakeShared<LeeMapEditor::ELeeRefMode>(LeeMapEditor::ELeeRefMode::Specified));
	CheckModeOptions.Add(MakeShared<LeeMapEditor::ELeeCheckMode>(LeeMapEditor::ELeeCheckMode::Climbable));
	CheckModeOptions.Add(MakeShared<LeeMapEditor::ELeeCheckMode>(LeeMapEditor::ELeeCheckMode::BlockPawn));
	CheckModeOptions.Add(MakeShared<LeeMapEditor::ELeeCheckMode>(LeeMapEditor::ELeeCheckMode::IgnoreCollision));

	// スピンボックス（ステップはツールの現在値に連動）
	SAssignNew(OffsetUSpin, SSpinBox<double>)
		.MinValue(-100000.0)
		.MaxValue(100000.0)
		.Delta_Lambda([this]() { return Tool->GetStepCm(); })
		// 2026.11.19 Lee start
		// .Value(Tool->GetOffsetU())
		.Value_Lambda([this]() { return Tool->GetOffsetU(); })
		// 2026.11.19 Lee end
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleOffsetUChanged);
	SAssignNew(OffsetVSpin, SSpinBox<double>)
		.MinValue(-100000.0)
		.MaxValue(100000.0)
		.Delta_Lambda([this]() { return Tool->GetStepCm(); })
		// 2026.11.19 Lee start
		// .Value(Tool->GetOffsetV())
		.Value_Lambda([this]() { return Tool->GetOffsetV(); })
		// 2026.11.19 Lee end
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleOffsetVChanged);
	SAssignNew(AngleSpin, SSpinBox<double>)
		.MinValue(-360.0)
		.MaxValue(360.0)
		.Delta_Lambda([]() { return LeeMapEditor::DefaultAngleStepDeg; })
		// 2026.11.19 Lee start
		// .Value(Tool->GetAngleDeg())
		.Value_Lambda([this]() { return Tool->GetAngleDeg(); })
		// 2026.11.19 Lee end
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleAngleChanged);
	SAssignNew(OffsetNSpin, SSpinBox<double>)
		.MinValue(-10000.0)
		.MaxValue(10000.0)
		.Delta_Lambda([this]() { return Tool->GetStepCm(); })
		// 2026.11.19 Lee start
		// .Value(Tool->GetOffsetN())
		.Value_Lambda([this]() { return Tool->GetOffsetN(); })
		// 2026.11.19 Lee end
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleOffsetNChanged);
	SAssignNew(SizeXSpin, SSpinBox<double>)
		.MinValue(1.0)
		.MaxValue(100000.0)
		.Delta_Lambda([this]() { return Tool->GetStepCm(); })
		// 2026.11.19 Lee start
		// .Value(Tool->GetSize().X)
		.Value_Lambda([this]() { return Tool->GetSize().X; })
		// 2026.11.19 Lee end
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleSizeXChanged);
	SAssignNew(SizeYSpin, SSpinBox<double>)
		.MinValue(1.0)
		.MaxValue(100000.0)
		.Delta_Lambda([this]() { return Tool->GetStepCm(); })
		// 2026.11.19 Lee start
		// .Value(Tool->GetSize().Y)
		.Value_Lambda([this]() { return Tool->GetSize().Y; })
		// 2026.11.19 Lee end
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleSizeYChanged);
	SAssignNew(SizeZSpin, SSpinBox<double>)
		.MinValue(1.0)
		.MaxValue(100000.0)
		.Delta_Lambda([this]() { return Tool->GetStepCm(); })
		// 2026.11.19 Lee start
		// .Value(Tool->GetSize().Z)
		.Value_Lambda([this]() { return Tool->GetSize().Z; })
		// 2026.11.19 Lee end
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleSizeZChanged);
	SAssignNew(StepSpin, SSpinBox<double>)
		.MinValue(0.1)
		.MaxValue(100.0)
		.Delta(1.0)
		// 2026.11.19 Lee start
		// .Value(Tool->GetStepCm())
		.Value_Lambda([this]() { return Tool->GetStepCm(); })
		// 2026.11.19 Lee end
		.OnValueChanged(this, &SLeeMapEditorPanel::HandleStepChanged);

	ChildSlot
	[
		SNew(SScrollBox)
		// 工具有効化
		+ SScrollBox::Slot().Padding(6.0f)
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
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SNew(STextBlock)
			.ColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.6f, 0.6f)))
			// 2026.12.01 李奕勋 start
			// 新抓点は既定で盒体中心が岩面に乗る。元のコードは消さない
			//.Text(NSLOCTEXT("SplitClimbMapEditor", "ArmHint", "启用后：左键点击岩面建立盒预览，按住左键贴面滑动，点击其他表面重新选面，Esc 取消预览"))
			.Text(NSLOCTEXT("SplitClimbMapEditor", "ArmHintNew", "启用后：左键点击岩面建立盒预览（盒中心默认落在所选岩面，圈选覆盖岩面），按住左键贴面滑动，点击其他表面重新选面，Esc 取消预览"))
			// 2026.12.01 李奕勋 end
			.AutoWrapText(true)
		]

		// 配置対象
		+ SScrollBox::Slot().Padding(6.0f, 8.0f, 6.0f, 2.0f)
		[
			MakeSectionHeader(NSLOCTEXT("SplitClimbMapEditor", "SectionPlacement", "放置对象"))
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			// 2026.12.05 李奕勋 start
			// 狭いパネルでも折り返せるよう SWrapBox 化し、装飾模型（無衝突）を追加する。元のコードは消さない
			//SNew(SHorizontalBox)
			//+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 2.0f, 12.0f, 2.0f)
			//[
			//	SAssignNew(HoldKindCheckBox, SCheckBox)
			//	.OnCheckStateChanged(this, &SLeeMapEditorPanel::HandlePlacementKindToggled, LeeMapEditor::ELeePlacementKind::Hold)
			//	[
			//		SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "KindHold", "抓点"))
			//	]
			//]
			//+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 2.0f)
			//[
			//	SAssignNew(RockKindCheckBox, SCheckBox)
			//	.OnCheckStateChanged(this, &SLeeMapEditorPanel::HandlePlacementKindToggled, LeeMapEditor::ELeePlacementKind::Rock)
			//	[
			//		SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "KindRock", "岩体（原生放置）"))
			//	]
			//]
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
			+ SWrapBox::Slot().Padding(0.0f, 2.0f, 12.0f, 2.0f)
			[
				SAssignNew(RockKindCheckBox, SCheckBox)
				.OnCheckStateChanged(this, &SLeeMapEditorPanel::HandlePlacementKindToggled, LeeMapEditor::ELeePlacementKind::Rock)
				[
					SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "KindRock", "岩体（原生放置）"))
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
			// 2026.12.05 李奕勋 end
		]

		// 抓点強弱
		+ SScrollBox::Slot().Padding(6.0f, 4.0f, 6.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 2.0f, 12.0f, 2.0f)
			[
				SAssignNew(StrongTypeCheckBox, SCheckBox)
				.OnCheckStateChanged(this, &SLeeMapEditorPanel::HandleHoldTypeToggled, LeeMapEditor::ELeeHoldType::Strong)
				[
					SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "HoldStrong", "强（44×26×56）"))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 2.0f, 12.0f, 2.0f)
			[
				SAssignNew(WeakTypeCheckBox, SCheckBox)
				.OnCheckStateChanged(this, &SLeeMapEditorPanel::HandleHoldTypeToggled, LeeMapEditor::ELeeHoldType::Weak)
				[
					SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "HoldWeak", "弱（300×40×36）"))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 2.0f)
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "RestorePreset", "恢复预设尺寸"))
				.OnClicked(this, &SLeeMapEditorPanel::HandleRestorePreset)
			]
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SAssignNew(SizeText, STextBlock)
			.Text(NSLOCTEXT("SplitClimbMapEditor", "SizePlaceholder", "当前尺寸：-"))
		]

		// 数値パラメータ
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
			+ SVerticalBox::Slot().AutoHeight()
			[
				MakeSpinBoxRow(NSLOCTEXT("SplitClimbMapEditor", "StepLabel", "步进"), StepSpin.ToSharedRef(), NSLOCTEXT("SplitClimbMapEditor", "UnitCm7", "cm"))
			]
		]

		// 適用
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
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SAssignNew(ResultText, STextBlock)
			.AutoWrapText(true)
			.Text(NSLOCTEXT("SplitClimbMapEditor", "ResultPlaceholder", " "))
		]

		// 拾取
		+ SScrollBox::Slot().Padding(6.0f, 8.0f, 6.0f, 2.0f)
		[
			MakeSectionHeader(NSLOCTEXT("SplitClimbMapEditor", "SectionPick", "拾取"))
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SNew(SWrapBox)
			.UseAllottedSize(true)
			+ SWrapBox::Slot().Padding(0.0f, 2.0f, 8.0f, 2.0f)
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "PickRock", "拾取贴附岩体"))
				.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "PickRockTip", "点击后在视口中点击岩体表面，作为独立抓点的显式贴附目标"))
				.OnClicked(this, &SLeeMapEditorPanel::HandlePickRock)
			]
			+ SWrapBox::Slot().Padding(0.0f, 2.0f, 8.0f, 2.0f)
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "PickHold", "拾取已有抓点编辑"))
				.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "PickHoldTip", "点击后在视口中点击已有抓点载入编辑"))
				.OnClicked(this, &SLeeMapEditorPanel::HandlePickHold)
			]
			+ SWrapBox::Slot().Padding(0.0f, 2.0f, 8.0f, 2.0f)
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "PickRef", "拾取参照抓点"))
				.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "PickRefTip", "点击后在视口中点击抓点作为测量参照"))
				.OnClicked(this, &SLeeMapEditorPanel::HandlePickReference)
			]
			+ SWrapBox::Slot().Padding(0.0f, 2.0f, 8.0f, 2.0f)
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "ClearAttach", "清除贴附指定"))
				.OnClicked(this, &SLeeMapEditorPanel::HandleClearAttach)
			]
			+ SWrapBox::Slot().Padding(0.0f, 2.0f)
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "ClearRefs", "清除参照"))
				.OnClicked(this, &SLeeMapEditorPanel::HandleClearRefs)
			]
		]

		// 測量
		+ SScrollBox::Slot().Padding(6.0f, 8.0f, 6.0f, 2.0f)
		[
			MakeSectionHeader(NSLOCTEXT("SplitClimbMapEditor", "SectionMeasure", "测量"))
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f, 6.0f, 4.0f)
		[
			SNew(SComboBox<FLeeRefModePtr>)
			.OptionsSource(&RefModeOptions)
			.OnSelectionChanged(this, &SLeeMapEditorPanel::HandleRefModeSelected)
			.OnGenerateWidget(this, &SLeeMapEditorPanel::MakeRefModeOptionWidget)
			[
				SAssignNew(RefModeComboText, STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "RefModeCurrent", "最近三个抓点（忽略自身）"))
			]
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SAssignNew(MeasureText, STextBlock)
			.AutoWrapText(true)
			.Text(NSLOCTEXT("SplitClimbMapEditor", "MeasurePlaceholder", "建立预览后显示到最近抓点的距离与高差"))
		]

		// 検査
		+ SScrollBox::Slot().Padding(6.0f, 8.0f, 6.0f, 2.0f)
		[
			MakeSectionHeader(NSLOCTEXT("SplitClimbMapEditor", "SectionCheck", "检查盒"))
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f, 6.0f, 4.0f)
		[
			SNew(SComboBox<FLeeCheckModePtr>)
			.OptionsSource(&CheckModeOptions)
			.OnSelectionChanged(this, &SLeeMapEditorPanel::HandleCheckModeSelected)
			.OnGenerateWidget(this, &SLeeMapEditorPanel::MakeCheckModeOptionWidget)
			[
				SAssignNew(CheckModeComboText, STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "CheckModeCurrent", "Climbable 通道查询"))
			]
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 2.0f, 8.0f, 2.0f)
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "RunCheck", "运行检查"))
				.OnClicked(this, &SLeeMapEditorPanel::HandleRunCheck)
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 2.0f)
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "ReverseProbe", "外侧反查命中"))
				.OnClicked(this, &SLeeMapEditorPanel::HandleRunReverseProbe)
			]
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SAssignNew(CheckText, STextBlock)
			.AutoWrapText(true)
			.Text(NSLOCTEXT("SplitClimbMapEditor", "CheckPlaceholder", "尚未运行检查"))
		]
		// 2026.12.01 李奕勋 start
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SNew(STextBlock)
			.ColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.6f, 0.6f)))
			.AutoWrapText(true)
			// 2026.12.01 李奕勋 start
			// 2026.12.05 李奕勋 start
			// 抓握平面（固定 X 平面）の約定へ説明を更新。元のコードは消さない
			//.Text(NSLOCTEXT("SplitClimbMapEditor", "CheckHintNewConvention", "新约定：抓点盒对 Climbable 为 Ignore（只做圈选与标记），攀爬查询由应用时烘焙的真实岩面负责。已有旧关卡请在编辑器控制台运行 splitclimb.BakeClimbSurfaces 迁移（不自动保存）"))
			.Text(NSLOCTEXT("SplitClimbMapEditor", "CheckHintGripPlane", "约定：同一关卡的全部抓点共用一个世界 X 固定的抓握平面（外法线朝 -X）。抓点盒只做圈选（对 Climbable 为 Ignore）并跟随岩面选区，可抓区域是选区内岩面在该平面上的投影。打开关卡、进入 PIE 前和编辑应用时会自动迁移（不自动保存）；splitclimb.BakeClimbSurfaces 按贴附岩体重烘焙全部抓点"))
			// 2026.12.05 李奕勋 end
			// 2026.12.01 李奕勋 end
		]

		// 2026.12.01 李奕勋 start
		// 2026.12.05 李奕勋 start
		// 抓握平面（レベル共通の固定 X 平面）。「设基准」「清除基准」は廃止し、表示スイッチ（既定 ON）だけにした。
		// スイッチはビューポートのグリッドとラインの表示にのみ使う（適用・烘焙・衝突には使わない）。
		// 元のコードは消さない（旧：路線抓握平面：基準面への外正面スナップ（第一版・既定 OFF／基準未設定時は従来フロー））
		+ SScrollBox::Slot().Padding(6.0f, 8.0f, 6.0f, 2.0f)
		[
			MakeSectionHeader(NSLOCTEXT("SplitClimbMapEditor", "SectionRoutePlane", "抓握平面"))
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 2.0f, 12.0f, 2.0f)
			[
				SAssignNew(RoutePlaneCheckBox, SCheckBox)
				.OnCheckStateChanged(this, &SLeeMapEditorPanel::HandleGripPlaneVisibleToggled)
				[
					SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "RoutePlaneEnable", "显示抓握平面"))
				]
			]
			// 「清除基准」ボタンは廃止。元のコードは消さない
			//+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 2.0f)
			//[
			//	SNew(SButton)
			//	.Text(NSLOCTEXT("SplitClimbMapEditor", "RoutePlaneClearBase", "清除基准"))
			//	.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "RoutePlaneClearBaseTip", "解除基准面。功能的启用状态保留"))
			//	.OnClicked(this, &SLeeMapEditorPanel::HandleClearRoutePlaneBase)
			//]
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SAssignNew(RoutePlaneText, STextBlock)
			.AutoWrapText(true)
			.Text(NSLOCTEXT("SplitClimbMapEditor", "RoutePlaneNoBase", "抓握平面：尚未确定"))
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SNew(STextBlock)
			.ColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.6f, 0.6f)))
			.AutoWrapText(true)
			// 2026.12.01 李奕勋 start
			// 2026.12.04 李奕勋 start
			// 2026.12.05 李奕勋 start
			// 基準設定は廃止したので、固定 X 平面の説明へ更新。元のコードは消さない
			//.Text(NSLOCTEXT("SplitClimbMapEditor", "RoutePlaneHint", "在下方抓点列表点「设基准」，以该抓点外正面的世界 X 为基准面。启用且设基准后，抓点预览的外正面朝世界 -X 并贴齐基准面（保持岩面选点的横向与高度），视口显示 ΔX 偏差；基准面 X 处同时显示青色参考网格（范围随当前关卡抓点自适应）和已烘焙抓点面的投影亮线，两者仅为编辑参考，不影响选点与放置结果；关闭或未设基准时网格与投影线一并隐藏，沿用原贴面流程"))
			//.Text(NSLOCTEXT("SplitClimbMapEditor", "RoutePlaneHint", "同一关卡的全部抓点共用一个世界 X 固定的抓握平面（外法线朝 -X）。平面 X 由关卡自动确定并随抓点保存，新增或编辑抓点时自动投影到同一平面。抓点盒只做圈选并跟随岩面选区。勾选「启用视口放置工具」后，视口在该 X 处显示青色网格，亮线描出已烘焙抓握平面的真实范围；两者仅供编辑参考。此开关只控制显示，不影响应用、烘焙或碰撞"))
			// 抓握区块の導入に伴い、単一平面の説明を 1 文へ短縮。元のコードは消さない
			//.Text(NSLOCTEXT("SplitClimbMapEditor", "RoutePlaneHint", "青色网格标出关卡自动确定的抓握深度，亮线标出实际可抓区域。打开或关闭显示即可查看，放置和碰撞会独立更新。"))
			.Text(NSLOCTEXT("SplitClimbMapEditor", "RoutePlaneHintBlocks", "抓握平面按区块管理：下拉菜单切换当前区块，「世界 X」设定该区块的平面深度，按钮把选中的抓点创建为新区块或转入当前区块。"))
			// 2026.12.05 李奕勋 end
			// 2026.12.04 李奕勋 end
			// 2026.12.01 李奕勋 end
		]

		// 2026.12.05 李奕勋 start
		// 抓握区块 UI：選択コンボ（展開のたびに GetGripBlocks で再構築）・作成／移動ボタン・世界 X（cm）入力・結果表示。
		// 世界 X 入力はスライダーを付けず、コミット時のみツールへ渡す（スライダーの連続トランザクションと浮動小数の丸めを避ける）。
		+ SScrollBox::Slot().Padding(6.0f, 4.0f, 6.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 2.0f, 12.0f, 2.0f)
			[
				SNew(STextBlock)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "GripBlockLabel", "抓握区块"))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SAssignNew(GripBlockCombo, SComboButton)
				.ContentPadding(FMargin(4.0f, 2.0f))
				.ButtonContent()
				[
					SAssignNew(GripBlockComboText, STextBlock)
					.Text(NSLOCTEXT("SplitClimbMapEditor", "GripBlockComboNone", "抓握区块：未选择"))
				]
				.OnGetMenuContent(this, &SLeeMapEditorPanel::MakeGripBlockMenu)
			]
		]
		+ SScrollBox::Slot().Padding(6.0f, 2.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 2.0f, 12.0f, 2.0f)
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "GripBlockCreateFromSelection", "从选中抓点创建区块"))
				.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "GripBlockCreateFromSelectionTip", "把当前选中的抓点创建为一个新的抓握区块"))
				.OnClicked(this, &SLeeMapEditorPanel::HandleCreateGripBlockClicked)
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 2.0f)
			[
				SNew(SButton)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "GripBlockMoveToActive", "将选中抓点转入当前区块"))
				.ToolTipText(NSLOCTEXT("SplitClimbMapEditor", "GripBlockMoveToActiveTip", "把当前选中的抓点移动到正在使用的抓握区块"))
				.OnClicked(this, &SLeeMapEditorPanel::HandleMoveHoldsToBlockClicked)
			]
		]
		+ SScrollBox::Slot().Padding(6.0f, 2.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 2.0f, 12.0f, 2.0f)
			[
				SNew(STextBlock)
				.Text(NSLOCTEXT("SplitClimbMapEditor", "GripPlaneDepthLabel", "世界 X（cm）"))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SAssignNew(GripPlaneDepthEntry, SNumericEntryBox<double>)
				.IsEnabled(this, &SLeeMapEditorPanel::IsGripPlaneDepthEnabled)
				.Value(this, &SLeeMapEditorPanel::GetGripPlaneDepthValue)
				.OnValueCommitted(this, &SLeeMapEditorPanel::HandleGripPlaneDepthCommitted)
			]
		]
		// 2026.12.09 李奕勋 start
		+ SScrollBox::Slot().Padding(6.0f, 2.0f)
		[
			SNew(SLeeGripBlockSizeControls).Tool(Tool)
		]
		// 2026.12.09 李奕勋 end
		+ SScrollBox::Slot().Padding(6.0f, 2.0f)
		[
			SAssignNew(GripBlockFeedbackText, STextBlock)
			.ColorAndOpacity(FSlateColor(FLinearColor(0.7f, 0.7f, 0.7f)))
			.AutoWrapText(true)
		]
		// 2026.12.05 李奕勋 end

		// 抓点リスト
		+ SScrollBox::Slot().Padding(6.0f, 8.0f, 6.0f, 2.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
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
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SAssignNew(HoldListView, SListView<FLeeHoldListRowPtr>)
			.ListItemsSource(&HoldRows)
			.OnGenerateRow(this, &SLeeMapEditorPanel::OnGenerateHoldRow)
			.SelectionMode(ESelectionMode::None)
		]

		// 原生配置
		+ SScrollBox::Slot().Padding(6.0f, 8.0f, 6.0f, 2.0f)
		[
			MakeSectionHeader(NSLOCTEXT("SplitClimbMapEditor", "SectionRock", "原生放置（LP_RocksandCliffs）"))
		]
		// 2026.11.25 Lee start
		+ SScrollBox::Slot().Padding(6.0f, 0.0f, 6.0f, 4.0f)
		[
			SNew(SButton)
			.Text(NSLOCTEXT("SplitClimbMapEditor", "OpenRockLibrary", "打开岩壁素材窗口"))
			.OnClicked_Lambda([]
			{
				FGlobalTabmanager::Get()->TryInvokeTab(LeeMapEditor::RockLibraryTabID);
				return FReply::Handled();
			})
		]
		// 2026.11.25 Lee end
		+ SScrollBox::Slot().Padding(6.0f, 0.0f, 6.0f, 4.0f)
		[
			SNew(SComboBox<FLeeRockEntryPtr>)
			.OptionsSource(&RockOptions)
			.OnSelectionChanged(this, &SLeeMapEditorPanel::HandleRockSelected)
			.OnGenerateWidget(this, &SLeeMapEditorPanel::MakeRockOptionWidget)
			[
				SAssignNew(RockComboText, STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "RockCurrent", "选择岩体资产"))
			]
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SNew(STextBlock)
			.ColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.6f, 0.6f)))
			.AutoWrapText(true)
			.Text(NSLOCTEXT("SplitClimbMapEditor", "RockHint", "选择后切换到岩体模式，点击岩面生成网格包围盒预览，应用后挂到命中组件；资产缺失时类别仍会显示"))
		]

		// 2026.12.05 李奕勋 start
		// 装飾モデル配置（無衝突・抓点配置不可）
		+ SScrollBox::Slot().Padding(6.0f, 8.0f, 6.0f, 2.0f)
		[
			MakeSectionHeader(NSLOCTEXT("SplitClimbMapEditor", "SectionDecoration", "装饰模型（无碰撞 / 不可布置抓点）"))
		]
		+ SScrollBox::Slot().Padding(6.0f, 0.0f, 6.0f, 4.0f)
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
		+ SScrollBox::Slot().Padding(6.0f, 0.0f, 6.0f, 2.0f)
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
		+ SScrollBox::Slot().Padding(6.0f, 0.0f)
		[
			SNew(STextBlock)
			.ColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.6f, 0.6f)))
			.AutoWrapText(true)
			.Text(NSLOCTEXT("SplitClimbMapEditor", "DecorationHint", "装饰模型无碰撞且不可布置抓点；可在此处选择静态网格或在「岩壁素材」窗口点击「用于装饰摆放」。点击岩面预览并应用后会自动关闭碰撞并附着到父岩体，之后可用 UE 原生工具调整位置、旋转和缩放。"))
		]
		// 2026.12.05 李奕勋 end
	];

	// 状態変化を購読して UI を同期する
	StateChangedHandle = Tool->OnStateChanged.Add(
		FLeeToolStateChanged::FDelegate::CreateSP(this, &SLeeMapEditorPanel::UpdateDynamicText));

	// 状態表示は 0.25 秒間隔で更新する
	RegisterActiveTimer(0.25f, FWidgetActiveTimerDelegate::CreateSP(this, &SLeeMapEditorPanel::HandlePanelTick));

	UpdateDynamicText();
	RefreshHoldList();
}

SLeeMapEditorPanel::~SLeeMapEditorPanel()
{
	if (Tool.IsValid())
	{
		Tool->OnStateChanged.Remove(StateChangedHandle);
	}
}

EActiveTimerReturnType SLeeMapEditorPanel::HandlePanelTick(double InCurrentTime, float InDeltaTime)
{
	UpdateDynamicText();
	return EActiveTimerReturnType::Continue;
}

void SLeeMapEditorPanel::UpdateDynamicText()
{
	if (!Tool.IsValid())
	{
		return;
	}

	ArmCheckBox->SetIsChecked(Tool->IsModeActive() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked);
	HoldKindCheckBox->SetIsChecked(Tool->GetPlacementKind() == LeeMapEditor::ELeePlacementKind::Hold ? ECheckBoxState::Checked : ECheckBoxState::Unchecked);
	RockKindCheckBox->SetIsChecked(Tool->GetPlacementKind() == LeeMapEditor::ELeePlacementKind::Rock ? ECheckBoxState::Checked : ECheckBoxState::Unchecked);
	// 2026.12.05 李奕勋 start
	if (DecorationKindCheckBox.IsValid())
	{
		DecorationKindCheckBox->SetIsChecked(Tool->GetPlacementKind() == LeeMapEditor::ELeePlacementKind::Decoration ? ECheckBoxState::Checked : ECheckBoxState::Unchecked);
	}
	// 2026.12.05 李奕勋 end
	StrongTypeCheckBox->SetIsChecked(Tool->GetHoldType() == LeeMapEditor::ELeeHoldType::Strong ? ECheckBoxState::Checked : ECheckBoxState::Unchecked);
	WeakTypeCheckBox->SetIsChecked(Tool->GetHoldType() == LeeMapEditor::ELeeHoldType::Weak ? ECheckBoxState::Checked : ECheckBoxState::Unchecked);

	// 2026.11.19 Lee start
	// OffsetUSpin->SetValue(Tool->GetOffsetU());
	// 2026.11.19 Lee end
	// 2026.11.19 Lee start
	// OffsetVSpin->SetValue(Tool->GetOffsetV());
	// 2026.11.19 Lee end
	// 2026.11.19 Lee start
	// AngleSpin->SetValue(Tool->GetAngleDeg());
	// 2026.11.19 Lee end
	// 2026.11.19 Lee start
	// OffsetNSpin->SetValue(Tool->GetOffsetN());
	// 2026.11.19 Lee end
	const FVector CurrentSize = Tool->GetSize();
	// 2026.11.19 Lee start
	// SizeXSpin->SetValue(CurrentSize.X);
	// 2026.11.19 Lee end
	// 2026.11.19 Lee start
	// SizeYSpin->SetValue(CurrentSize.Y);
	// 2026.11.19 Lee end
	// 2026.11.19 Lee start
	// SizeZSpin->SetValue(CurrentSize.Z);
	// 2026.11.19 Lee end
	// 2026.11.19 Lee start
	// StepSpin->SetValue(Tool->GetStepCm());
	// 2026.11.19 Lee end

	SizeText->SetText(FText::FromString(FString::Printf(TEXT("当前尺寸（宽×厚×高）：%.0f × %.0f × %.0f cm"), CurrentSize.X, CurrentSize.Y, CurrentSize.Z)));
	// 2026.11.25 Lee start
	const UStaticMesh* CurrentRockMesh = Tool->GetRockMesh();
	RockComboText->SetText(CurrentRockMesh
		? FText::FromName(CurrentRockMesh->GetFName())
		: NSLOCTEXT("SplitClimbMapEditor", "RockCurrent", "选择岩体资产"));
	// 2026.11.25 Lee end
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
	const FGuid ActiveBlockId = Tool->GetActiveGripBlockId();
	TArray<FLeeMapEditorTool::FGripBlockOption> GripBlocks;
	Tool->GetGripBlocks(GripBlocks);
	FText GripBlockLabel = NSLOCTEXT("SplitClimbMapEditor", "GripBlockComboNone", "抓握区块：未选择");
	for (const FLeeMapEditorTool::FGripBlockOption& BlockOption : GripBlocks)
	{
		if (ActiveBlockId.IsValid() && BlockOption.Id == ActiveBlockId)
		{
			GripBlockLabel = FText::FromString(BlockOption.Name);
			break;
		}
	}
	if (GripBlockComboText.IsValid())
	{
		GripBlockComboText->SetText(GripBlockLabel);
	}
	// 2026.12.05 李奕勋 end
	// 2026.12.01 李奕勋 end
}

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
		HoldRows.Add(Row);
	}
	if (HoldListView.IsValid())
	{
		HoldListView->RequestListRefresh();
	}
}

FReply SLeeMapEditorPanel::HandleRefreshList()
{
	RefreshHoldList();
	return FReply::Handled();
}

void SLeeMapEditorPanel::HandleArmToggled(ECheckBoxState NewState)
{
	Tool->SetArmed(NewState == ECheckBoxState::Checked);
}

void SLeeMapEditorPanel::HandlePlacementKindToggled(ECheckBoxState NewState, LeeMapEditor::ELeePlacementKind InKind)
{
	if (NewState == ECheckBoxState::Checked)
	{
		Tool->SetPlacementKind(InKind);
	}
	UpdateDynamicText();
}

void SLeeMapEditorPanel::HandleHoldTypeToggled(ECheckBoxState NewState, LeeMapEditor::ELeeHoldType InType)
{
	if (NewState == ECheckBoxState::Checked)
	{
		Tool->SetHoldType(InType);
	}
	UpdateDynamicText();
}

FReply SLeeMapEditorPanel::HandleRestorePreset()
{
	Tool->RestorePresetSize();
	return FReply::Handled();
}

void SLeeMapEditorPanel::HandleOffsetUChanged(double InValue)
{
	Tool->SetOffsetU(InValue);
}

void SLeeMapEditorPanel::HandleOffsetVChanged(double InValue)
{
	Tool->SetOffsetV(InValue);
}

void SLeeMapEditorPanel::HandleAngleChanged(double InValue)
{
	Tool->SetAngleDeg(InValue);
}

void SLeeMapEditorPanel::HandleOffsetNChanged(double InValue)
{
	Tool->SetOffsetN(InValue);
}

void SLeeMapEditorPanel::HandleSizeXChanged(double InValue)
{
	Tool->SetSizeX(InValue);
}

void SLeeMapEditorPanel::HandleSizeYChanged(double InValue)
{
	Tool->SetSizeY(InValue);
}

void SLeeMapEditorPanel::HandleSizeZChanged(double InValue)
{
	Tool->SetSizeZ(InValue);
}

void SLeeMapEditorPanel::HandleStepChanged(double InValue)
{
	Tool->SetStepCm(InValue);
}

FReply SLeeMapEditorPanel::HandleApply()
{
	// 2026.12.05 李奕勋 start
	// 装飾モデルの適用分岐を追加する。元のコードは消さない
	//const FString ResultMessage = (Tool->GetPlacementKind() == LeeMapEditor::ELeePlacementKind::Rock)
	//	? Tool->ApplyRock()
	//	: Tool->ApplyHold();
	FString ResultMessage;
	switch (Tool->GetPlacementKind())
	{
		case LeeMapEditor::ELeePlacementKind::Rock:
			ResultMessage = Tool->ApplyRock();
			break;
		case LeeMapEditor::ELeePlacementKind::Decoration:
			ResultMessage = Tool->ApplyDecoration();
			break;
		case LeeMapEditor::ELeePlacementKind::Hold:
		default:
			ResultMessage = Tool->ApplyHold();
			break;
	}
	// 2026.12.05 李奕勋 end
	UE_LOG(LogLeeSplitClimbMapEditor, Log, TEXT("%s"), *ResultMessage);
	RefreshHoldList();
	UpdateDynamicText();
	return FReply::Handled();
}

FReply SLeeMapEditorPanel::HandleCancel()
{
	Tool->CancelPreview();
	UpdateDynamicText();
	return FReply::Handled();
}

FReply SLeeMapEditorPanel::HandlePickRock()
{
	Tool->SetPickMode(LeeMapEditor::ELeePickMode::Rock);
	UpdateDynamicText();
	return FReply::Handled();
}

FReply SLeeMapEditorPanel::HandlePickHold()
{
	Tool->SetPickMode(LeeMapEditor::ELeePickMode::Hold);
	UpdateDynamicText();
	return FReply::Handled();
}

FReply SLeeMapEditorPanel::HandlePickReference()
{
	Tool->SetPickMode(LeeMapEditor::ELeePickMode::Reference);
	UpdateDynamicText();
	return FReply::Handled();
}

FReply SLeeMapEditorPanel::HandleClearAttach()
{
	Tool->ClearAttachOverride();
	UpdateDynamicText();
	return FReply::Handled();
}

FReply SLeeMapEditorPanel::HandleClearRefs()
{
	Tool->ClearSpecifiedRefs();
	UpdateDynamicText();
	return FReply::Handled();
}

FReply SLeeMapEditorPanel::HandleRunCheck()
{
	Tool->RunCheck();
	UpdateDynamicText();
	return FReply::Handled();
}

FReply SLeeMapEditorPanel::HandleRunReverseProbe()
{
	Tool->RunReverseProbe();
	UpdateDynamicText();
	return FReply::Handled();
}

void SLeeMapEditorPanel::HandleRockSelected(FLeeRockEntryPtr InEntry, ESelectInfo::Type InSelectInfo)
{
	if (InEntry.IsValid())
	{
		Tool->SetRockMesh(*InEntry);
		// 2026.11.25 Lee start
		// RockComboText->SetText(FText::FromString(FString::Printf(TEXT("%s · %s"), *InEntry->CategoryLabel.ToString(), *InEntry->MeshName)));
		// 2026.11.25 Lee end
	}
	UpdateDynamicText();
}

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

void SLeeMapEditorPanel::HandleCheckModeSelected(FLeeCheckModePtr InMode, ESelectInfo::Type InSelectInfo)
{
	if (InMode.IsValid())
	{
		Tool->SetCheckMode(*InMode);
		switch (*InMode)
		{
			case LeeMapEditor::ELeeCheckMode::Climbable:
				CheckModeComboText->SetText(NSLOCTEXT("SplitClimbMapEditor", "CheckClimbable", "Climbable 通道查询"));
				break;
			case LeeMapEditor::ELeeCheckMode::BlockPawn:
				CheckModeComboText->SetText(NSLOCTEXT("SplitClimbMapEditor", "CheckBlockPawn", "Pawn 阻挡检查"));
				break;
			case LeeMapEditor::ELeeCheckMode::IgnoreCollision:
				CheckModeComboText->SetText(NSLOCTEXT("SplitClimbMapEditor", "CheckIgnore", "忽略碰撞（几何相交）"));
				break;
		}
	}
	UpdateDynamicText();
}

TSharedRef<SWidget> SLeeMapEditorPanel::MakeRockOptionWidget(FLeeRockEntryPtr InEntry)
{
	if (!InEntry.IsValid())
	{
		return SNullWidget::NullWidget;
	}
	return SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("%s · %s"), *InEntry->CategoryLabel.ToString(), *InEntry->MeshName)));
}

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

TSharedRef<SWidget> SLeeMapEditorPanel::MakeCheckModeOptionWidget(FLeeCheckModePtr InMode)
{
	if (!InMode.IsValid())
	{
		return SNullWidget::NullWidget;
	}
	switch (*InMode)
	{
		case LeeMapEditor::ELeeCheckMode::Climbable:
			return SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "CheckClimbableOpt", "Climbable 通道查询"));
		case LeeMapEditor::ELeeCheckMode::BlockPawn:
			return SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "CheckBlockPawnOpt", "Pawn 阻挡检查"));
		case LeeMapEditor::ELeeCheckMode::IgnoreCollision:
			return SNew(STextBlock).Text(NSLOCTEXT("SplitClimbMapEditor", "CheckIgnoreOpt", "忽略碰撞（几何相交）"));
		default:
			return SNullWidget::NullWidget;
	}
}

FReply SLeeMapEditorPanel::HandleLocateHoldClicked(FLeeHoldListRowPtr InRow)
{
	if (InRow.IsValid() && InRow->Actor.IsValid())
	{
		Tool->LocateHold(InRow->Actor.Get());
	}
	return FReply::Handled();
}

FReply SLeeMapEditorPanel::HandleEditHoldClicked(FLeeHoldListRowPtr InRow)
{
	if (InRow.IsValid() && InRow->Actor.IsValid())
	{
		Tool->StartEditHold(InRow->Actor.Get());
	}
	UpdateDynamicText();
	return FReply::Handled();
}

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
				.Text(FText::FromString(InRow->Position))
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

void SLeeMapEditorPanel::HandleGripBlockSelected(FGuid InId)
{
	Tool->SetActiveGripBlockId(InId);
	UpdateDynamicText();
}

FReply SLeeMapEditorPanel::HandleCreateGripBlockClicked()
{
	if (GripBlockFeedbackText.IsValid())
	{
		GripBlockFeedbackText->SetText(FText::FromString(Tool->CreateGripBlockFromSelection()));
	}
	UpdateDynamicText();
	return FReply::Handled();
}

FReply SLeeMapEditorPanel::HandleMoveHoldsToBlockClicked()
{
	if (GripBlockFeedbackText.IsValid())
	{
		GripBlockFeedbackText->SetText(FText::FromString(Tool->MoveSelectedHoldsToActiveGripBlock()));
	}
	UpdateDynamicText();
	return FReply::Handled();
}

void SLeeMapEditorPanel::HandleGripPlaneDepthCommitted(double InValue, ETextCommit::Type InCommitType)
{
	// キャンセル（Esc）は反映しない
	// 2026.12.05 李奕勋 start
	//（UE 5.9 に ETextCommit::Cancel は存在しない。Esc によるクリアは OnCleared として届く）
	//if (InCommitType == ETextCommit::Cancel)
	if (InCommitType == ETextCommit::OnCleared)
	// 2026.12.05 李奕勋 end
	{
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
		GripBlockFeedbackText->SetText(FText::FromString(Tool->SetActiveGripBlockDepth(InValue)));
	}
	UpdateDynamicText();
}

TOptional<double> SLeeMapEditorPanel::GetGripPlaneDepthValue() const
{
	const FGuid ActiveBlockId = Tool->GetActiveGripBlockId();
	TArray<FLeeMapEditorTool::FGripBlockOption> GripBlocks;
	Tool->GetGripBlocks(GripBlocks);
	for (const FLeeMapEditorTool::FGripBlockOption& BlockOption : GripBlocks)
	{
		if (ActiveBlockId.IsValid() && BlockOption.Id == ActiveBlockId)
		{
			// 平面 X が未確定の区块はそのまま無効値を返す
			return BlockOption.PlaneX;
		}
	}
	return TOptional<double>();
}

bool SLeeMapEditorPanel::IsGripPlaneDepthEnabled() const
{
	// 有効な明示区块（平面 X が確定済み）のときだけ入力を許可する
	return GetGripPlaneDepthValue().IsSet();
}
// 2026.12.05 李奕勋 end

// 2026.12.05 李奕勋 start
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

FReply SLeeMapEditorPanel::HandlePickDecorationFromContentBrowser()
{
	if (!Tool.IsValid())
	{
		return FReply::Handled();
	}

	TArray<FAssetData> Assets;
	FModuleManager::LoadModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser"))
		.Get().GetSelectedAssets(Assets);
	if (Assets.Num() == 1 && Assets[0].AssetClassPath == UStaticMesh::StaticClass()->GetClassPathName())
	{
		if (UStaticMesh* Mesh = Cast<UStaticMesh>(Assets[0].GetAsset()))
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

#undef LOCTEXT_NAMESPACE
