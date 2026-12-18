// 2026.12.18 李奕勋 start
#include "Lee/Component/LeeNarrativeComponent.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Logging/LogMacros.h"
#include "Sound/SoundBase.h"

// 2026.12.10 李奕勋 start
DEFINE_LOG_CATEGORY_STATIC(LogLeeNarrative, Log, All);
// 2026.12.10 李奕勋 end

namespace
{
	/** @brief 再生待ちとして保持できる行数の上限。 */
	constexpr int32 MaxPendingRows = 2;
	/** @brief 字幕の送りに使用する最短表示秒数。 */
	constexpr float MinSubtitleSeconds = 0.1f;
}

/** @brief 台詞テーブルと再生間隔を切り替えて以前の再生状態を初期化する。 */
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
	// 2026.12.10 李奕勋 start
	LastStartedRowsByGroup.Reset();
	// 2026.12.10 李奕勋 end
	PendingRows.Reset();
	LastRowName = NAME_None;
	LastStartTime = 0.0;
}

/** @brief クリア時の優先処理、割り込み条件、待ち行列への登録を振り分ける。 */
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
	// 2026.12.10 李奕勋 start
	// const FName RowName = SelectRow(Context, Now);
	TOptional<FPlaybackGroup> OrderedGroup;
	const FName RowName = SelectRow(Context, Now, OrderedGroup);
	// 2026.12.10 李奕勋 end
	const FLeeVoiceSubtitleRow* Row = FindRow(RowName);
	if (!Row)
	{
		return;
	}

	// 2026.12.10 李奕勋 start
	const bool bGroupPending = OrderedGroup.IsSet() && FindLastPendingIndex(OrderedGroup.GetValue()) != INDEX_NONE;
	if (bPlayingRow)
	{
		// if (Row->InterruptPolicy == ELeeVoiceInterruptPolicy::InterruptLowerPriority && Row->Priority > ActivePriority)
		if (!bGroupPending && Row->InterruptPolicy == ELeeVoiceInterruptPolicy::InterruptLowerPriority && Row->Priority > ActivePriority)
		{
			StopPlayback();
			// StartRow(RowName, *Row, Now);
			StartRow(RowName, *Row, Now, OrderedGroup);
		}
		else if (Row->InterruptPolicy == ELeeVoiceInterruptPolicy::EnqueueIfBusy)
		{
			// Enqueue(RowName, Row->Priority);
			Enqueue(RowName, Row->Priority, OrderedGroup);
		}
		return;
	}

	// if (bStageClear || LastRowName.IsNone() || Now - LastStartTime >= GlobalMinInterval)
	if (!bGroupPending && (bStageClear || LastRowName.IsNone() || Now - LastStartTime >= GlobalMinInterval))
	{
		// StartRow(RowName, *Row, Now);
		StartRow(RowName, *Row, Now, OrderedGroup);
	}
	else if (Row->InterruptPolicy != ELeeVoiceInterruptPolicy::SkipIfBusy)
	{
		// Enqueue(RowName, Row->Priority);
		Enqueue(RowName, Row->Priority, OrderedGroup);
		TryStartPending();
	}
	// 2026.12.10 李奕勋 end
}

// 2026.12.10 李奕勋 start
// FName ULeeNarrativeComponent::SelectRow(const FLeeNarrativeEventContext& Context, double Now) const
/** @brief 対象別の候補を絞り、順序指定のあるグループでは未予約の次行を選ぶ。 */
FName ULeeNarrativeComponent::SelectRow(const FLeeNarrativeEventContext& Context, double Now,
	TOptional<FPlaybackGroup>& OutOrderedGroup) const
{
	/** @brief 順序指定の有無と行名で候補を整列するための項目。 */
	struct FSequenceRow
	{
		/** @brief テーブル内で一意な台詞の行名。 */
		FName Name;
		/** @brief 再生順。負値は順序指定なし。 */
		int32 Order;
	};

	TArray<FName> ExactRows;
	TArray<FName> GeneralRows;
	TArray<FSequenceRow> ExactGroup;
	TArray<FSequenceRow> GeneralGroup;
	NarrativeTable->ForeachRow<FLeeVoiceSubtitleRow>(TEXT("LeeNarrative"),
		// [this, &Context, Now, &ExactRows, &GeneralRows](const FName& RowName, const FLeeVoiceSubtitleRow& Row)
		[this, &Context, Now, &ExactRows, &GeneralRows, &ExactGroup, &GeneralGroup]
		(const FName& RowName, const FLeeVoiceSubtitleRow& Row)
		{
			if (Row.TriggerType == Context.TriggerType)
			{
				if (Row.TargetId.IsNone())
				{
					GeneralGroup.Add({RowName, Row.PlaybackOrder});
				}
				else if (Row.TargetId == Context.TargetId)
				{
					ExactGroup.Add({RowName, Row.PlaybackOrder});
				}
			}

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
	TArray<FSequenceRow>& GroupRows = ExactRows.IsEmpty() ? GeneralGroup : ExactGroup;
	if (!Candidates.IsEmpty() && GroupRows.ContainsByPredicate([](const FSequenceRow& Row) { return Row.Order >= 0; }))
	{
		const FPlaybackGroup Group(Context.TriggerType, ExactRows.IsEmpty() ? NAME_None : Context.TargetId);
		OutOrderedGroup = Group;
		GroupRows.Sort([](const FSequenceRow& Left, const FSequenceRow& Right)
		{
			const bool bLeftOrdered = Left.Order >= 0;
			const bool bRightOrdered = Right.Order >= 0;
			if (bLeftOrdered != bRightOrdered)
			{
				return bLeftOrdered;
			}
			if (bLeftOrdered && Left.Order != Right.Order)
			{
				return Left.Order < Right.Order;
			}
			return Left.Name.LexicalLess(Right.Name);
		});

		/** @brief 待機中の行を仮の順序として扱い、再生した行だけを履歴に確定する。 */
		const int32 LastPendingIndex = FindLastPendingIndex(Group);
		const FName* LastStarted = LastStartedRowsByGroup.Find(Group);
		/** @brief 同じグループの予約が残っていれば、再生履歴よりも最後の予約を優先して続きを探す。 */
		const FName PreviousRow = LastPendingIndex == INDEX_NONE
			? (LastStarted ? *LastStarted : NAME_None)
			: PendingRows[LastPendingIndex].Name;
		const int32 PreviousIndex = GroupRows.IndexOfByPredicate(
			[PreviousRow](const FSequenceRow& Row) { return Row.Name == PreviousRow; });
		for (int32 Offset = 1; Offset <= GroupRows.Num(); ++Offset)
		{
			const FName Candidate = GroupRows[(PreviousIndex + Offset) % GroupRows.Num()].Name;
			if (Candidates.Contains(Candidate) && !IsRowPending(Candidate))
			{
				return Candidate;
			}
		}
		return NAME_None;
	}

	if (Candidates.Num() > 1)
	{
		Candidates.RemoveSingle(LastRowName);
	}
	return Candidates.IsEmpty() ? NAME_None : Candidates[FMath::RandHelper(Candidates.Num())];
}

/** @brief 同じ行が既に再生待ちか調べる。 */
bool ULeeNarrativeComponent::IsRowPending(FName RowName) const
{
	return PendingRows.ContainsByPredicate([RowName](const FPendingRow& Row) { return Row.Name == RowName; });
}

/** @brief 同じ順序グループで最後に並んでいる行を探す。 */
int32 ULeeNarrativeComponent::FindLastPendingIndex(const FPlaybackGroup& Group) const
{
	return PendingRows.FindLastByPredicate([&Group](const FPendingRow& Row)
	{
		return Row.OrderedGroup.IsSet() && Row.OrderedGroup.GetValue() == Group;
	});
}
// 2026.12.10 李奕勋 end

/** @brief 現在の台詞テーブルから指定行を参照する。 */
const FLeeVoiceSubtitleRow* ULeeNarrativeComponent::FindRow(FName RowName) const
{
	return NarrativeTable && !RowName.IsNone()
		? NarrativeTable->FindRow<FLeeVoiceSubtitleRow>(RowName, TEXT("LeeNarrative"), false)
		: nullptr;
}

/** @brief 音声か字幕があり、回数制限と再生間隔を満たすか確認する。 */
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

// 2026.12.10 李奕勋 start
// void ULeeNarrativeComponent::Enqueue(FName RowName, int32 Priority)
/** @brief 同一グループの順番を保ちつつ優先度と空き枠に応じて予約する。 */
void ULeeNarrativeComponent::Enqueue(FName RowName, int32 Priority, const TOptional<FPlaybackGroup>& OrderedGroup)
{
	// if (PendingRows.ContainsByPredicate([RowName](const FPendingRow& Row) { return Row.Name == RowName; }))
	if (IsRowPending(RowName))
	{
		return;
	}

	const int32 LowerPriorityIndex = PendingRows.IndexOfByPredicate(
		[Priority](const FPendingRow& Row) { return Row.Priority < Priority; });
	/** @brief 優先度で仮の位置を決めた後、同じグループの先行行を追い越さない位置まで下げる。 */
	int32 InsertIndex = LowerPriorityIndex == INDEX_NONE ? PendingRows.Num() : LowerPriorityIndex;
	if (OrderedGroup.IsSet())
	{
		InsertIndex = FMath::Max(InsertIndex, FindLastPendingIndex(OrderedGroup.GetValue()) + 1);
	}
	// if (LowerPriorityIndex != INDEX_NONE)
	if (InsertIndex < PendingRows.Num())
	{
		if (PendingRows.Num() >= MaxPendingRows && PendingRows.Last().Priority >= Priority)
		{
			return;
		}
		// PendingRows.Insert(FPendingRow{RowName, Priority}, LowerPriorityIndex);
		PendingRows.Insert(FPendingRow{RowName, Priority, OrderedGroup}, InsertIndex);
	}
	else if (PendingRows.Num() < MaxPendingRows)
	{
		// PendingRows.Add({RowName, Priority});
		PendingRows.Add({RowName, Priority, OrderedGroup});
	}

	if (PendingRows.Num() > MaxPendingRows)
	{
		PendingRows.Pop(EAllowShrinking::No);
	}
}
// 2026.12.10 李奕勋 end

/** @brief 全体の再生間隔を待ち、条件を満たさなくなった予約を飛ばす。 */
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
		// 2026.12.10 李奕勋 start
		// const FName RowName = PendingRows[0].Name;
		const FPendingRow Pending = PendingRows[0];
		const FName RowName = Pending.Name;
		PendingRows.RemoveAt(0, 1, EAllowShrinking::No);
		const FLeeVoiceSubtitleRow* Row = FindRow(RowName);
		if (Row && CanPlayRow(RowName, *Row, Now))
		{
			// StartRow(RowName, *Row, Now);
			StartRow(RowName, *Row, Now, Pending.OrderedGroup);
			return;
		}
		// 2026.12.10 李奕勋 end
	}
}

// 2026.12.10 李奕勋 start
// void ULeeNarrativeComponent::StartRow(FName RowName, const FLeeVoiceSubtitleRow& Row, double Now)
/** @brief 再生履歴を確定し、音声と字幕をそれぞれ開始する。 */
void ULeeNarrativeComponent::StartRow(FName RowName, const FLeeVoiceSubtitleRow& Row, double Now,
	const TOptional<FPlaybackGroup>& OrderedGroup)
// 2026.12.10 李奕勋 end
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
	// 2026.12.10 李奕勋 start
	if (OrderedGroup.IsSet())
	{
		LastStartedRowsByGroup.Add(OrderedGroup.GetValue(), RowName);
	}
	UE_LOG(LogLeeNarrative, Log, TEXT("Started narrative row %s."), *RowName.ToString());
	// 2026.12.10 李奕勋 end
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

/** @brief 次の字幕の表示期限を設定し、末尾では表示を解除する。 */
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

/** @brief 現在の音声の停止通知だけを受け付けて音源を解放する。 */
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

/** @brief 音声の有無が変化した時だけ音量制御側に通知する。 */
void ULeeNarrativeComponent::SetVoiceActive(bool bActive)
{
	if (bVoiceActive != bActive)
	{
		bVoiceActive = bActive;
		OnVoiceActiveChanged.Broadcast(bActive);
	}
}

/** @brief 字幕と音声の両方が終了してから次の予約へ進む。 */
void ULeeNarrativeComponent::FinishRowIfReady()
{
	/** @brief 音声と字幕のどちらが先に終わっても、もう一方が残る間は行を切り替えない。 */
	if (bPlayingRow && !bSubtitleVisible && !VoiceComponent)
	{
		bPlayingRow = false;
		ActiveSubtitles.Reset();
		TryStartPending();
	}
}

/** @brief タイマーと音声の通知を解除して残った字幕を閉じる。 */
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

/** @brief 新しい再生を抑止して進行中の演出を終了する。 */
void ULeeNarrativeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bEndingPlay = true;
	OnSubtitleUpdated.Clear();
	OnSubtitleCleared.Clear();
	OnVoiceActiveChanged.Clear();
	Configure(nullptr, 0.0f);
	Super::EndPlay(EndPlayReason);
}
// 2026.12.18 李奕勋 end
