#include "Lee/Component/LeeNarrativeComponent.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr int32 MaxPendingRows = 2;
	constexpr float MinSubtitleSeconds = 0.1f;
}

void ULeeNarrativeComponent::Configure(UDataTable* InTable, float MinIntervalSeconds)
{
	StopPlayback();
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PendingTimer);
	}

	NarrativeTable = InTable && InTable->GetRowStruct() == FLeeVoiceSubtitleRow::StaticStruct() ? InTable : nullptr;
	GlobalMinInterval = FMath::Max(0.0f, MinIntervalSeconds);
	RowHistory.Reset();
	PendingRows.Reset();
	LastRowName = NAME_None;
	LastStartTime = 0.0;
}

void ULeeNarrativeComponent::Trigger(const FLeeNarrativeEventContext& Context)
{
	const UWorld* World = GetWorld();
	if (!World || !NarrativeTable || bEndingPlay)
	{
		return;
	}

	const bool bStageClear = Context.TriggerType == ELeeNarrativeTriggerType::StageClear;
	if (bStageClear)
	{
		PendingRows.Reset();
	}

	const double Now = World->GetTimeSeconds();
	const FName RowName = SelectRow(Context, Now);
	const FLeeVoiceSubtitleRow* Row = FindRow(RowName);
	if (!Row)
	{
		return;
	}

	if (bPlayingRow)
	{
		if (Row->InterruptPolicy == ELeeVoiceInterruptPolicy::InterruptLowerPriority && Row->Priority > ActivePriority)
		{
			StopPlayback();
			StartRow(RowName, *Row, Now);
		}
		else if (Row->InterruptPolicy == ELeeVoiceInterruptPolicy::EnqueueIfBusy)
		{
			Enqueue(RowName, Row->Priority);
		}
		return;
	}

	if (bStageClear || LastRowName.IsNone() || Now - LastStartTime >= GlobalMinInterval)
	{
		StartRow(RowName, *Row, Now);
	}
	else if (Row->InterruptPolicy != ELeeVoiceInterruptPolicy::SkipIfBusy)
	{
		Enqueue(RowName, Row->Priority);
		TryStartPending();
	}
}

FName ULeeNarrativeComponent::SelectRow(const FLeeNarrativeEventContext& Context, double Now) const
{
	TArray<FName> ExactRows;
	TArray<FName> GeneralRows;
	NarrativeTable->ForeachRow<FLeeVoiceSubtitleRow>(TEXT("LeeNarrative"),
		[this, &Context, Now, &ExactRows, &GeneralRows](const FName& RowName, const FLeeVoiceSubtitleRow& Row)
		{
			if (Row.TriggerType != Context.TriggerType || Row.MinFallCount > Context.TotalFallCount || !CanPlayRow(RowName, Row, Now))
			{
				return;
			}

			if (Row.TargetId.IsNone())
			{
				GeneralRows.Add(RowName);
			}
			else if (Row.TargetId == Context.TargetId)
			{
				ExactRows.Add(RowName);
			}
		});

	TArray<FName>& Candidates = ExactRows.IsEmpty() ? GeneralRows : ExactRows;
	if (Candidates.Num() > 1)
	{
		Candidates.RemoveSingle(LastRowName);
	}
	return Candidates.IsEmpty() ? NAME_None : Candidates[FMath::RandHelper(Candidates.Num())];
}

const FLeeVoiceSubtitleRow* ULeeNarrativeComponent::FindRow(FName RowName) const
{
	return NarrativeTable && !RowName.IsNone()
		? NarrativeTable->FindRow<FLeeVoiceSubtitleRow>(RowName, TEXT("LeeNarrative"), false)
		: nullptr;
}

bool ULeeNarrativeComponent::CanPlayRow(FName RowName, const FLeeVoiceSubtitleRow& Row, double Now) const
{
	if (!Row.VoiceSound && Row.Subtitles.IsEmpty())
	{
		return false;
	}

	const FRowHistory* History = RowHistory.Find(RowName);
	return !History || ((Row.MaxTriggerCount <= 0 || History->PlayCount < Row.MaxTriggerCount)
		&& Now - History->LastStartTime >= Row.CooldownSeconds);
}

void ULeeNarrativeComponent::Enqueue(FName RowName, int32 Priority)
{
	if (PendingRows.ContainsByPredicate([RowName](const FPendingRow& Row) { return Row.Name == RowName; }))
	{
		return;
	}

	const int32 LowerPriorityIndex = PendingRows.IndexOfByPredicate(
		[Priority](const FPendingRow& Row) { return Row.Priority < Priority; });
	if (LowerPriorityIndex != INDEX_NONE)
	{
		PendingRows.Insert(FPendingRow{RowName, Priority}, LowerPriorityIndex);
	}
	else if (PendingRows.Num() < MaxPendingRows)
	{
		PendingRows.Add({RowName, Priority});
	}

	if (PendingRows.Num() > MaxPendingRows)
	{
		PendingRows.Pop(EAllowShrinking::No);
	}
}

void ULeeNarrativeComponent::TryStartPending()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FTimerManager& Timers = World->GetTimerManager();
	Timers.ClearTimer(PendingTimer);
	if (bPlayingRow || bEndingPlay || PendingRows.IsEmpty())
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	const double WaitSeconds = GlobalMinInterval - (Now - LastStartTime);
	if (WaitSeconds > 0.0)
	{
		Timers.SetTimer(PendingTimer, this, &ThisClass::TryStartPending, static_cast<float>(WaitSeconds), false);
		return;
	}

	while (!PendingRows.IsEmpty())
	{
		const FName RowName = PendingRows[0].Name;
		PendingRows.RemoveAt(0, 1, EAllowShrinking::No);
		const FLeeVoiceSubtitleRow* Row = FindRow(RowName);
		if (Row && CanPlayRow(RowName, *Row, Now))
		{
			StartRow(RowName, *Row, Now);
			return;
		}
	}
}

void ULeeNarrativeComponent::StartRow(FName RowName, const FLeeVoiceSubtitleRow& Row, double Now)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	World->GetTimerManager().ClearTimer(PendingTimer);
	FRowHistory& History = RowHistory.FindOrAdd(RowName);
	++History.PlayCount;
	History.LastStartTime = Now;
	LastRowName = RowName;
	LastStartTime = Now;
	bPlayingRow = true;
	ActivePriority = Row.Priority;
	ActiveSubtitles = Row.Subtitles;
	NextSubtitleIndex = 0;

	if (Row.VoiceSound)
	{
		VoiceComponent = UGameplayStatics::CreateSound2D(this, Row.VoiceSound, 1.0f, 1.0f, 0.0f, nullptr, false, false);
		if (VoiceComponent)
		{
			VoiceComponent->bIsUISound = false;
			VoiceComponent->bSuppressSubtitles = true;
			VoiceComponent->bStopWhenOwnerDestroyed = true;
		}
	}

	if (!ActiveSubtitles.IsEmpty())
	{
		AdvanceSubtitle();
	}

	if (UAudioComponent* NewVoice = VoiceComponent.Get())
	{
		NewVoice->Play();
		if (NewVoice->IsPlaying())
		{
			NewVoice->OnAudioPlayStateChangedNative.AddUObject(this, &ThisClass::HandleVoicePlayStateChanged);
			SetVoiceActive(true);
		}
		else
		{
			HandleVoicePlayStateChanged(NewVoice, EAudioComponentPlayState::Stopped);
		}
	}
	FinishRowIfReady();
}

void ULeeNarrativeComponent::AdvanceSubtitle()
{
	if (ActiveSubtitles.IsValidIndex(NextSubtitleIndex))
	{
		if (UWorld* World = GetWorld())
		{
			const FLeeSubtitleSegment Segment = ActiveSubtitles[NextSubtitleIndex++];
			const float Duration = FMath::Max(MinSubtitleSeconds, Segment.DurationSeconds);
			World->GetTimerManager().SetTimer(SubtitleTimer, this, &ThisClass::AdvanceSubtitle, Duration, false);
			bSubtitleVisible = true;
			OnSubtitleUpdated.Broadcast(Segment.SpeakerName, Segment.SubtitleText);
			return;
		}
	}

	if (bSubtitleVisible)
	{
		bSubtitleVisible = false;
		OnSubtitleCleared.Broadcast();
	}
	FinishRowIfReady();
}

void ULeeNarrativeComponent::HandleVoicePlayStateChanged(const UAudioComponent* ChangedVoice, EAudioComponentPlayState PlayState)
{
	if (VoiceComponent.Get() != ChangedVoice || PlayState != EAudioComponentPlayState::Stopped)
	{
		return;
	}

	UAudioComponent* FinishedVoice = VoiceComponent.Get();
	VoiceComponent = nullptr;
	FinishedVoice->OnAudioPlayStateChangedNative.RemoveAll(this);
	FinishedVoice->DestroyComponent();
	SetVoiceActive(false);
	FinishRowIfReady();
}

void ULeeNarrativeComponent::SetVoiceActive(bool bActive)
{
	if (bVoiceActive != bActive)
	{
		bVoiceActive = bActive;
		OnVoiceActiveChanged.Broadcast(bActive);
	}
}

void ULeeNarrativeComponent::FinishRowIfReady()
{
	if (bPlayingRow && !bSubtitleVisible && !VoiceComponent)
	{
		bPlayingRow = false;
		ActiveSubtitles.Reset();
		TryStartPending();
	}
}

void ULeeNarrativeComponent::StopPlayback()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(SubtitleTimer);
	}

	bPlayingRow = false;
	ActiveSubtitles.Reset();
	if (UAudioComponent* OldVoice = VoiceComponent.Get())
	{
		VoiceComponent = nullptr;
		OldVoice->OnAudioPlayStateChangedNative.RemoveAll(this);
		OldVoice->Stop();
		OldVoice->DestroyComponent();
	}
	SetVoiceActive(false);

	if (bSubtitleVisible)
	{
		bSubtitleVisible = false;
		OnSubtitleCleared.Broadcast();
	}
}

void ULeeNarrativeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bEndingPlay = true;
	OnSubtitleUpdated.Clear();
	OnSubtitleCleared.Clear();
	OnVoiceActiveChanged.Clear();
	Configure(nullptr, 0.0f);
	Super::EndPlay(EndPlayReason);
}
