#include "SLeeStageMediaPanel.h"

#include "AssetRegistry/AssetData.h"
#include "Components/AudioComponent.h"
#include "DataTableEditorUtils.h"
#include "DetailsViewArgs.h"
#include "Editor.h"
#include "Editor/EditorEngineDelegates.h"
#include "EditorUndoClient.h"
#include "Engine/CompositeDataTable.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "IDetailsView.h"
#include "Internationalization/TextPackageNamespaceUtil.h"
#include "IStructureDetailsView.h"
#include "Lee/Actor/LeeClimbCheckpoint.h"
#include "Lee/GameFramework/LeeClimbGameMode.h"
#include "Lee/LeeCheckpointEditor.h"
#include "Modules/ModuleManager.h"
#include "PropertyCustomizationHelpers.h"
#include "PropertyEditorModule.h"
#include "ScopedTransaction.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundCue.h"
#include "Sound/SoundWave.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace LeeStageMedia
{
FText Text(const FString& String)
{
	return FText::FromString(String);
}

TSharedRef<SWidget> Label(const FString& String)
{
	return SNew(STextBlock).Text(Text(String)).AutoWrapText(true);
}

TSharedRef<SWidget> Action(const FString& Caption, TFunction<void()> Execute, bool bEnabled = true)
{
	return SNew(SButton).Text(Text(Caption)).IsEnabled(bEnabled)
		.OnClicked_Lambda([Execute = MoveTemp(Execute)]()
		{
			Execute();
			return FReply::Handled();
		});
}

void AddButton(const TSharedRef<SHorizontalBox>& Bar, TSharedRef<SWidget> Button)
{
	Bar->AddSlot().AutoWidth().Padding(2)[Button];
}

UWorld* EditorWorld()
{
	return GEditor && !GEditor->PlayWorld ? GEditor->GetEditorWorldContext().World() : nullptr;
}

const ALeeClimbGameMode* ModeFor(UWorld* World)
{
	return World ? Cast<ALeeClimbGameMode>(LeeCheckpointEditor::GetGameMode(*World)) : nullptr;
}

/** @brief 編集対象の差し替え、Undo とページ所有の試聴をまとめて扱う。 */
class SMediaPage : public SCompoundWidget, public FSelfRegisteringEditorUndoClient
{
protected:
	TSharedPtr<SBox> Body;
	TWeakObjectPtr<UWorld> World;
	TWeakObjectPtr<UObject> Asset;
	TWeakObjectPtr<UAudioComponent> Preview;
	bool bRefresh = true;

	virtual UObject* Resolve(const ALeeClimbGameMode* Mode) const = 0;
	virtual TSharedRef<SWidget> Build() = 0;
	virtual void ResetSelection() {}
	virtual void EndPreview() {}

	bool HasCurrentAsset() const
	{
		UWorld* Current = EditorWorld();
		return Current && World.Get() == Current && Asset.IsValid() && Asset.Get() == Resolve(ModeFor(Current));
	}

	void Stop()
	{
		if (UAudioComponent* Component = Preview.Get())
		{
			Component->Stop();
		}
		Preview.Reset();
		EndPreview();
	}

	void Play(USoundBase* Sound)
	{
		Stop();
		if (Sound && HasCurrentAsset())
		{
			Preview = GEditor->PlayPreviewSound(Sound);
		}
	}

	void Initialize()
	{
		ChildSlot[SAssignNew(Body, SBox).Padding(6)];
		FEditorDelegates::MapChange.AddSP(this, &SMediaPage::OnMapChange);
		UE::Editor::PIE::OnPreBegin.AddSP(this, &SMediaPage::OnPlay);
		Refresh();
	}

	void Refresh()
	{
		UWorld* Current = EditorWorld();
		const ALeeClimbGameMode* Mode = ModeFor(Current);
		UObject* Next = Resolve(Mode);
		if (World.Get() != Current || Asset.Get() != Next)
		{
			Stop();
			ResetSelection();
		}
		World = Current;
		Asset = Next;
		bRefresh = false;
		Body->SetContent(SNullWidget::NullWidget);
		TSharedRef<SVerticalBox> Page = SNew(SVerticalBox);
		if (Current)
		{
			Page->AddSlot().AutoHeight().Padding(2)[Label(FString(TEXT("关卡　")) + Current->GetPackage()->GetName())];
		}
		if (Mode && Next)
		{
			Page->AddSlot().AutoHeight().Padding(2)[Label(FString(TEXT("编辑资产　")) + Next->GetPathName())];
			Page->AddSlot().FillHeight(1)[Build()];
		}
		else
		{
			FString Message;
			if (!Current)
				Message = TEXT("请结束运行并打开要编辑的关卡。");
			else if (!Mode)
				Message = TEXT("请在当前关卡的世界设置中选择继承 LeeClimbGameMode 的游戏模式。");
			else
				Message = FString(TEXT("当前游戏模式缺少本页所需的数据资产。请检查类默认值：")) + Mode->GetClass()->GetPathName();
			Page->AddSlot().AutoHeight().Padding(2)[Label(Message)];
		}
		Body->SetContent(Page);
	}

	void OnMapChange(uint32 Flags)
	{
		if (Flags & (MapChangeEventFlags::NewMap | MapChangeEventFlags::WorldTornDown))
		{
			Stop();
			bRefresh = true;
		}
	}

	void OnPlay(bool) { Stop(); }
	void PostUndo(bool bSuccess) override { bRefresh |= bSuccess; }
	void PostRedo(bool bSuccess) override { bRefresh |= bSuccess; }

public:
	virtual ~SMediaPage() override
	{
		FEditorDelegates::MapChange.RemoveAll(this);
		UE::Editor::PIE::OnPreBegin.RemoveAll(this);
		Stop();
	}

	virtual void Tick(const FGeometry& Geometry, double Time, float Delta) override
	{
		SCompoundWidget::Tick(Geometry, Time, Delta);
		UWorld* Current = EditorWorld();
		if (bRefresh || World.Get() != Current || Asset.Get() != Resolve(ModeFor(Current)))
		{
			Refresh();
		}
	}
};

const TCHAR* TriggerName(ELeeNarrativeTriggerType Trigger)
{
	switch (Trigger)
	{
	case ELeeNarrativeTriggerType::StageStart: return TEXT("关卡开始");
	case ELeeNarrativeTriggerType::CheckpointFirstReach: return TEXT("首次到达检查点");
	case ELeeNarrativeTriggerType::CheckpointRevisit: return TEXT("再次到达检查点");
	case ELeeNarrativeTriggerType::FallRespawnSameCheckpoint: return TEXT("回到当前检查点");
	case ELeeNarrativeTriggerType::FallRollbackLowerCheckpoint: return TEXT("回落到低段检查点");
	case ELeeNarrativeTriggerType::FallCountMilestone: return TEXT("坠落次数里程碑");
	case ELeeNarrativeTriggerType::HardFallRecovered: return TEXT("重摔后恢复");
	case ELeeNarrativeTriggerType::StageClear: return TEXT("关卡通关");
	case ELeeNarrativeTriggerType::CustomTag: return TEXT("场景提示");
	default: return TEXT("未知事件");
	}
}

const FLeeVoiceSubtitleRow* FindLine(const UDataTable& Table, FName Name)
{
	return Table.FindRow<FLeeVoiceSubtitleRow>(Name, TEXT("LeeStageMedia"), false);
}

/** @brief 空白の字幕を飛ばし、一覧用に最初の本文を一行で返す。 */
FText SubtitleExcerpt(const FLeeVoiceSubtitleRow& Line)
{
	for (const FLeeSubtitleSegment& Segment : Line.Subtitles)
	{
		FString Body = Segment.SubtitleText.ToString().TrimStartAndEnd();
		if (!Body.IsEmpty())
		{
			Body.ReplaceInline(TEXT("\r\n"), TEXT(" "));
			Body.ReplaceInline(TEXT("\r"), TEXT(" "));
			Body.ReplaceInline(TEXT("\n"), TEXT(" "));
			return Text(Body);
		}
	}
	return Text(TEXT("暂无字幕"));
}

TArray<FName> SortedLines(const UDataTable& Table)
{
	TArray<FName> Names = Table.GetRowNames();
	Names.Sort([&Table](FName A, FName B)
	{
		const FLeeVoiceSubtitleRow& Left = *FindLine(Table, A);
		const FLeeVoiceSubtitleRow& Right = *FindLine(Table, B);
		if (Left.TriggerType != Right.TriggerType) return Left.TriggerType < Right.TriggerType;
		if (Left.TargetId != Right.TargetId) return Left.TargetId.LexicalLess(Right.TargetId);
		const bool bLeftOrdered = Left.PlaybackOrder >= 0;
		const bool bRightOrdered = Right.PlaybackOrder >= 0;
		if (bLeftOrdered != bRightOrdered) return bLeftOrdered;
		if (bLeftOrdered && Left.PlaybackOrder != Right.PlaybackOrder) return Left.PlaybackOrder < Right.PlaybackOrder;
		return A.LexicalLess(B);
	});
	return Names;
}

using ETableChange = FDataTableEditorUtils::EDataTableChangeInfo;

/** @brief テーブルを一つのトランザクションで変更し、標準エディタにも通知する。 */
void ChangeTable(UDataTable& Table, const TCHAR* Caption, ETableChange Kind, TFunctionRef<void()> Change)
{
	const FScopedTransaction Transaction(Text(Caption));
	FDataTableEditorUtils::BroadcastPreChange(&Table, Kind);
	Table.SetFlags(RF_Transactional);
	Table.Modify();
	Change();
	FDataTableEditorUtils::BroadcastPostChange(&Table, Kind);
}

class SNarrativePage final : public SMediaPage
{
public:
	SLATE_BEGIN_ARGS(SNarrativePage) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&)
	{
		FDetailsViewArgs Args;
		Args.bHideSelectionTip = true;
		Args.bShowOptions = false;
		Args.NameAreaSettings = FDetailsViewArgs::HideNameArea;
		FStructureDetailsViewArgs StructureArgs;
		StructureArgs.bShowObjects = true;
		auto& Module = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
		Details = Module.CreateStructureDetailView(Args, StructureArgs, nullptr);
		Details->GetOnFinishedChangingPropertiesDelegate().AddSP(this, &SNarrativePage::Commit);
		Initialize();
	}

	~SNarrativePage() override
	{
		if (UDataTable* Table = Observed.Get())
		{
			Table->OnDataTableChanged().RemoveAll(this);
		}
	}

private:
	FName Selected;
	FName DraftName;
	TSharedPtr<IStructureDetailsView> Details;
	TSharedPtr<FStructOnScope> Draft;
	TWeakObjectPtr<UDataTable> Observed;
	TWeakPtr<STextBlock> SelectedExcerpt;
	bool bUpdatingDetails = false;
	bool bCommittingSubtitle = false;
	bool bFocusNewSubtitle = false;
	float LinesOffset = 0;
	double PreviewStart = 0;
	TArray<FLeeSubtitleSegment> PreviewSegments;

	UObject* Resolve(const ALeeClimbGameMode* Mode) const override { return Mode ? Mode->GetNarrativeTable() : nullptr; }
	void EndPreview() override { PreviewSegments.Reset(); }
	void ResetSelection() override
	{
		Selected = NAME_None;
		LinesOffset = 0;
		DraftName = NAME_None;
		Draft.Reset();
		SelectedExcerpt.Reset();
		bFocusNewSubtitle = false;
		Details->SetStructureData(nullptr);
		if (UDataTable* Old = Observed.Get()) Old->OnDataTableChanged().RemoveAll(this);
		Observed.Reset();
	}

	UDataTable* CurrentTable() const
	{
		UDataTable* Table = Cast<UDataTable>(Asset.Get());
		return HasCurrentAsset() && Table && !Table->IsA<UCompositeDataTable>() && Table->GetRowStruct() &&
			Table->GetRowStruct()->IsChildOf(FLeeVoiceSubtitleRow::StaticStruct()) ? Table : nullptr;
	}

	// 2026.12.11 李奕勋 startーーーーーーーーーーーーーーーーーーーーーーーーーーー
	// void OnTableChanged() { bRefresh = true; }
	void OnTableChanged() { bRefresh |= !bCommittingSubtitle; }
	// 2026.12.11 李奕勋 endーーーーーーーーーーーーーーーーーーーーーーーーーーーー

	void SetDraft(const UDataTable& Table, const FLeeVoiceSubtitleRow* Line)
	{
		if (Draft && Line && DraftName == Selected && Draft->GetStruct() == Table.GetRowStruct() &&
			Table.GetRowStruct()->CompareScriptStruct(Draft->GetStructMemory(), Line, 0))
		{
			return;
		}
		TGuardValue<bool> Guard(bUpdatingDetails, true);
		Draft.Reset();
		DraftName = Selected;
		if (Line)
		{
			Draft = MakeShared<FStructOnScope>(Table.GetRowStruct());
			Draft->SetPackage(Table.GetOutermost());
			Table.GetRowStruct()->CopyScriptStruct(Draft->GetStructMemory(), Line);
		}
		Details->SetStructureData(Draft);
	}

	void Commit(const FPropertyChangedEvent&)
	{
		UDataTable* Table = CurrentTable();
		if (bUpdatingDetails || !Table || !Draft || DraftName != Selected || Draft->GetStruct() != Table->GetRowStruct()) return;
		uint8* const* Entry = Table->GetRowMap().Find(Selected);
		if (!Entry) return;
		uint8* Live = *Entry;
		uint8* Edited = Draft->GetStructMemory();
		auto* EditedLine = reinterpret_cast<FLeeVoiceSubtitleRow*>(Edited);
		EditedLine->PlaybackOrder = FMath::Max<int32>(INDEX_NONE, EditedLine->PlaybackOrder);
		if (Table->GetRowStruct()->CompareScriptStruct(Live, Edited, 0)) return;
		ChangeTable(*Table, TEXT("编辑台词"), ETableChange::RowData, [&]
		{
			Table->GetRowStruct()->CopyScriptStruct(Live, Edited);
		});
	}

	void Select(FName Name)
	{
		if (Selected == Name) return;
		Stop();
		Selected = Name;
		bRefresh = true;
	}

	void AddLine()
	{
		UDataTable* Table = CurrentTable();
		if (!Table) return;
		FName Name;
		for (int32 Index = 1; ; ++Index)
		{
			Name = FName(*FString::Printf(TEXT("Line_%03d"), Index));
			if (!Table->GetRowMap().Contains(Name)) break;
		}
		FStructOnScope NewData(Table->GetRowStruct());
		auto* NewLine = reinterpret_cast<FLeeVoiceSubtitleRow*>(NewData.GetStructMemory());
		if (const FLeeVoiceSubtitleRow* Source = FindLine(*Table, Selected))
		{
			NewLine->TriggerType = Source->TriggerType;
			NewLine->TargetId = Source->TargetId;
		}
		ChangeTable(*Table, TEXT("新增台词"), ETableChange::RowList, [&]
		{
			Table->AddRow(Name, NewData.GetStructMemory(), Table->GetRowStruct());
		});
		Select(Name);
		bFocusNewSubtitle = true;
	}

	/** @brief 編集中の行と字幕を確認し、本文だけを Undo 可能な変更として記録する。 */
	void CommitSubtitle(const FText& Value, ETextCommit::Type CommitType, int32 Index,
		TWeakPtr<FStructOnScope> BoundDraft)
	{
		UDataTable* Table = CurrentTable();
		if (CommitType == ETextCommit::OnCleared || bRefresh || !Table || !Draft || BoundDraft.Pin() != Draft)
		{
			return;
		}
		FLeeVoiceSubtitleRow* Line = Table->FindRow<FLeeVoiceSubtitleRow>(Selected, TEXT("LeeStageMedia"), false);
		if (!Line || (!Line->Subtitles.IsValidIndex(Index) && !(Index == 0 && Line->Subtitles.IsEmpty())))
		{
			return;
		}
		const bool bAddFirstSegment = Line->Subtitles.IsEmpty();
		const FText Previous = bAddFirstSegment ? FText::GetEmpty() : Line->Subtitles[Index].SubtitleText;
		const FString* PreviousSource = FTextInspector::GetSourceString(Previous);
		const FString Source = Value.ToString();
		if (Previous.IsFromStringTable() || Source == (PreviousSource ? *PreviousSource : Previous.ToString()))
		{
			return;
		}

		TGuardValue<bool> Guard(bCommittingSubtitle, true);
		ChangeTable(*Table, TEXT("编辑字幕正文"), ETableChange::RowData, [&]
		{
			auto& DraftSubtitles = reinterpret_cast<FLeeVoiceSubtitleRow*>(Draft->GetStructMemory())->Subtitles;
			if (bAddFirstSegment)
			{
				Line->Subtitles.AddDefaulted();
				DraftSubtitles.AddDefaulted();
			}
			FText& Subtitle = Line->Subtitles[Index].SubtitleText;
			if (Previous.IsCultureInvariant() || Source.IsEmpty())
			{
				Subtitle = Source.IsEmpty() ? FText::GetEmpty() : FText::AsCultureInvariant(Source);
			}
			else
			{
				FString Namespace;
				FString Key;
				TextNamespaceUtil::GetTextIdForEdit(Table->GetOutermost(), TextNamespaceUtil::ETextEditAction::SourceString,
					PreviousSource ? *PreviousSource : FString(), FTextInspector::GetNamespace(Previous).Get(FString()),
					FTextInspector::GetKey(Previous).Get(FString()), Namespace, Key);
				Subtitle = FText::ChangeKey(Namespace, Key, Value);
			}
			DraftSubtitles[Index].SubtitleText = Subtitle;
		});
		if (bAddFirstSegment)
		{
			Details->GetDetailsView()->RequestForceRefresh();
		}
		if (const TSharedPtr<STextBlock> Excerpt = SelectedExcerpt.Pin())
		{
			Excerpt->SetText(SubtitleExcerpt(*Line));
		}
	}

	TSharedRef<SWidget> BuildSubtitleEditors(const FLeeVoiceSubtitleRow& Line)
	{
		const TSharedRef<SScrollBox> Inputs = SNew(SScrollBox);
		const TWeakPtr<FStructOnScope> BoundDraft = Draft;
		for (int32 Index = 0; Index < FMath::Max(1, Line.Subtitles.Num()); ++Index)
		{
			const FText Subtitle = Line.Subtitles.IsEmpty() ? FText::GetEmpty() : Line.Subtitles[Index].SubtitleText;
			const bool bFromStringTable = Subtitle.IsFromStringTable();
			const FString* Source = FTextInspector::GetSourceString(Subtitle);
			const TSharedRef<SMultiLineEditableTextBox> Input = SNew(SMultiLineEditableTextBox)
				.Text(!bFromStringTable && Source ? Text(*Source) : Subtitle)
				.HintText(Text(TEXT("输入字幕正文")))
				.IsReadOnly(bFromStringTable)
				.AutoWrapText(true)
				.ModiferKeyForNewLine(EModifierKey::Shift)
				.RevertTextOnEscape(true)
				.OnTextCommitted(this, &SNarrativePage::CommitSubtitle, Index, BoundDraft);
			Inputs->AddSlot().Padding(0, 0, 4, 3)
			[
				Label(FString::Printf(TEXT("字幕 %d"), Index + 1))
			];
			Inputs->AddSlot().Padding(0, 0, 4, 6)[SNew(SBox).MinDesiredHeight(42)[Input]];
			if (Index == 0 && bFocusNewSubtitle)
			{
				bFocusNewSubtitle = false;
				RegisterActiveTimer(0.0f, FWidgetActiveTimerDelegate::CreateLambda(
					[WeakInput = TWeakPtr<SMultiLineEditableTextBox>(Input)](double, float)
					{
						if (const TSharedPtr<SMultiLineEditableTextBox> Field = WeakInput.Pin())
						{
							FSlateApplication::Get().SetKeyboardFocus(Field, EFocusCause::SetDirectly);
						}
						return EActiveTimerReturnType::Stop;
					}));
			}
		}
		return Inputs;
	}

	void RemoveLine()
	{
		UDataTable* Table = CurrentTable();
		if (!Table || !FindLine(*Table, Selected)) return;
		ChangeTable(*Table, TEXT("移除台词"), ETableChange::RowList, [&]
		{
			Table->RemoveRow(Selected);
		});
		Select(NAME_None);
	}

	void MoveLine(int32 Direction)
	{
		UDataTable* Table = CurrentTable();
		const FLeeVoiceSubtitleRow* Line = Table ? FindLine(*Table, Selected) : nullptr;
		if (!Line) return;
		TArray<FName> Group = SortedLines(*Table);
		Group.RemoveAll([&](FName Name)
		{
			const FLeeVoiceSubtitleRow* Other = FindLine(*Table, Name);
			return Other->TriggerType != Line->TriggerType || Other->TargetId != Line->TargetId;
		});
		int32 Index = Group.IndexOfByKey(Selected);
		if (!Group.IsValidIndex(Index + Direction)) return;
		Group.Swap(Index, Index + Direction);
		ChangeTable(*Table, TEXT("调整组内台词顺序"), ETableChange::RowData, [&]
		{
			for (int32 Order = 0; Order < Group.Num(); ++Order)
			{
				Table->FindRow<FLeeVoiceSubtitleRow>(Group[Order], TEXT("LeeStageMedia"))->PlaybackOrder = Order;
			}
		});
	}

	void PreviewLine()
	{
		const UDataTable* Table = CurrentTable();
		if (const FLeeVoiceSubtitleRow* Line = Table ? FindLine(*Table, Selected) : nullptr)
		{
			Play(Line->VoiceSound);
			PreviewSegments = Line->Subtitles;
			PreviewStart = FPlatformTime::Seconds();
		}
	}

	FText PreviewText() const
	{
		double Elapsed = FPlatformTime::Seconds() - PreviewStart;
		for (const FLeeSubtitleSegment& Segment : PreviewSegments)
		{
			Elapsed -= FMath::Max(0.1f, Segment.DurationSeconds);
			if (Elapsed < 0)
				return Segment.SpeakerName.IsEmpty() ? Segment.SubtitleText :
					FText::Format(FText::FromString(TEXT("{0}　{1}")), Segment.SpeakerName, Segment.SubtitleText);
		}
		return FText::GetEmpty();
	}

	TSharedRef<SWidget> Build() override;
};

TSharedRef<SWidget> SNarrativePage::Build()
{
	UDataTable* Table = CurrentTable();
	if (!Table)
	{
		if (Asset.Get() && Asset->IsA<UCompositeDataTable>())
		{
			return Label(TEXT("请通过游戏模式关联可直接编辑的叙事表。复合叙事表由它的源数据表生成。"));
		}
		return Label(TEXT("当前叙事表的行类型与台词面板不兼容。"));
	}

	if (Observed.Get() != Table)
	{
		Observed = Table;
		Table->OnDataTableChanged().AddSP(this, &SNarrativePage::OnTableChanged);
	}

	const FLeeVoiceSubtitleRow* SelectedLine = FindLine(*Table, Selected);
	if (!SelectedLine)
	{
		Selected = NAME_None;
	}
	SetDraft(*Table, SelectedLine);
	SelectedExcerpt.Reset();

	const TSharedRef<SScrollBox> List = SNew(SScrollBox)
		.OnUserScrolled_Lambda([this](float Offset) { LinesOffset = Offset; });
	List->SetScrollOffset(LinesOffset);
	const TArray<FName> Names = SortedLines(*Table);
	const FLeeVoiceSubtitleRow* Previous = nullptr;
	int32 SelectedIndex = INDEX_NONE;
	for (int32 Index = 0; Index < Names.Num(); ++Index)
	{
		const FName Name = Names[Index];
		const FLeeVoiceSubtitleRow* Line = FindLine(*Table, Name);
		if (!Previous || Previous->TriggerType != Line->TriggerType || Previous->TargetId != Line->TargetId)
		{
			const FString Target = Line->TargetId.IsNone() ? TEXT("通用") : Line->TargetId.ToString();
			List->AddSlot().Padding(3, 8, 3, 2)
			[
				Label(FString::Printf(TEXT("%s · %s"), TriggerName(Line->TriggerType), *Target))
			];
		}
		Previous = Line;
		const bool bSelected = Name == Selected;
		if (bSelected)
		{
			SelectedIndex = Index;
		}
		const FString Order = Line->PlaybackOrder >= 0
			? FString::FromInt(Line->PlaybackOrder) : TEXT("未设顺序");
		const FString Caption = FString::Printf(TEXT("%s%s　%s"),
			bSelected ? TEXT("已选　") : TEXT(""), *Name.ToString(), *Order);
		// 2026.12.11 李奕勋 startーーーーーーーーーーーーーーーーーーーーーーーーーーー
		// List->AddSlot().Padding(12, 1, 3, 1)[Action(Caption, [this, Name] { Select(Name); }, !bSelected)];
		const TSharedRef<STextBlock> Excerpt = SNew(STextBlock)
			.Text(SubtitleExcerpt(*Line)).OverflowPolicy(ETextOverflowPolicy::Ellipsis);
		const TSharedRef<SButton> Row = SNew(SButton)
			.OnClicked_Lambda([this, Name]
			{
				Select(Name);
				return FReply::Handled();
			})
			[
				SNew(SVerticalBox).Clipping(EWidgetClipping::ClipToBounds)
				+ SVerticalBox::Slot().AutoHeight()[Label(Caption)]
				+ SVerticalBox::Slot().AutoHeight()[Excerpt]
			];
		List->AddSlot().Padding(12, 1, 3, 1)[Row];
		if (bSelected)
		{
			SelectedExcerpt = Excerpt;
			if (bFocusNewSubtitle)
			{
				List->ScrollDescendantIntoView(Row);
			}
		}
		// 2026.12.11 李奕勋 endーーーーーーーーーーーーーーーーーーーーーーーーーーーー
	}

	if (Names.IsEmpty())
	{
		List->AddSlot().Padding(3)[Label(TEXT("叙事表为空。"))];
	}

	const auto CanMove = [&](int32 Direction)
	{
		const int32 NeighborIndex = SelectedIndex + Direction;
		if (!SelectedLine || !Names.IsValidIndex(NeighborIndex))
		{
			return false;
		}
		const FLeeVoiceSubtitleRow* Neighbor = FindLine(*Table, Names[NeighborIndex]);
		return Neighbor->TriggerType == SelectedLine->TriggerType && Neighbor->TargetId == SelectedLine->TargetId;
	};

	const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
	const TSharedRef<SHorizontalBox> LineActions = SNew(SHorizontalBox);
	AddButton(LineActions, Action(TEXT("新增"), [this] { AddLine(); }));
	AddButton(LineActions, Action(TEXT("移除"), [this] { RemoveLine(); }, SelectedLine != nullptr));
	AddButton(LineActions, Action(TEXT("上移"), [this] { MoveLine(-1); }, CanMove(-1)));
	AddButton(LineActions, Action(TEXT("下移"), [this] { MoveLine(1); }, CanMove(1)));
	Lines->AddSlot().AutoHeight()[LineActions];
	Lines->AddSlot().AutoHeight().Padding(3)[Label(TEXT("在同一事件和目标内调整台词顺序。"))];
	Lines->AddSlot().FillHeight(1)[List];

	const TSharedRef<SVerticalBox> Editor = SNew(SVerticalBox);
	if (SelectedLine)
	{
		const TSharedRef<SHorizontalBox> PreviewActions = SNew(SHorizontalBox);
		AddButton(PreviewActions, Action(TEXT("试听台词"), [this] { PreviewLine(); },
			SelectedLine->VoiceSound || !SelectedLine->Subtitles.IsEmpty()));
		AddButton(PreviewActions, Action(TEXT("停止"), [this] { Stop(); }));
		Editor->AddSlot().AutoHeight()[PreviewActions];
		Editor->AddSlot().AutoHeight().Padding(3)
		[
			SNew(STextBlock).Text(this, &SNarrativePage::PreviewText).AutoWrapText(true)
		];
		Editor->AddSlot().AutoHeight().Padding(3)
		[
			// 2026.12.11 李奕勋 startーーーーーーーーーーーーーーーーーーーーーーーーーーー
			// Label(TEXT("在 Subtitles 中添加或移除字幕段。拖动数组项调整字幕顺序，每段可设置显示时长。"))
			Label(TEXT("Enter 确认，Shift+Enter 换行。字幕段的增减、排序和时长在下方详情设置。"))
			// 2026.12.11 李奕勋 endーーーーーーーーーーーーーーーーーーーーーーーーーーーー
		];
		// 2026.12.11 李奕勋 startーーーーーーーーーーーーーーーーーーーーーーーーーーー
		// Editor->AddSlot().FillHeight(1).Padding(3)[Details->GetWidget().ToSharedRef()];
		Editor->AddSlot().FillHeight(1).Padding(3)
		[
			SNew(SSplitter).Orientation(Orient_Vertical)
			+ SSplitter::Slot().Value(0.52f)[BuildSubtitleEditors(*SelectedLine)]
			+ SSplitter::Slot().Value(0.48f)[Details->GetWidget().ToSharedRef()]
		];
		// 2026.12.11 李奕勋 endーーーーーーーーーーーーーーーーーーーーーーーーーーーー
	}
	else
	{
		Editor->AddSlot().AutoHeight().Padding(3)[Label(TEXT("选择左侧台词以编辑字幕和配音。"))];
	}

	return SNew(SSplitter)
		+ SSplitter::Slot().Value(0.42f)[Lines]
		+ SSplitter::Slot().Value(0.58f)[Editor];
}

/** @brief プロパティの変更を Undo と標準エディタに通知する。 */
void ChangeProperty(UObject& Object, FProperty& Property, const TCHAR* Caption,
	EPropertyChangeType::Type ChangeType, TFunctionRef<void()> Change)
{
	const FScopedTransaction Transaction(Text(Caption));
	Object.SetFlags(RF_Transactional);
	Object.Modify();
	Object.PreEditChange(&Property);
	Change();
	FPropertyChangedEvent Event(&Property, ChangeType);
	Object.PostEditChangeProperty(Event);
}

bool CanAddToLibrary(const USoundBase* Sound)
{
	return Sound && (Sound->IsA<USoundWave>() || Sound->IsA<USoundCue>());
}

class SMusicPage final : public SMediaPage
{
public:
	SLATE_BEGIN_ARGS(SMusicPage) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&)
	{
		FCoreUObjectDelegates::OnObjectPropertyChanged.AddSP(this, &SMusicPage::OnPropertyChanged);
		GEditor->OnLevelActorListChanged().AddSP(this, &SMusicPage::OnActorListChanged);
		GEditor->OnLevelActorAdded().AddSP(this, &SMusicPage::OnActorChanged);
		GEditor->OnLevelActorDeleted().AddSP(this, &SMusicPage::OnActorChanged);
		Initialize();
	}

	~SMusicPage() override
	{
		if (GEditor)
		{
			GEditor->OnLevelActorListChanged().RemoveAll(this);
			GEditor->OnLevelActorAdded().RemoveAll(this);
			GEditor->OnLevelActorDeleted().RemoveAll(this);
		}
		FCoreUObjectDelegates::OnObjectPropertyChanged.RemoveAll(this);
	}

private:
	enum class ESlot
	{
		StageStart,
		Checkpoint,
		StageClear
	};

	TWeakObjectPtr<USoundBase> SelectedSound;
	TWeakPtr<SComboButton> AddTrackButton;
	float TracksOffset = 0;
	float SlotsOffset = 0;

	UObject* Resolve(const ALeeClimbGameMode* Mode) const override { return Mode ? Mode->GetStageAudioConfig() : nullptr; }
	void ResetSelection() override
	{
		SelectedSound.Reset();
		TracksOffset = 0;
		SlotsOffset = 0;
	}

	ULeeStageAudioConfig* CurrentConfig() const
	{
		return HasCurrentAsset() ? Cast<ULeeStageAudioConfig>(Asset.Get()) : nullptr;
	}

	void OnPropertyChanged(UObject* Object, FPropertyChangedEvent&)
	{
		const ALeeClimbCheckpoint* Checkpoint = Cast<ALeeClimbCheckpoint>(Object);
		if (Object == Asset.Get() || (Checkpoint && Checkpoint->GetWorld() == World.Get()))
		{
			bRefresh = true;
		}
	}

	void OnActorListChanged() { bRefresh = true; }

	void OnActorChanged(AActor* Actor)
	{
		if (Actor && Actor->IsA<ALeeClimbCheckpoint>() && Actor->GetWorld() == World.Get())
		{
			bRefresh = true;
		}
	}

	void ClosePicker()
	{
		if (const TSharedPtr<SComboButton> Button = AddTrackButton.Pin())
		{
			Button->SetIsOpen(false);
		}
	}

	void AddPickedTrack(const FAssetData& Data)
	{
		if (HasCurrentAsset())
		{
			AddTrack(Cast<USoundBase>(Data.GetAsset()));
		}
	}

	TSharedRef<SWidget> CreatePicker()
	{
		const TArray<const UClass*> AllowedClasses{USoundWave::StaticClass(), USoundCue::StaticClass()};
		return PropertyCustomizationHelpers::MakeAssetPickerWithMenu(FAssetData(), false, AllowedClasses,
			TArray<UFactory*>(), FOnShouldFilterAsset(),
			FOnAssetSelected::CreateSP(this, &SMusicPage::AddPickedTrack),
			FSimpleDelegate::CreateSP(this, &SMusicPage::ClosePicker));
	}

	void SelectSound(USoundBase* Sound)
	{
		if (SelectedSound.Get() != Sound)
		{
			Stop();
			SelectedSound = Sound;
			bRefresh = true;
		}
	}

	void AddTrack(USoundBase* Sound)
	{
		ULeeStageAudioConfig* Config = CurrentConfig();
		if (!Config || !CanAddToLibrary(Sound))
		{
			return;
		}
		if (!Config->MusicLibrary.Contains(Sound))
		{
			FArrayProperty* Property = FindFieldChecked<FArrayProperty>(ULeeStageAudioConfig::StaticClass(),
				GET_MEMBER_NAME_CHECKED(ULeeStageAudioConfig, MusicLibrary));
			ChangeProperty(*Config, *Property, TEXT("将曲目加入曲库"), EPropertyChangeType::ArrayAdd,
				[&] { Config->MusicLibrary.Add(Sound); });
		}
		SelectSound(Sound);
	}

	void RemoveTrack()
	{
		ULeeStageAudioConfig* Config = CurrentConfig();
		USoundBase* Sound = SelectedSound.Get();
		if (!Config || !Sound || !Config->MusicLibrary.Contains(Sound))
		{
			return;
		}
		FArrayProperty* Property = FindFieldChecked<FArrayProperty>(ULeeStageAudioConfig::StaticClass(),
			GET_MEMBER_NAME_CHECKED(ULeeStageAudioConfig, MusicLibrary));
		ChangeProperty(*Config, *Property, TEXT("将曲目移出曲库"), EPropertyChangeType::ArrayRemove,
			[&] { Config->MusicLibrary.Remove(Sound); });
		SelectSound(nullptr);
	}

	void SetSlot(ESlot Slot, ALeeClimbCheckpoint* Checkpoint, bool bClear)
	{
		ULeeStageAudioConfig* Config = CurrentConfig();
		USoundBase* Sound = bClear ? nullptr : SelectedSound.Get();
		if (!Config || (!bClear && (!Sound || !Config->MusicLibrary.Contains(Sound))))
		{
			return;
		}

		UObject* Owner = Config;
		FName PropertyName;
		USoundBase* Existing = nullptr;
		switch (Slot)
		{
		case ESlot::StageStart:
			PropertyName = GET_MEMBER_NAME_CHECKED(ULeeStageAudioConfig, DefaultStageBgm);
			Existing = Config->DefaultStageBgm.Get();
			break;
		case ESlot::Checkpoint:
			if (!LeeCheckpointEditor::CanEdit(Checkpoint))
			{
				return;
			}
			Owner = Checkpoint;
			PropertyName = TEXT("CheckpointBgmOverride");
			Existing = Checkpoint->GetCheckpointBgmOverride();
			break;
		case ESlot::StageClear:
			PropertyName = GET_MEMBER_NAME_CHECKED(ULeeStageAudioConfig, StageClearBgm);
			Existing = Config->StageClearBgm.Get();
			break;
		}

		if (Existing != Sound)
		{
			FObjectProperty* Property = FindFieldChecked<FObjectProperty>(Owner->GetClass(), PropertyName);
			ChangeProperty(*Owner, *Property, bClear ? TEXT("清除流程配乐") : TEXT("分配流程配乐"),
				EPropertyChangeType::ValueSet, [&] { Property->SetObjectPropertyValue_InContainer(Owner, Sound); });
			Stop();
			bRefresh = true;
		}
	}

	TSharedRef<SWidget> BuildSlot(const FString& Caption, ESlot Slot, USoundBase* Sound,
		ALeeClimbCheckpoint* Checkpoint = nullptr)
	{
		const TWeakObjectPtr<ALeeClimbCheckpoint> WeakCheckpoint(Checkpoint);
		const TWeakObjectPtr<USoundBase> WeakSound(Sound);
		const bool bCanEdit = Slot != ESlot::Checkpoint || LeeCheckpointEditor::CanEdit(Checkpoint);
		const bool bAddExisting = CanAddToLibrary(Sound) && !CurrentConfig()->MusicLibrary.Contains(Sound);
		const TSharedRef<SHorizontalBox> Actions = SNew(SHorizontalBox);
		AddButton(Actions, Action(TEXT("分配所选曲目"),
			[this, Slot, WeakCheckpoint] { SetSlot(Slot, WeakCheckpoint.Get(), false); },
			bCanEdit && SelectedSound.IsValid() && SelectedSound.Get() != Sound));
		AddButton(Actions, Action(TEXT("清除"),
			[this, Slot, WeakCheckpoint] { SetSlot(Slot, WeakCheckpoint.Get(), true); }, bCanEdit && Sound));
		AddButton(Actions, Action(TEXT("试听"), [this, WeakSound] { Play(WeakSound.Get()); }, Sound != nullptr));
		if (bAddExisting)
		{
			AddButton(Actions, Action(TEXT("加入曲库"), [this, WeakSound] { AddTrack(WeakSound.Get()); }));
		}
		const FString Track = Sound ? Sound->GetName() : TEXT("未配置");
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(2)[Label(Caption)]
			+ SVerticalBox::Slot().AutoHeight().Padding(2, 0)
			[
				SNew(STextBlock).Text(Text(Track)).AutoWrapText(true)
					.ToolTipText(Text(Sound ? Sound->GetPathName() : FString()))
			]
			+ SVerticalBox::Slot().AutoHeight()[Actions];
	}

	TSharedRef<SWidget> Build() override
	{
		ULeeStageAudioConfig* Config = CurrentConfig();
		if (!Config)
		{
			return Label(TEXT("当前音频配置无法编辑。"));
		}
		if (!Config->MusicLibrary.Contains(SelectedSound.Get()))
		{
			SelectedSound.Reset();
		}

		TSharedPtr<SComboButton> Picker;
		const TSharedRef<SHorizontalBox> LibraryActions = SNew(SHorizontalBox);
		AddButton(LibraryActions, SAssignNew(Picker, SComboButton)
			.OnGetMenuContent(this, &SMusicPage::CreatePicker)
			.ButtonContent()[Label(TEXT("添加曲目"))]);
		AddTrackButton = Picker;
		AddButton(LibraryActions, Action(TEXT("试听"), [this] { Play(SelectedSound.Get()); }, SelectedSound.IsValid()));
		AddButton(LibraryActions, Action(TEXT("停止"), [this] { Stop(); }));
		AddButton(LibraryActions, Action(TEXT("移出曲库"), [this] { RemoveTrack(); }, SelectedSound.IsValid()));

		const TSharedRef<SScrollBox> Tracks = SNew(SScrollBox)
			.OnUserScrolled_Lambda([this](float Offset) { TracksOffset = Offset; });
		Tracks->SetScrollOffset(TracksOffset);
		TSet<USoundBase*> Listed;
		for (USoundBase* Sound : Config->MusicLibrary)
		{
			if (!Sound || Listed.Contains(Sound))
			{
				continue;
			}
			Listed.Add(Sound);
			const bool bSelected = SelectedSound.Get() == Sound;
			const TWeakObjectPtr<USoundBase> WeakSound(Sound);
			Tracks->AddSlot().Padding(2)
			[
				SNew(SButton)
				.Text(Text((bSelected ? FString(TEXT("已选　")) : FString()) + Sound->GetName()))
				.ToolTipText(Text(Sound->GetPathName()))
				.IsEnabled(!bSelected)
				.OnClicked_Lambda([this, WeakSound]
				{
					SelectSound(WeakSound.Get());
					return FReply::Handled();
				})
			];
		}
		if (Listed.IsEmpty())
		{
			Tracks->AddSlot().Padding(2)[Label(TEXT("曲库为空。"))];
		}

		TArray<ALeeClimbCheckpoint*> Checkpoints;
		for (TActorIterator<ALeeClimbCheckpoint> It(World.Get()); It; ++It)
		{
			Checkpoints.Add(*It);
		}
		Checkpoints.Sort([](const ALeeClimbCheckpoint& A, const ALeeClimbCheckpoint& B)
		{
			if (A.GetCheckpointOrder() != B.GetCheckpointOrder())
			{
				return A.GetCheckpointOrder() < B.GetCheckpointOrder();
			}
			if (A.GetCheckpointId() != B.GetCheckpointId())
			{
				return A.GetCheckpointId().LexicalLess(B.GetCheckpointId());
			}
			return A.GetPathName() < B.GetPathName();
		});

		const TSharedRef<SScrollBox> Slots = SNew(SScrollBox)
			.OnUserScrolled_Lambda([this](float Offset) { SlotsOffset = Offset; });
		Slots->SetScrollOffset(SlotsOffset);
		Slots->AddSlot().Padding(3, 6)[BuildSlot(TEXT("关卡开场"), ESlot::StageStart, Config->DefaultStageBgm.Get())];
		for (ALeeClimbCheckpoint* Checkpoint : Checkpoints)
		{
			const FName Id = Checkpoint->GetCheckpointId();
			const FString Label = Id.IsNone() ? Checkpoint->GetActorLabel() : Id.ToString();
			const FString Caption = FString::Printf(TEXT("检查点 %d · %s"), Checkpoint->GetCheckpointOrder(), *Label);
			Slots->AddSlot().Padding(3, 6)
			[
				BuildSlot(Caption, ESlot::Checkpoint, Checkpoint->GetCheckpointBgmOverride(), Checkpoint)
			];
		}
		Slots->AddSlot().Padding(3, 6)[BuildSlot(TEXT("关卡通关"), ESlot::StageClear, Config->StageClearBgm.Get())];

		return SNew(SSplitter)
			+ SSplitter::Slot().Value(0.44f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[LibraryActions]
				+ SVerticalBox::Slot().AutoHeight().Padding(3)[Label(TEXT("曲库接受 Sound Wave 和 Sound Cue。播放分配在右侧流程中编辑。"))]
				+ SVerticalBox::Slot().FillHeight(1)[Tracks]
			]
			+ SSplitter::Slot().Value(0.56f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(3)[Label(TEXT("先选曲目，再将它分配到对应流程。"))]
				+ SVerticalBox::Slot().FillHeight(1)[Slots]
			];
	}
};
}

TSharedRef<SWidget> CreateLeeNarrativePanel()
{
	return SNew(LeeStageMedia::SNarrativePage);
}

TSharedRef<SWidget> CreateLeeMusicPanel()
{
	return SNew(LeeStageMedia::SMusicPage);
}
