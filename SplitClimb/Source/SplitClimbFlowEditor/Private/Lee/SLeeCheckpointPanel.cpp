// 2026.12.18 李奕勋 start
#include "Lee/SLeeCheckpointPanel.h"

#include "Components/SceneComponent.h"
#include "Components/ShapeComponent.h"
#include "DragAndDrop/DecoratedDragDropOp.h"
#include "Editor.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "GameFramework/WorldSettings.h"
#include "IDetailsView.h"
#include "Lee/Actor/LeeClimbCheckpoint.h"
#include "Lee/Actor/LeeClimbFallZone.h"
#include "Lee/Actor/LeeClimbGoalZone.h"
#include "Lee/Actor/LeeNarrativeTriggerZone.h"
#include "Lee/GameFramework/LeeClimbGameMode.h"
#include "Lee/LeeCheckpointEditor.h"
#include "Lee/LeeCheckpointPlacementMode.h"
#include "LevelUtils.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "ScopedTransaction.h"
#include "Selection.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "LeeCheckpointPanel"

namespace
{
	/** @brief 検証で見つかった問題を強調する文字色。 */
	const FSlateColor WarningColor(FLinearColor(1.0f, 0.68f, 0.25f));

	/** @brief 移動元のアクタを保持するルート並べ替え操作。 */
	class FCheckpointOrderDrag final : public FDecoratedDragDropOp
	{
	public:
		DRAG_DROP_OPERATOR_TYPE(FCheckpointOrderDrag, FDecoratedDragDropOp)

		/**
		 * @brief 並べ替えるアクタの弱参照とドラッグ中の表示名を設定する。
		 * @param Source ドラッグ元のアクタ。
		 * @return チェックポイント行のドラッグ操作。
		 */
		static TSharedRef<FCheckpointOrderDrag> Create(AActor& Source)
		{
			const TSharedRef<FCheckpointOrderDrag> Drag = MakeShared<FCheckpointOrderDrag>();
			Drag->Actor = &Source;
			Drag->DefaultHoverText = FText::FromString(Source.GetActorLabel());
			Drag->CurrentHoverText = Drag->DefaultHoverText;
			Drag->Construct();
			return Drag;
		}

		/** @brief ドラッグ開始時に選ばれていた移動元のアクタ。 */
		TWeakObjectPtr<AActor> Actor;
	};

	/**
	 * @brief ルート上の地点を識別できる表示名を組み立てる。
	 * @param Checkpoint 対象のチェックポイント。
	 * @return 一覧と復帰先メニューに表示する地点情報。
	 */
	FText DescribeCheckpoint(const ALeeClimbCheckpoint& Checkpoint)
	{
		const FText Id = Checkpoint.GetCheckpointId().IsNone()
			? LOCTEXT("MissingId", "未设置 ID")
			: FText::FromName(Checkpoint.GetCheckpointId());
		return FText::Format(LOCTEXT("DescribeTarget", "{0}（{1}，序号 {2}）"),
			FText::FromString(Checkpoint.GetActorLabel()), Id, FText::AsNumber(Checkpoint.GetCheckpointOrder()));
	}

	/**
	 * @brief 復帰先の指定がない場合の表示を用意する。
	 * @return 既定の復帰規則を示す文言。
	 */
	FText DefaultFallTargetText()
	{
		return LOCTEXT("DefaultFallTarget", "当前检查点或起点");
	}

	/// @brief 行の中央へのドロップを下側への挿入に変換する。
	/// @param Zone 復帰先を設定する落下領域。
	/** @return ドロップ位置を行間に限定し、行の中央は行の下とする。 */
	EItemDropZone ToInsertionZone(EItemDropZone Zone)
	{
		return Zone == EItemDropZone::AboveItem ? Zone : EItemDropZone::BelowItem;
	}
}

/** @brief 地点と領域の一覧、詳細欄を組み立ててエディタの変更を購読する。 */
void SLeeCheckpointPanel::Construct(const FArguments&)
{
	FDetailsViewArgs DetailsArgs;
	DetailsArgs.bHideSelectionTip = true;
	DetailsArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
	Details = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor").CreateDetailView(DetailsArgs);
	Details->SetIsPropertyEditingEnabledDelegate(FIsPropertyEditingEnabled::CreateSP(this, &SLeeCheckpointPanel::CanEditSelection));

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(8, 5)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				// 2026.12.11 李奕勋 start
				// SNew(SButton)
				// .Text(this, &SLeeCheckpointPanel::GetPlacementButtonText)
				// .IsEnabled(this, &SLeeCheckpointPanel::CanEditCurrentMap)
				// .OnClicked(this, &SLeeCheckpointPanel::TogglePlacement)
				MakePlacementButton(EPlacementKind::Checkpoint, LOCTEXT("StartPlacement", "放置检查点"))
				// 2026.12.11 李奕勋 end
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0, 0, 0)
			[
				MakePlacementButton(EPlacementKind::Narrative, LOCTEXT("PlaceNarrative", "放置提示区"))
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0, 0, 0)
			[
				MakePlacementButton(EPlacementKind::Goal, LOCTEXT("PlaceGoal", "放置终点区"))
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(8, 0)
			[
				SNew(STextBlock).Text(this, &SLeeCheckpointPanel::GetStatusText).AutoWrapText(true)
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(8, 2)
		[
			SNew(STextBlock)
			.Text_Lambda([this] { return Validation; })
			.ColorAndOpacity(WarningColor)
			.AutoWrapText(true)
		]
		+ SVerticalBox::Slot().FillHeight(1.0f)
		[
			SNew(SSplitter)
			+ SSplitter::Slot().Value(0.52f)
			[
				SNew(SSplitter).Orientation(Orient_Vertical)
				// 2026.12.11 李奕勋 start
				// + SSplitter::Slot().Value(0.65f)
				+ SSplitter::Slot().Value(0.44f)
				// 2026.12.11 李奕勋 end
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(8, 5)
					[
						SNew(STextBlock).Text(LOCTEXT("CheckpointHeading", "检查点 · 输入序号，或拖动行从 0 重新编号"))
						.AutoWrapText(true)
					]
					+ SVerticalBox::Slot().FillHeight(1.0f)
					[
						SAssignNew(CheckpointList, SListView<FActorItem>)
						.ListItemsSource(&Checkpoints)
						.SelectionMode(ESelectionMode::Single)
						.OnGenerateRow(this, &SLeeCheckpointPanel::MakeCheckpointRow)
						.OnSelectionChanged(this, &SLeeCheckpointPanel::OnRowSelected)
						.OnMouseButtonDoubleClick(this, &SLeeCheckpointPanel::OnRowDoubleClicked)
					]
				]
				// 2026.12.11 李奕勋 start
				// + SSplitter::Slot().Value(0.35f)
				+ SSplitter::Slot().Value(0.28f)
				// 2026.12.11 李奕勋 end
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(8, 5)
					[
						SNew(STextBlock).Text(LOCTEXT("FallHeading", "回落区"))
					]
					+ SVerticalBox::Slot().FillHeight(1.0f)
					[
						SAssignNew(FallList, SListView<FActorItem>)
						.ListItemsSource(&FallZones)
						.SelectionMode(ESelectionMode::Single)
						.OnGenerateRow(this, &SLeeCheckpointPanel::MakeFallRow)
						.OnSelectionChanged(this, &SLeeCheckpointPanel::OnRowSelected)
						.OnMouseButtonDoubleClick(this, &SLeeCheckpointPanel::OnRowDoubleClicked)
					]
				]
				+ SSplitter::Slot().Value(0.28f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(8, 5)
					[
						SNew(STextBlock).Text(LOCTEXT("FlowZonesHeading", "提示区与终点区"))
					]
					+ SVerticalBox::Slot().FillHeight(1.0f)
					[
						SAssignNew(TriggerList, SListView<FActorItem>)
						.ListItemsSource(&TriggerZones)
						.SelectionMode(ESelectionMode::Single)
						.OnGenerateRow(this, &SLeeCheckpointPanel::MakeTriggerRow)
						.OnSelectionChanged(this, &SLeeCheckpointPanel::OnRowSelected)
						.OnMouseButtonDoubleClick(this, &SLeeCheckpointPanel::OnRowDoubleClicked)
					]
				]
			]
			+ SSplitter::Slot().Value(0.48f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(6, 5)
				[
					SNew(SHorizontalBox)
					.IsEnabled(this, &SLeeCheckpointPanel::CanEditSelection)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
					[
						SNew(SButton).Text(LOCTEXT("Focus", "视口定位")).OnClicked(this, &SLeeCheckpointPanel::FocusActor)
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
					[
						SNew(SButton).Text(LOCTEXT("TriggerBox", "触发盒"))
						.OnClicked(this, &SLeeCheckpointPanel::SelectComponent, false)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SButton).Text(LOCTEXT("SpawnPoint", "归位点"))
						.Visibility_Lambda([this] { return HasCheckpointSelected() ? EVisibility::Visible : EVisibility::Collapsed; })
						.OnClicked(this, &SLeeCheckpointPanel::SelectComponent, true)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(6, 0, 6, 5)
				[
					SNew(SHorizontalBox)
					.Visibility_Lambda([this] { return HasFallZoneSelected() ? EVisibility::Visible : EVisibility::Collapsed; })
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
					[
						SNew(STextBlock).Text(LOCTEXT("FallTargetLabel", "回落目标"))
					]
					+ SHorizontalBox::Slot().FillWidth(1.0f)
					[
						SAssignNew(FallTargetButton, SComboButton)
						.IsEnabled(this, &SLeeCheckpointPanel::CanEditSelection)
						.OnGetMenuContent(this, &SLeeCheckpointPanel::MakeFallTargetMenu)
						.ButtonContent()
						[
							SNew(STextBlock).Text(this, &SLeeCheckpointPanel::GetFallTargetText)
							.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
						]
					]
				]
				+ SVerticalBox::Slot().FillHeight(1.0f)
				[
					Details.ToSharedRef()
				]
			]
		]
	];

	GEngine->OnLevelActorAdded().AddSP(this, &SLeeCheckpointPanel::OnActorListChanged);
	GEngine->OnLevelActorDeleted().AddSP(this, &SLeeCheckpointPanel::OnActorListChanged);
	FCoreUObjectDelegates::OnObjectPropertyChanged.AddSP(this, &SLeeCheckpointPanel::OnPropertyChanged);
	USelection::SelectionChangedEvent.AddSP(this, &SLeeCheckpointPanel::OnEditorSelectionChanged);
	USelection::SelectObjectEvent.AddSP(this, &SLeeCheckpointPanel::OnEditorSelectionChanged);
	FEditorDelegates::PostUndoRedo.AddSP(this, &SLeeCheckpointPanel::OnUndoRedo);
	FEditorDelegates::BeginPIE.AddSP(this, &SLeeCheckpointPanel::OnBeginPIE);
	FEditorDelegates::EndPIE.AddSP(this, &SLeeCheckpointPanel::OnEndPIE);
}

/** @brief パネルの破棄時に配置操作と変更の購読を終了する。 */
SLeeCheckpointPanel::~SLeeCheckpointPanel()
{
	FLeeCheckpointPlacementMode::Stop();
	if (GEngine)
	{
		GEngine->OnLevelActorAdded().RemoveAll(this);
		GEngine->OnLevelActorDeleted().RemoveAll(this);
	}
	FCoreUObjectDelegates::OnObjectPropertyChanged.RemoveAll(this);
	USelection::SelectionChangedEvent.RemoveAll(this);
	USelection::SelectObjectEvent.RemoveAll(this);
	FEditorDelegates::PostUndoRedo.RemoveAll(this);
	FEditorDelegates::BeginPIE.RemoveAll(this);
	FEditorDelegates::EndPIE.RemoveAll(this);
}

/** @brief 保留中の一覧再取得と選択同期をまとめて処理する。 */
void SLeeCheckpointPanel::Tick(const FGeometry&, double, float)
{
	/** @brief デリゲート処理中に Slate の選択や行を再構築しない。 */
	if (bRefreshActors)
	{
		bRefreshActors = false;
		RefreshActors();
	}
	if (bRefreshSelection)
	{
		bRefreshSelection = false;
		UpdateSelection();
	}
}

/** @brief 編集中の地点と領域を再収集し、順番や復帰先の問題を検出する。 */
void SLeeCheckpointPanel::RefreshActors()
{
	Checkpoints.Reset();
	FallZones.Reset();
	TriggerZones.Reset();
	CheckpointWarnings.Reset();
	FallWarnings.Reset();
	Validation = FText::GetEmpty();
	UWorld* World = LeeCheckpointEditor::GetWorld();
	if (!World)
	{
		Validation = LOCTEXT("NoMap", "请先打开要编辑的关卡。");
		CheckpointList->RequestListRefresh();
		FallList->RequestListRefresh();
		TriggerList->RequestListRefresh();
		return;
	}

	TMap<FName, int32> IdCounts;
	TMap<int32, int32> OrderCounts;
	int32 HighestOrder = INDEX_NONE;
	for (TActorIterator<ALeeClimbCheckpoint> It(World); It; ++It)
	{
		ALeeClimbCheckpoint* Checkpoint = *It;
		Checkpoints.Add(Checkpoint);
		++IdCounts.FindOrAdd(Checkpoint->GetCheckpointId());
		++OrderCounts.FindOrAdd(Checkpoint->GetCheckpointOrder());
		HighestOrder = FMath::Max(HighestOrder, Checkpoint->GetCheckpointOrder());
	}
	Checkpoints.Sort([](const FActorItem& Left, const FActorItem& Right)
	{
		const ALeeClimbCheckpoint* A = CastChecked<ALeeClimbCheckpoint>(Left.Get());
		const ALeeClimbCheckpoint* B = CastChecked<ALeeClimbCheckpoint>(Right.Get());
		return A->GetCheckpointOrder() == B->GetCheckpointOrder()
			? A->GetPathName() < B->GetPathName()
			: A->GetCheckpointOrder() < B->GetCheckpointOrder();
	});

	for (const FActorItem& Item : Checkpoints)
	{
		const ALeeClimbCheckpoint* Checkpoint = CastChecked<ALeeClimbCheckpoint>(Item.Get());
		TArray<FText> Issues;
		if (Checkpoint->GetCheckpointId().IsNone())
		{
			Issues.Add(LOCTEXT("EmptyId", "缺少 ID"));
		}
		else if (IdCounts.FindRef(Checkpoint->GetCheckpointId()) > 1)
		{
			Issues.Add(LOCTEXT("DuplicateId", "ID 重复"));
		}
		if (Checkpoint->GetCheckpointOrder() < 0)
		{
			Issues.Add(LOCTEXT("InvalidOrder", "序号小于 0"));
		}
		else if (OrderCounts.FindRef(Checkpoint->GetCheckpointOrder()) > 1)
		{
			Issues.Add(LOCTEXT("DuplicateOrder", "序号重复"));
		}
		if (!Issues.IsEmpty())
		{
			CheckpointWarnings.Add(Item, FText::Join(LOCTEXT("WarningSeparator", "，"), Issues));
		}
	}

	for (TActorIterator<ALeeClimbFallZone> It(World); It; ++It)
	{
		ALeeClimbFallZone* FallZone = *It;
		FallZones.Add(FallZone);
		ALeeClimbCheckpoint* Target = LeeCheckpointEditor::GetFallTarget(*FallZone);
		if (Target && !Checkpoints.Contains(FActorItem(Target)))
		{
			FallWarnings.Add(FallZone, LOCTEXT("MissingFallTarget", "目标不在当前地图的已加载检查点中"));
		}
		else if (Target && (Target->GetCheckpointOrder() < 0 || Target->GetCheckpointOrder() >= HighestOrder))
		{
			FallWarnings.Add(FallZone, LOCTEXT("ImpossibleFallTarget", "目标序号无效，或没有比目标更高的检查点"));
		}
	}
	FallZones.Sort([](const FActorItem& Left, const FActorItem& Right)
	{
		return Left.Get()->GetActorLabel() < Right.Get()->GetActorLabel();
	});
	for (TActorIterator<ALeeNarrativeTriggerZone> It(World); It; ++It)
	{
		TriggerZones.Add(*It);
	}
	for (TActorIterator<ALeeClimbGoalZone> It(World); It; ++It)
	{
		TriggerZones.Add(*It);
	}
	TriggerZones.Sort([](const FActorItem& Left, const FActorItem& Right)
	{
		return Left.Get()->GetActorLabel() < Right.Get()->GetActorLabel();
	});

	TArray<FText> Summary;
	if (!Cast<ALeeClimbGameMode>(LeeCheckpointEditor::GetGameMode(*World)))
	{
		Summary.Add(LOCTEXT("MissingGameMode", "当前关卡未使用主游戏模式，请检查世界设置中的游戏模式。"));
	}
	if (Checkpoints.IsEmpty())
	{
		Summary.Add(LOCTEXT("NoCheckpoints", "当前关卡尚未放置检查点。"));
	}
	const int32 IssueCount = CheckpointWarnings.Num() + FallWarnings.Num();
	if (IssueCount > 0)
	{
		Summary.Add(FText::Format(LOCTEXT("IssueCount", "有 {0} 个 Actor 需要检查。"), FText::AsNumber(IssueCount)));
	}
	Validation = FText::Join(FText::FromString(TEXT("\n")), Summary);
	CheckpointList->RequestListRefresh();
	FallList->RequestListRefresh();
	TriggerList->RequestListRefresh();
	bRefreshSelection = true;
}

/** @brief エディタの選択を一覧と詳細パネルに反映する。 */
void SLeeCheckpointPanel::UpdateSelection()
{
	AActor* Actor = nullptr;
	USceneComponent* Component = nullptr;
	if (GEditor && !GEditor->PlayWorld)
	{
		Component = GEditor->GetSelectedComponents()->GetTop<USceneComponent>();
		Actor = Component ? Component->GetOwner() : GEditor->GetSelectedActors()->GetTop<AActor>();
	}
	const FActorItem Item(Actor);
	const bool bCheckpoint = Checkpoints.Contains(Item);
	const bool bFallZone = FallZones.Contains(Item);
	// 2026.12.11 李奕勋 start
	// if (!bCheckpoint && !bFallZone)
	const bool bTriggerZone = TriggerZones.Contains(Item);
	if (!bCheckpoint && !bFallZone && !bTriggerZone)
	// 2026.12.11 李奕勋 end
	{
		Actor = nullptr;
		Component = nullptr;
	}
	const bool bActorChanged = SelectedActor != Actor;
	const bool bComponentChanged = SelectedComponent != Component;
	SelectedActor = Actor;
	SelectedComponent = Component;
	if (bCheckpoint)
	{
		CheckpointList->SetSelection(Item, ESelectInfo::Direct);
		if (bActorChanged)
		{
			CheckpointList->RequestScrollIntoView(Item);
		}
	}
	else
	{
		CheckpointList->ClearSelection();
	}
	if (bFallZone)
	{
		FallList->SetSelection(Item, ESelectInfo::Direct);
		if (bActorChanged)
		{
			FallList->RequestScrollIntoView(Item);
		}
	}
	else
	{
		FallList->ClearSelection();
	}
	if (bTriggerZone)
	{
		TriggerList->SetSelection(Item, ESelectInfo::Direct);
		if (bActorChanged)
		{
			TriggerList->RequestScrollIntoView(Item);
		}
	}
	else
	{
		TriggerList->ClearSelection();
	}
	if (bActorChanged || bComponentChanged)
	{
		Details->SetObject(Component ? static_cast<UObject*>(Component) : Actor);
	}
}

/** @brief アクタの追加・削除を一覧の再取得に反映する。 */
void SLeeCheckpointPanel::OnActorListChanged(AActor* Actor)
{
	if (Actor && Actor->GetWorld() == LeeCheckpointEditor::GetWorld()
		// 2026.12.11 李奕勋 start
		// && (Actor->IsA<ALeeClimbCheckpoint>() || Actor->IsA<ALeeClimbFallZone>()))
		&& Actor->IsA<ALeeClimbTriggerVolume>())
		// 2026.12.11 李奕勋 end
	{
		bRefreshActors = true;
	}
}

/** @brief 編集対象のプロパティ変更に応じて表示更新を予約する。 */
void SLeeCheckpointPanel::OnPropertyChanged(UObject* Object, FPropertyChangedEvent& Event)
{
	const AActor* Actor = Cast<AActor>(Object);
	if (Actor && Actor->GetWorld() == LeeCheckpointEditor::GetWorld()
		// 2026.12.11 李奕勋 start
		// && (Actor->IsA<ALeeClimbCheckpoint>() || Actor->IsA<ALeeClimbFallZone>() || Actor->IsA<AWorldSettings>())
		&& (Actor->IsA<ALeeClimbTriggerVolume>() || Actor->IsA<AWorldSettings>())
		// 2026.12.11 李奕勋 end
		&& Event.ChangeType != EPropertyChangeType::Interactive)
	{
		bRefreshActors = true;
	}
}

/** @brief エディタで変更された選択の読み直しを予約する。 */
void SLeeCheckpointPanel::OnEditorSelectionChanged(UObject*)
{
	bRefreshSelection = true;
}

/** @brief PIE 開始時にレベル編集用の操作を中断する。 */
void SLeeCheckpointPanel::OnBeginPIE(bool)
{
	FLeeCheckpointPlacementMode::Stop();
	PlacementStatus = FText::GetEmpty();
	bRefreshSelection = true;
}

/** @brief PIE 終了後に編集マップの情報を再取得する。 */
void SLeeCheckpointPanel::OnEndPIE(bool)
{
	bRefreshActors = true;
}

/** @brief 取り消しや再実行の結果を一覧と選択に反映する。 */
void SLeeCheckpointPanel::OnUndoRedo()
{
	bRefreshActors = true;
}

/** @brief ユーザーが選んだ行をエディタのアクタ選択と同期する。 */
void SLeeCheckpointPanel::OnRowSelected(FActorItem Item, ESelectInfo::Type SelectInfo)
{
	if (SelectInfo != ESelectInfo::Direct && Item.IsValid())
	{
		LeeCheckpointEditor::Select(*Item.Get());
		bRefreshSelection = true;
	}
}

/** @brief ダブルクリックした行のアクタへ視点を移す。 */
void SLeeCheckpointPanel::OnRowDoubleClicked(FActorItem Item)
{
	if (Item.IsValid() && GEditor && !GEditor->PlayWorld && Item->GetWorld() == LeeCheckpointEditor::GetWorld())
	{
		LeeCheckpointEditor::Select(*Item.Get());
		GEditor->MoveViewportCamerasToActor(*Item.Get(), true);
	}
}

/** @brief 通過順の編集とドラッグに対応する地点行を作る。 */
TSharedRef<ITableRow> SLeeCheckpointPanel::MakeCheckpointRow(FActorItem Item, const TSharedRef<STableViewBase>& Table)
{
	const auto GetCheckpoint = [Item] { return Cast<ALeeClimbCheckpoint>(Item.Get()); };
	return SNew(STableRow<FActorItem>, Table)
		.Padding(FMargin(5, 3))
		.ToolTipText(LOCTEXT("DragTooltip", "拖动此行调整路线顺序。"))
		.OnDragDetected(this, &SLeeCheckpointPanel::StartRowDrag, Item)
		.OnCanAcceptDrop(this, &SLeeCheckpointPanel::CanAcceptRowDrop)
		.OnAcceptDrop(this, &SLeeCheckpointPanel::AcceptRowDrop)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 5, 0)
			[
				SNew(SBox).WidthOverride(58.0f)
				[
					SNew(SSpinBox<int32>)
					.EnableSlider(false)
					.MinValue(0)
					.IsEnabled_Lambda([Item] { return LeeCheckpointEditor::CanEdit(Item.Get()); })
					.ToolTipText(LOCTEXT("OrderTooltip", "输入大于或等于 0 的序号。"))
					.Value_Lambda([GetCheckpoint]
					{
						const ALeeClimbCheckpoint* Checkpoint = GetCheckpoint();
						return Checkpoint ? Checkpoint->GetCheckpointOrder() : 0;
					})
					.OnValueCommitted(this, &SLeeCheckpointPanel::CommitOrder, Item)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
					.Text_Lambda([Item] { return Item.IsValid() ? FText::FromString(Item->GetActorLabel()) : FText::GetEmpty(); })
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text_Lambda([GetCheckpoint]
					{
						const ALeeClimbCheckpoint* Checkpoint = GetCheckpoint();
						return Checkpoint && !Checkpoint->GetCheckpointId().IsNone()
							? FText::FromName(Checkpoint->GetCheckpointId())
							: LOCTEXT("MissingIdRow", "未设置 ID");
					})
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(this, &SLeeCheckpointPanel::GetCheckpointWarning, Item)
					.Visibility_Lambda([this, Item] { return CheckpointWarnings.Contains(Item) ? EVisibility::Visible : EVisibility::Collapsed; })
					.ColorAndOpacity(WarningColor).AutoWrapText(true)
				]
			]
		];
}

/** @brief 復帰先と検証結果を表示する落下領域の行を作る。 */
TSharedRef<ITableRow> SLeeCheckpointPanel::MakeFallRow(FActorItem Item, const TSharedRef<STableViewBase>& Table)
{
	return SNew(STableRow<FActorItem>, Table)
		.Padding(FMargin(5, 3))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
				.Text_Lambda([Item] { return Item.IsValid() ? FText::FromString(Item->GetActorLabel()) : FText::GetEmpty(); })
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
				.Text_Lambda([Item]
				{
					ALeeClimbFallZone* Zone = Cast<ALeeClimbFallZone>(Item.Get());
					const ALeeClimbCheckpoint* Target = Zone ? LeeCheckpointEditor::GetFallTarget(*Zone) : nullptr;
					return IsValid(Target) ? DescribeCheckpoint(*Target) : DefaultFallTargetText();
				})
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Text(this, &SLeeCheckpointPanel::GetFallWarning, Item)
				.Visibility_Lambda([this, Item] { return FallWarnings.Contains(Item) ? EVisibility::Visible : EVisibility::Collapsed; })
				.ColorAndOpacity(WarningColor).AutoWrapText(true)
			]
		];
}

/** @brief 台詞タグまたはゴールを識別できる領域の行を作る。 */
TSharedRef<ITableRow> SLeeCheckpointPanel::MakeTriggerRow(FActorItem Item, const TSharedRef<STableViewBase>& Table)
{
	return SNew(STableRow<FActorItem>, Table)
		.Padding(FMargin(5, 3))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
				.Text_Lambda([Item] { return Item.IsValid() ? FText::FromString(Item->GetActorLabel()) : FText::GetEmpty(); })
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).OverflowPolicy(ETextOverflowPolicy::Ellipsis)
				.Text_Lambda([Item]
				{
					const auto* Hint = Cast<ALeeNarrativeTriggerZone>(Item.Get());
					if (Hint)
					{
						return Hint->GetNarrativeTag().IsNone()
							? LOCTEXT("MissingNarrativeTag", "提示区 · 请填写提示标签")
							: FText::Format(LOCTEXT("NarrativeZoneRow", "提示区 · {0}"), FText::FromName(Hint->GetNarrativeTag()));
					}
					return LOCTEXT("GoalZoneRow", "终点区");
				})
				.ColorAndOpacity_Lambda([Item]
				{
					const auto* Shape = Item.IsValid() ? Cast<UShapeComponent>(Item->GetRootComponent()) : nullptr;
					return Shape ? FSlateColor(FLinearColor::FromSRGBColor(Shape->ShapeColor)) : FSlateColor::UseForeground();
				})
			]
		];
}

/** @brief 既定の復帰規則とマップ内の候補を選択肢にする。 */
TSharedRef<SWidget> SLeeCheckpointPanel::MakeFallTargetMenu()
{
	FMenuBuilder Menu(true, nullptr);
	const auto AddTarget = [this, &Menu](const FText& Label, ALeeClimbCheckpoint* Target)
	{
		Menu.AddMenuEntry(Label, FText::GetEmpty(), FSlateIcon(),
			FUIAction(FExecuteAction::CreateSP(this, &SLeeCheckpointPanel::BindFallTarget, TWeakObjectPtr<ALeeClimbCheckpoint>(Target))));
	};
	AddTarget(DefaultFallTargetText(), nullptr);
	for (const FActorItem& Item : Checkpoints)
	{
		if (ALeeClimbCheckpoint* Checkpoint = Cast<ALeeClimbCheckpoint>(Item.Get()))
		{
			AddTarget(DescribeCheckpoint(*Checkpoint), Checkpoint);
		}
	}
	return Menu.MakeWidget();
}

/** @brief 選択中の落下領域に設定された復帰先を表示用に解決する。 */
FText SLeeCheckpointPanel::GetFallTargetText() const
{
	ALeeClimbFallZone* Zone = Cast<ALeeClimbFallZone>(SelectedActor.Get());
	const ALeeClimbCheckpoint* Target = Zone ? LeeCheckpointEditor::GetFallTarget(*Zone) : nullptr;
	return IsValid(Target) ? DescribeCheckpoint(*Target) : DefaultFallTargetText();
}

/** @brief 指定地点の検証結果を参照する。 */
FText SLeeCheckpointPanel::GetCheckpointWarning(FActorItem Item) const
{
	return CheckpointWarnings.FindRef(Item);
}

/** @brief 指定した落下領域の検証結果を参照する。 */
FText SLeeCheckpointPanel::GetFallWarning(FActorItem Item) const
{
	return FallWarnings.FindRef(Item);
}

/** @brief 編集状態に合わせて検証結果や配置結果を選ぶ。 */
FText SLeeCheckpointPanel::GetStatusText() const
{
	if (FLeeCheckpointPlacementMode::IsPlacing(EPlacementKind::Narrative) && PlacementStatus.IsEmpty())
	{
		return LOCTEXT("NarrativePlacementPrompt", "在视口点击岩面或平台。按 Esc 取消。");
	}
	if (FLeeCheckpointPlacementMode::IsActive())
	{
		return PlacementStatus.IsEmpty()
			? LOCTEXT("PlacementPrompt", "在关卡视口点击平台顶面。按 Esc 取消。")
			: PlacementStatus;
	}
	return PlacementStatus.IsEmpty() ? LOCTEXT("SelectPrompt", "选中一行查看详情，双击定位到场景。") : PlacementStatus;
}

// 2026.12.11 李奕勋 start
// FText SLeeCheckpointPanel::GetPlacementButtonText() const
// {
// 	return FLeeCheckpointPlacementMode::IsActive()
// 		? LOCTEXT("CancelPlacement", "取消放置")
// 		: LOCTEXT("StartPlacement", "放置检查点");
// }
/** @brief 対象ごとに配置の開始と取消を切り替えるボタンを作る。 */
TSharedRef<SWidget> SLeeCheckpointPanel::MakePlacementButton(EPlacementKind Kind, const FText& Label)
{
	return SNew(SButton)
		.Text_Lambda([Kind, Label]
		{
			return FLeeCheckpointPlacementMode::IsPlacing(Kind) ? LOCTEXT("CancelPlacement", "取消放置") : Label;
		})
		.IsEnabled(this, &SLeeCheckpointPanel::CanEditCurrentMap)
		.OnClicked(this, &SLeeCheckpointPanel::TogglePlacement, Kind);
}

// FReply SLeeCheckpointPanel::TogglePlacement()
/** @brief 同じ種類なら配置を取り消し、異なる種類なら対象を切り替える。 */
FReply SLeeCheckpointPanel::TogglePlacement(EPlacementKind Kind)
{
	PlacementStatus = FText::GetEmpty();
	// if (FLeeCheckpointPlacementMode::IsActive())
	if (FLeeCheckpointPlacementMode::IsPlacing(Kind))
	{
		FLeeCheckpointPlacementMode::Stop();
	}
	else if (CanEditCurrentMap())
	{
		// FLeeCheckpointPlacementMode::Start(*LeeCheckpointEditor::GetWorld(),
		FLeeCheckpointPlacementMode::Start(*LeeCheckpointEditor::GetWorld(), Kind,
			FLeeCheckpointPlacementMode::FOnPlacement::CreateSP(this, &SLeeCheckpointPanel::OnPlaced));
	}
	return FReply::Handled();
}

// void SLeeCheckpointPanel::OnPlaced(ALeeClimbCheckpoint* Checkpoint, const FText& Result)
/** @brief 配置結果を表示し、作成したアクタに選択を合わせる。 */
void SLeeCheckpointPanel::OnPlaced(AActor* Actor, const FText& Result)
{
	PlacementStatus = Result;
	// if (Checkpoint)
	if (Actor)
	{
		// LeeCheckpointEditor::Select(*Checkpoint);
		LeeCheckpointEditor::Select(*Actor);
		bRefreshActors = true;
	}
}
// 2026.12.11 李奕勋 end

/** @brief ビューを選択中のアクタに合わせる。 */
FReply SLeeCheckpointPanel::FocusActor()
{
	if (AActor* Actor = SelectedActor.Get(); Actor && GEditor && !GEditor->PlayWorld && Actor->GetWorld() == LeeCheckpointEditor::GetWorld())
	{
		GEditor->MoveViewportCamerasToActor(*Actor, true);
	}
	return FReply::Handled();
}

/** @brief 復帰基準または判定箱を詳細編集の対象にする。 */
FReply SLeeCheckpointPanel::SelectComponent(bool bSpawnPoint)
{
	if (AActor* Actor = SelectedActor.Get())
	{
		ALeeClimbCheckpoint* Checkpoint = Cast<ALeeClimbCheckpoint>(Actor);
		USceneComponent* Component = bSpawnPoint
			? (Checkpoint ? LeeCheckpointEditor::GetSpawnPoint(*Checkpoint) : nullptr)
			: Actor->GetRootComponent();
		if (Component)
		{
			LeeCheckpointEditor::Select(*Actor, Component);
		}
	}
	return FReply::Handled();
}

/** @brief 編集可能なチェックポイント行から並べ替えを開始する。 */
FReply SLeeCheckpointPanel::StartRowDrag(const FGeometry&, const FPointerEvent&, FActorItem Item)
{
	if (LeeCheckpointEditor::CanEdit(Item.Get()))
	{
		return FReply::Handled().BeginDragDrop(FCheckpointOrderDrag::Create(*Item.Get()));
	}
	return FReply::Unhandled();
}

/** @brief 同じ行や更新待ちの一覧へのドロップを拒否する。 */
TOptional<EItemDropZone> SLeeCheckpointPanel::CanAcceptRowDrop(const FDragDropEvent& Event, EItemDropZone Zone, FActorItem Target) const
{
	const TSharedPtr<FCheckpointOrderDrag> Drag = Event.GetOperationAs<FCheckpointOrderDrag>();
	if (!Drag || bRefreshActors || Drag->Actor == Target || !Checkpoints.Contains(Drag->Actor) || !Checkpoints.Contains(Target)
		|| !LeeCheckpointEditor::CanEdit(Drag->Actor.Get()) || !LeeCheckpointEditor::CanEdit(Target.Get()))
	{
		return {};
	}
	return ToInsertionZone(Zone);
}

/** @brief 変更対象すべての編集可否を確認し、並べ替えを一つの履歴に記録する。 */
FReply SLeeCheckpointPanel::AcceptRowDrop(const FDragDropEvent& Event, EItemDropZone Zone, FActorItem Target)
{
	if (!CanAcceptRowDrop(Event, Zone, Target).IsSet())
	{
		return FReply::Unhandled();
	}
	const FActorItem Source = Event.GetOperationAs<FCheckpointOrderDrag>()->Actor;
	TArray<FActorItem> Ordered = Checkpoints;
	Ordered.RemoveSingle(Source);
	const int32 TargetIndex = Ordered.IndexOfByKey(Target);
	Ordered.Insert(Source, TargetIndex + (ToInsertionZone(Zone) == EItemDropZone::BelowItem ? 1 : 0));
	if (Ordered == Checkpoints)
	{
		return FReply::Handled();
	}

	/** @brief 変更される行を先に確認し、ロックされたレベルへの部分適用を防ぐ。 */
	/** @brief 途中にロックされた地点がある場合に一部だけ採番されないよう、書き込み前に全件を確認する。 */
	TArray<ALeeClimbCheckpoint*> ChangedPoints;
	TArray<int32> ChangedOrders;
	for (int32 Index = 0; Index < Ordered.Num(); ++Index)
	{
		ALeeClimbCheckpoint* Checkpoint = Cast<ALeeClimbCheckpoint>(Ordered[Index].Get());
		if (!Checkpoint || (Checkpoint->GetCheckpointOrder() != Index && !LeeCheckpointEditor::CanEdit(Checkpoint)))
		{
			PlacementStatus = LOCTEXT("OrderLocked", "有需要重新编号的检查点位于锁定关卡中。");
			return FReply::Handled();
		}
		if (Checkpoint->GetCheckpointOrder() != Index)
		{
			ChangedPoints.Add(Checkpoint);
			ChangedOrders.Add(Index);
		}
	}
	if (!ChangedPoints.IsEmpty())
	{
		const FScopedTransaction Transaction(LOCTEXT("ReorderUndo", "重排检查点"));
		for (int32 Index = 0; Index < ChangedPoints.Num(); ++Index)
		{
			LeeCheckpointEditor::SetOrder(*ChangedPoints[Index], ChangedOrders[Index]);
		}
	}
	PlacementStatus = LOCTEXT("ReorderDone", "已按拖放顺序重新编号。");
	bRefreshActors = true;
	return FReply::Handled();
}

/** @brief 取消や負値を除外して変更された通過順を確定する。 */
void SLeeCheckpointPanel::CommitOrder(int32 Order, ETextCommit::Type CommitType, FActorItem Item)
{
	ALeeClimbCheckpoint* Checkpoint = Cast<ALeeClimbCheckpoint>(Item.Get());
	if (CommitType == ETextCommit::OnCleared || Order < 0 || !LeeCheckpointEditor::CanEdit(Checkpoint)
		|| Checkpoint->GetCheckpointOrder() == Order)
	{
		return;
	}
	const FScopedTransaction Transaction(LOCTEXT("ChangeOrderUndo", "修改检查点序号"));
	LeeCheckpointEditor::SetOrder(*Checkpoint, Order);
	PlacementStatus = FText::GetEmpty();
	bRefreshActors = true;
}

/** @brief 参照先が現在の一覧に存在することを確認して復帰先を更新する。 */
void SLeeCheckpointPanel::BindFallTarget(TWeakObjectPtr<ALeeClimbCheckpoint> Target)
{
	ALeeClimbFallZone* Zone = Cast<ALeeClimbFallZone>(SelectedActor.Get());
	ALeeClimbCheckpoint* Checkpoint = Target.Get();
	if (!LeeCheckpointEditor::CanEdit(Zone) || Target.IsStale()
		|| (Checkpoint && !Checkpoints.Contains(FActorItem(Checkpoint)))
		|| LeeCheckpointEditor::GetFallTarget(*Zone) == Checkpoint)
	{
		return;
	}
	const FScopedTransaction Transaction(LOCTEXT("BindFallTargetUndo", "修改回落目标"));
	LeeCheckpointEditor::SetFallTarget(*Zone, Checkpoint);
	PlacementStatus = FText::GetEmpty();
	bRefreshActors = true;
	FallTargetButton->SetIsOpen(false);
}

/** @brief 現在のマップで配置操作が可能か確認する。 */
bool SLeeCheckpointPanel::CanEditCurrentMap() const
{
	UWorld* World = LeeCheckpointEditor::GetWorld();
	return World && GEditor && !GEditor->PlayWorld && World->GetCurrentLevel()
		&& !FLevelUtils::IsLevelLocked(World->GetCurrentLevel());
}

/** @brief 選択中のアクタが変更可能か確認する。 */
bool SLeeCheckpointPanel::CanEditSelection() const
{
	return LeeCheckpointEditor::CanEdit(SelectedActor.Get());
}

/** @brief 復帰位置の編集操作を表示できるか判定する。 */
bool SLeeCheckpointPanel::HasCheckpointSelected() const
{
	return SelectedActor.IsValid() && SelectedActor->IsA<ALeeClimbCheckpoint>();
}

/** @brief 復帰先の指定操作を表示できるか判定する。 */
bool SLeeCheckpointPanel::HasFallZoneSelected() const
{
	return SelectedActor.IsValid() && SelectedActor->IsA<ALeeClimbFallZone>();
}

#undef LOCTEXT_NAMESPACE
// 2026.12.18 李奕勋 end
