#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Lee/Data/LeeClimbTypes.h"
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
	struct FRowHistory
	{
		int32 PlayCount = 0;
		double LastStartTime = 0.0;
	};

	struct FPendingRow
	{
		FName Name;
		int32 Priority;
	};

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> NarrativeTable;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> VoiceComponent;

	TMap<FName, FRowHistory> RowHistory;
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

	FName SelectRow(const FLeeNarrativeEventContext& Context, double Now) const;
	const FLeeVoiceSubtitleRow* FindRow(FName RowName) const;
	bool CanPlayRow(FName RowName, const FLeeVoiceSubtitleRow& Row, double Now) const;
	void Enqueue(FName RowName, int32 Priority);
	void TryStartPending();
	void StartRow(FName RowName, const FLeeVoiceSubtitleRow& Row, double Now);
	void AdvanceSubtitle();
	void HandleVoicePlayStateChanged(const UAudioComponent* ChangedVoice, EAudioComponentPlayState PlayState);
	void SetVoiceActive(bool bActive);
	void FinishRowIfReady();
	void StopPlayback();
};
