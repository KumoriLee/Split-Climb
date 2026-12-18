// 2026.12.18 李奕勋 start
#include "Lee/SLeeTowerPanel.h"

#include "Lee/LeeMapEditorTool.h"
#include "Editor.h"
#include "Engine/Level.h"
#include "Engine/Selection.h"
#include "Engine/World.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

// 2026.12.17 Lee start
namespace LeeTowerHolds
{
/**
 * @brief 編集用ワールドの現在のレベルを調べる。
 * @return 操作対象のレベル。取得できなければ nullptr。
 */
static ULevel* CurrentLevel()
{
	UWorld* World = GEditor && !GEditor->PlayWorld ? GEditor->GetEditorWorldContext(false).World() : nullptr;
	return World && World->WorldType == EWorldType::Editor ? World->GetCurrentLevel() : nullptr;
}

/**
 * @brief 編集対象となる単一の選択アクタを取得する。
 * @return 一つだけ選択していればそのアクタ、それ以外は nullptr。
 */
static AActor* Selected()
{
	USelection* Selection = GEditor ? GEditor->GetSelectedActors() : nullptr;
	return Selection && Selection->Num() == 1 ? Selection->GetTop<AActor>() : nullptr;
}

/**
 * @brief 配置したアクタへエディタの選択を移す。
 * @param Actor 編集対象のアクタ。
 */
static void Select(AActor* Actor)
{
	GEditor->SelectNone(false, true, false);
	GEditor->SelectActor(Actor, true, true);
	GEditor->RedrawLevelEditingViewports();
}
}

/** @brief 貼り付け配置の画面と塔用ホールドの編集画面を切り替える枠を作る。 */
void SLeeTowerPanel::Construct(const FArguments& Args, TSharedPtr<FLeeMapEditorTool> InTool)
{
	Tool = InTool;
	Surface = Args._Content.Widget;
	ReturnToSurface = Args._OnReturnToSurface;
	TSharedRef<SWrapBox> Tabs = SNew(SWrapBox).UseAllottedSize(true);
	auto Tab = [this, Tabs](const TCHAR* Label, const FPreset* First)
	{
		Tabs->AddSlot().Padding(2)
		[
			SNew(SCheckBox)
			.Style(FAppStyle::Get(), "ToggleButtonCheckbox")
			.IsChecked_Lambda([this, First]
			{
				return (First ? Active && Active->Settings.Kind == First->Settings.Kind : !Active)
					? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
			})
			.OnCheckStateChanged_Lambda([this, First](ECheckBoxState State)
			{
				if (State != ECheckBoxState::Checked) return;
				Show(First);
				if (First && First->Settings.Kind != EKind::Fixed &&
					LeeTowerHolds::Matches(LeeTowerHolds::Selected(), First->Settings.Kind))
				{
					Load(LeeTowerHolds::Selected());
				}
			})
			[SNew(STextBlock).Text(FText::FromString(Label))]
		];
	};
	Tab(TEXT("贴面与装饰"), nullptr);
	Tab(TEXT("固定岩点"), &LeeTowerHolds::Presets(EKind::Fixed)[0]);
	Tab(TEXT("定时抓点"), &LeeTowerHolds::Presets(EKind::Timed)[0]);
	Tab(TEXT("摩天轮"), &LeeTowerHolds::Presets(EKind::Wheel)[0]);
	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(4)[Tabs]
		+ SVerticalBox::Slot().FillHeight(1)[SAssignNew(Body, SBox)[Surface.ToSharedRef()]]
	];
}

/** @brief プリセットを新規配置の初期値にするか、通常の配置画面へ戻る。 */
void SLeeTowerPanel::Show(const FPreset* Preset)
{
	if (Preset && Tool->IsModeActive()) Tool->SetArmed(false);
	Active = Preset;
	bEditing = false;
	Target.Reset();
	Status.Reset();
	if (!Preset)
	{
		Body->SetContent(Surface.ToSharedRef());
		ReturnToSurface.ExecuteIfBound();
		return;
	}
	Draft = Preset->Settings;
	Point.X = Preset->PlaneX;
	Refresh();
}

/** @brief 既存ホールドの設定を編集用と変更検出用に分けて読み込む。 */
void SLeeTowerPanel::Load(AActor* Actor)
{
	using namespace LeeTowerHolds;
	if (!Active || !Matches(Actor, Draft.Kind) || Actor->GetLevel() != CurrentLevel())
	{
		Status = TEXT("请在当前层单选一个同类抓点，或从实例列表载入。");
		return;
	}
	if (Draft.Kind == EKind::Fixed)
	{
		Show(nullptr);
		Tool->SetPlacementKind(LeeMapEditor::ELeePlacementKind::Hold);
		Tool->StartEditHold(Actor);
		return;
	}
	FSettings Values{Draft.Kind};
	if (!Read(Actor, Values))
	{
		Status = TEXT("无法读取实例参数。");
		return;
	}
	Draft = Original = Values;
	bEditing = true;
	Target = Actor;
	Status.Reset();
	Refresh();
}

/** @brief 既存の動的ホールドを高さ順に並べて選択できるようにする。 */
TSharedRef<SWidget> SLeeTowerPanel::Menu()
{
	using namespace LeeTowerHolds;
	FMenuBuilder Builder(true, nullptr);
	ULevel* Level = CurrentLevel();
	TArray<AActor*> Actors;
	if (Level)
	{
		for (AActor* Actor : Level->Actors)
		{
			if (Matches(Actor, Draft.Kind)) Actors.Add(Actor);
		}
	}
	Actors.Sort([](const AActor& A, const AActor& B) { return A.GetActorLocation().Z < B.GetActorLocation().Z; });
	if (Actors.IsEmpty()) Builder.AddWidget(SNew(STextBlock).Text(FText::FromString(TEXT("当前层没有同类实例"))), FText());
	for (AActor* Actor : Actors)
	{
		const FString Label = FString::Printf(TEXT("%s   Z %.0f"), *Actor->GetActorLabel(), Actor->GetActorLocation().Z);
		Builder.AddMenuEntry(FText::FromString(Label), FText(), FSlateIcon(),
			FUIAction(FExecuteAction::CreateSPLambda(this, [this, Weak = TWeakObjectPtr<AActor>(Actor)]
			{
				if (Weak.IsValid() && Weak->GetLevel() == CurrentLevel())
				{
					LeeTowerHolds::Select(Weak.Get());
					Load(Weak.Get());
				}
			})));
	}
	return Builder.MakeWidget();
}

/** @brief 配置種別と編集状態に合わせて入力欄と適用操作を組み直す。 */
void SLeeTowerPanel::Refresh()
{
	using namespace LeeTowerHolds;
	const bool bFixed = Draft.Kind == EKind::Fixed;
	const bool bWheel = Draft.Kind == EKind::Wheel;
	TSharedRef<SVerticalBox> Form = SNew(SVerticalBox);
	auto Row = [Form](TSharedRef<SWidget> Widget)
	{
		Form->AddSlot().AutoHeight().Padding(8, 4)[Widget];
	};
	auto Heading = [&Row](const FString& Label)
	{
		Row(SNew(STextBlock).Font(FAppStyle::GetFontStyle("BoldFont")).Text(FText::FromString(Label)).AutoWrapText(true));
	};
	auto Help = [&Row](const FString& Label)
	{
		Row(SNew(STextBlock).Text(FText::FromString(Label)).AutoWrapText(true).ColorAndOpacity(FSlateColor::UseSubduedForeground()));
	};
	auto Field = [&Row](const TCHAR* Label, auto& Value, auto Min, auto Max)
	{
		using T = std::decay_t<decltype(Value)>;
		Row(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)
			[SNew(STextBlock).Text(FText::FromString(Label))]
			+ SHorizontalBox::Slot().FillWidth(1)
			[
				SNew(SNumericEntryBox<T>)
				.MinValue(Min).MaxValue(Max).AllowSpin(false)
				.Value_Lambda([&Value]() -> TOptional<T> { return Value; })
				.OnValueCommitted_Lambda([&Value, Min, Max](T Number, ETextCommit::Type)
				{
					Value = FMath::Clamp<T>(Number, Min, Max);
				})
			]);
	};

	Heading(TEXT("编辑已有实例"));
	Row(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 4, 0)
		[SNew(SButton).Text(FText::FromString(TEXT("读取选中"))).HAlign(HAlign_Center)
			.OnClicked_Lambda([this] { Load(Selected()); return FReply::Handled(); })]
		+ SHorizontalBox::Slot().FillWidth(1)
		[SNew(SComboButton).OnGetMenuContent(this, &SLeeTowerPanel::Menu)
			.ButtonContent()[SNew(STextBlock).Text(FText::FromString(TEXT("当前层实例")))]]);

	if (bFixed) Help(TEXT("载入固定抓点会返回贴面工具，可继续编辑盒体、区块和抓握面。"));
	Heading(TEXT("新建预设"));
	TSharedRef<SWrapBox> Choices = SNew(SWrapBox).UseAllottedSize(true);
	for (const FPreset& Preset : Presets(Draft.Kind))
	{
		Choices->AddSlot().Padding(2)
		[
			SNew(SCheckBox).Style(FAppStyle::Get(), "ToggleButtonCheckbox")
			.IsChecked(!bEditing && Active == &Preset ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
			.OnCheckStateChanged_Lambda([this, Item = &Preset](ECheckBoxState) { Show(Item); })
			[SNew(STextBlock).Text(FText::FromString(Preset.Label))]
		];
	}
	Row(Choices);
	if (bEditing)
	{
		Row(SNew(STextBlock).AutoWrapText(true).Font(FAppStyle::GetFontStyle("BoldFont"))
			.Text_Lambda([this]
			{
				return FText::FromString(Target.IsValid() ? TEXT("正在编辑  ") + Target->GetActorLabel() : FString(TEXT("实例失效，请重新载入")));
			}));
		Help(TEXT("应用仅修改当前实例的参数。点上方预设可切回新建。"));
	}
	else
	{
		Heading(TEXT("放置位置（世界坐标，cm）"));
		if (bFixed)
		{
			Help(FString::Printf(TEXT("沿用区块 %s 的 X。缺少时在 X = %.0f 创建。"), Active->Block, Active->PlaneX));
			if (Active->bBridge) Help(TEXT("桥面与岩块均受塔关卡的临时桥开关控制。"));
		}
		else
		{
	// 2026.12.17 Lee start
	// Field(TEXT("抓握面 X"), Point.X, -HALF_WORLD_MAX, HALF_WORLD_MAX);
	// Help(TEXT("抓杆和定时抓点的中心位于抓握面后方 1 cm。"));
			Field(TEXT("中心 X"), Point.X, -HALF_WORLD_MAX, HALF_WORLD_MAX);
			Help(TEXT("与关卡实例的世界坐标一致，主面中心 X = 0 cm。"));
	// 2026.12.17 Lee end
		}
		Field(TEXT("横向 Y"), Point.Y, -HALF_WORLD_MAX, HALF_WORLD_MAX);
		Field(TEXT("高度 Z"), Point.Z, -HALF_WORLD_MAX, HALF_WORLD_MAX);
		Row(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 4, 0)
			[SNew(SButton).Text(FText::FromString(TEXT("取视口中心"))).HAlign(HAlign_Center)
				.OnClicked_Lambda([this, bFixed]
				{
					if (!CurrentLevel()) return FReply::Handled();
					double PlaneX = Point.X;
					if (bFixed)
					{
						TArray<FLeeMapEditorTool::FGripBlockOption> Blocks;
						Tool->GetGripBlocks(Blocks);
						for (const auto& Block : Blocks)
						{
							if (Block.Name == Active->Block && Block.PlaneX.IsSet()) PlaneX = *Block.PlaneX;
						}
					}
					if (const auto Center = Tool->GetViewportCenterAtX(PlaneX))
					{
						Point = *Center;
						Status.Reset();
					}
					else Status = TEXT("请把关卡视口对准抓握面，避免视线与平面平行。");
					return FReply::Handled();
				})]
			+ SHorizontalBox::Slot().FillWidth(1)
			[SNew(SButton).Text(FText::FromString(TEXT("取选中物体的 Y、Z"))).HAlign(HAlign_Center)
			.OnClicked_Lambda([this]
			{
				AActor* Actor = Selected();
				if (Actor && CurrentLevel() == Actor->GetLevel())
				{
					Point.Y = Actor->GetActorLocation().Y;
					Point.Z = Actor->GetActorLocation().Z;
					Status.Reset();
				}
				else Status = TEXT("请在当前层单选一个定位对象。");
				return FReply::Handled();
			})]);
		if (Active->bRing) Help(TEXT("挂环仅作无碰撞装饰，随岩点移动。"));
	}

	if (!bWheel)
	{
		Heading(TEXT("岩点尺寸（cm）"));
		Field(TEXT("宽度 Y"), Draft.Size.X, 1., HALF_WORLD_MAX);
		Field(TEXT("高度 Z"), Draft.Size.Y, 1., HALF_WORLD_MAX);
	}
	constexpr float MaxFloat = TNumericLimits<float>::Max();
	if (Draft.Kind == EKind::Timed)
	{
		Heading(TEXT("定时破碎"));
		Field(TEXT("单手寿命（秒）"), Draft.Lifetime, .1f, MaxFloat);
		Field(TEXT("双手消耗倍率"), Draft.DualMultiplier, 1.f, MaxFloat);
		Field(TEXT("破碎后重生（秒）"), Draft.RespawnDelay, .1f, MaxFloat);
		Row(SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]
		{
	// 2026.12.17 Lee start
	// return FText::FromString(FString::Printf(TEXT("全程双手约 %.2f 秒破碎。首次抓住后开始计时，松手后仍按单手速度消耗。"),
			return FText::FromString(FString::Printf(TEXT("全程双手约 %.2f 秒破碎。破碎前双手全部松开，耐久立即恢复。"),
	// 2026.12.17 Lee end
				Draft.Lifetime / Draft.DualMultiplier));
		}));
	}
	if (bWheel)
	{
		Heading(TEXT("旋转（从玩家侧看向 +X）"));
		TSharedRef<SHorizontalBox> Directions = SNew(SHorizontalBox);
		for (bool bClockwise : {true, false})
		{
			Directions->AddSlot().FillWidth(1)
			[SNew(SCheckBox).Style(FAppStyle::Get(), "RadioButton")
				.IsChecked_Lambda([this, bClockwise] { return Draft.bClockwise == bClockwise ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([this, bClockwise](ECheckBoxState) { Draft.bClockwise = bClockwise; })
				[SNew(STextBlock).Text(FText::FromString(bClockwise ? TEXT("顺时针") : TEXT("逆时针")))]];
		}
		Row(Directions);
		Field(TEXT("转速（度/秒）"), Draft.Speed, 0.f, MaxFloat);
		Row(SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]
		{
			return FText::FromString(Draft.Speed == 0 ? FString(TEXT("停转，方向仅在非零转速时保存。"))
				: FString::Printf(TEXT("每圈 %.2f 秒，相邻抓杆间隔 %.2f 秒。"), 360. / Draft.Speed, 360. / Draft.Speed / Draft.Count));
		}));
		Field(TEXT("半径（cm）"), Draft.Radius, 40.f, MaxFloat);
		Field(TEXT("抓杆数量"), Draft.Count, 1, 24);
		Field(TEXT("初始角度（度）"), Draft.Angle, -MaxFloat, MaxFloat);
		Row(SNew(SCheckBox)
			.IsChecked_Lambda([this] { return Draft.bUpright ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([this](ECheckBoxState State) { Draft.bUpright = State == ECheckBoxState::Checked; })
			[SNew(STextBlock).Text(FText::FromString(TEXT("抓杆始终水平")))]);
	}

	Row(SNew(SButton).HAlign(HAlign_Center).ContentPadding(7)
		.Text(FText::FromString(bEditing ? TEXT("应用到当前实例") : TEXT("在当前层新建")))
		.IsEnabled_Lambda([this] { return CurrentLevel() && (!bEditing || Target.IsValid()); })
		.OnClicked(this, &SLeeTowerPanel::Commit));
	Row(SNew(STextBlock).AutoWrapText(true).Text_Lambda([this] { return FText::FromString(Status); }));
	Body->SetContent(SNew(SScrollBox) + SScrollBox::Slot()[Form]);
}

/** @brief 選択と元の値が変わっていないかを確認して更新し、新規なら配置後に選択する。 */
FReply SLeeTowerPanel::Commit()
{
	using namespace LeeTowerHolds;
	ULevel* Level = CurrentLevel();
	if (!Level) return FReply::Handled();
	if (bEditing)
	{
		AActor* Actor = Target.Get();
		FSettings Latest{Draft.Kind};
		/** @brief パネルを開いた後に別の操作で変更された値を古い下書きで上書きしない。 */
		if (!Actor || Actor != Selected() || Actor->GetLevel() != Level || !Read(Actor, Latest) || Latest != Original)
		{
			Status = TEXT("选择或实例参数已变化。请重新读取后再应用。");
		}
		else if (Update(*Actor, Draft, Status))
		{
			Read(Actor, Original);
			Status = TEXT("已更新实例，可用 Ctrl+Z 撤销。");
			GEditor->RedrawLevelEditingViewports();
		}
	}
	else
	{
		UClass* FixedClass = Draft.Kind == EKind::Fixed ? Tool->ResolveHoldClass() : nullptr;
		if (AActor* Actor = Place(*Level, *Active, Draft, Point, FixedClass, Status))
		{
			LeeTowerHolds::Select(Actor);
			if (Draft.Kind != EKind::Fixed) Load(Actor);
			Status = TEXT("已新建 ") + Actor->GetActorLabel() + TEXT("，可用 Ctrl+Z 撤销。");
		}
	}
	return FReply::Handled();
}
// 2026.12.17 Lee end
// 2026.12.18 李奕勋 end
