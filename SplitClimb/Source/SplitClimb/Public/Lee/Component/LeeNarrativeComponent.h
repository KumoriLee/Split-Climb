#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Lee/Data/LeeClimbTypes.h"
#include "Misc/Optional.h"
#include "Templates/Tuple.h"
#include "TimerManager.h"
#include "LeeNarrativeComponent.generated.h"

class UAudioComponent;
enum class EAudioComponentPlayState : uint8;

DECLARE_MULTICAST_DELEGATE_TwoParams(FLeeOnSubtitleUpdated, const FText&, const FText&);
DECLARE_MULTICAST_DELEGATE(FLeeOnSubtitleCleared);
DECLARE_MULTICAST_DELEGATE_OneParam(FLeeOnVoiceActiveChanged, bool);

/** @brief 進行イベントに対応する台詞の選択、音声再生、字幕表示を管理する。 */
UCLASS()
class SPLITCLIMB_API ULeeNarrativeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** @brief 台詞テーブルと再生開始間隔を設定する。
	 * @param InTable 台詞行のテーブル。
	 * @param MinIntervalSeconds 再生開始間の最短秒数。
	 */
	void Configure(UDataTable* InTable, float MinIntervalSeconds);

	/** @brief 現在の進行に対応する台詞を要求する。
	 * @param Context 選択条件に用いる進行情報。
	 */
	void Trigger(const FLeeNarrativeEventContext& Context);

	FLeeOnSubtitleUpdated OnSubtitleUpdated;
	FLeeOnSubtitleCleared OnSubtitleCleared;
	FLeeOnVoiceActiveChanged OnVoiceActiveChanged;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// 2026.12.10 李奕勋 start
	/** @brief 選択先のイベント種別と対象。汎用台詞は対象なしの組に属する。 */
	using FPlaybackGroup = TPair<ELeeNarrativeTriggerType, FName>;
	// 2026.12.10 李奕勋 end

	struct FRowHistory
	{
		int32 PlayCount = 0;
		double LastStartTime = 0.0;
	};

	struct FPendingRow
	{
		FName Name;
		int32 Priority;
		// 2026.12.10 李奕勋 start
		TOptional<FPlaybackGroup> OrderedGroup;
		// 2026.12.10 李奕勋 end
	};

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> NarrativeTable;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> VoiceComponent;

	TMap<FName, FRowHistory> RowHistory;
	// 2026.12.10 李奕勋 start
	TMap<FPlaybackGroup, FName> LastStartedRowsByGroup;
	// 2026.12.10 李奕勋 end
	TArray<FPendingRow> PendingRows;
	TArray<FLeeSubtitleSegment> ActiveSubtitles;
	FTimerHandle SubtitleTimer;
	FTimerHandle PendingTimer;
	FName LastRowName = NAME_None;
	float GlobalMinInterval = 0.0f;
	double LastStartTime = 0.0;
	int32 ActivePriority = 0;
	int32 NextSubtitleIndex = 0;
	bool bPlayingRow = false;
	bool bSubtitleVisible = false;
	bool bVoiceActive = false;
	bool bEndingPlay = false;

	// 2026.12.10 李奕勋 start
	// FName SelectRow(const FLeeNarrativeEventContext& Context, double Now) const;
	FName SelectRow(const FLeeNarrativeEventContext& Context, double Now, TOptional<FPlaybackGroup>& OutOrderedGroup) const;
	bool IsRowPending(FName RowName) const;
	int32 FindLastPendingIndex(const FPlaybackGroup& Group) const;
	// 2026.12.10 李奕勋 end
	const FLeeVoiceSubtitleRow* FindRow(FName RowName) const;
	bool CanPlayRow(FName RowName, const FLeeVoiceSubtitleRow& Row, double Now) const;
	// 2026.12.10 李奕勋 start
	// void Enqueue(FName RowName, int32 Priority);
	void Enqueue(FName RowName, int32 Priority, const TOptional<FPlaybackGroup>& OrderedGroup);
	// 2026.12.10 李奕勋 end
	void TryStartPending();
	// 2026.12.10 李奕勋 start
	// void StartRow(FName RowName, const FLeeVoiceSubtitleRow& Row, double Now);
	void StartRow(FName RowName, const FLeeVoiceSubtitleRow& Row, double Now, const TOptional<FPlaybackGroup>& OrderedGroup);
	// 2026.12.10 李奕勋 end
	void AdvanceSubtitle();
	void HandleVoicePlayStateChanged(const UAudioComponent* ChangedVoice, EAudioComponentPlayState PlayState);
	void SetVoiceActive(bool bActive);
	void FinishRowIfReady();
	void StopPlayback();
};
