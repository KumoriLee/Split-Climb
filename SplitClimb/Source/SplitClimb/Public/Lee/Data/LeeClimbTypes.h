#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "LeeClimbTypes.generated.h"

class USoundBase;

/** @brief 攀登ステージの進行状態。 */
UENUM(BlueprintType)
enum class ELeeMatchPhase : uint8
{
	WaitingToStart,
	Climbing,
	Respawning,
	StageCleared
};

/** @brief 安全な復帰に成功したときの到達先。 */
UENUM(BlueprintType)
enum class ELeeRespawnOutcome : uint8
{
	None,
	ReturnedToCurrentCheckpoint,
	RolledBackToLowerCheckpoint,
	ReturnedToPlayerStart
};

/** @brief 台詞の再生条件に用いる進行イベント。 */
UENUM(BlueprintType)
enum class ELeeNarrativeTriggerType : uint8
{
	StageStart,
	CheckpointFirstReach,
	CheckpointRevisit,
	FallRespawnSameCheckpoint,
	FallRollbackLowerCheckpoint,
	FallCountMilestone,
	HardFallRecovered,
	StageClear,
	CustomTag
};

/** @brief 台詞の表示中に別のイベントが発生した場合の処理。 */
UENUM(BlueprintType)
enum class ELeeVoiceInterruptPolicy : uint8
{
	InterruptLowerPriority,
	EnqueueIfBusy,
	SkipIfBusy
};

/** @brief 一度に表示する字幕とその表示時間。 */
USTRUCT(BlueprintType)
struct SPLITCLIMB_API FLeeSubtitleSegment
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText SpeakerName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (MultiLine = "true"))
	FText SubtitleText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.1"))
	float DurationSeconds = 3.0f;
};

/** @brief 一件の台詞に対応する再生条件、音声、字幕。 */
USTRUCT(BlueprintType)
struct SPLITCLIMB_API FLeeVoiceSubtitleRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ELeeNarrativeTriggerType TriggerType = ELeeNarrativeTriggerType::CheckpointFirstReach;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName TargetId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0"))
	int32 MinFallCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0"))
	int32 MaxTriggerCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.0"))
	float CooldownSeconds = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Priority = 50;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ELeeVoiceInterruptPolicy InterruptPolicy = ELeeVoiceInterruptPolicy::InterruptLowerPriority;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<USoundBase> VoiceSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FLeeSubtitleSegment> Subtitles;

	// 2026.12.10 李奕勋 start
	/** @brief 同じイベントと対象に対する再生順。負の値は順序未指定。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "-1"))
	int32 PlaybackOrder = INDEX_NONE;
	// 2026.12.10 李奕勋 end
};

/** @brief 台詞を選ぶためのステージ進行情報。 */
USTRUCT(BlueprintType)
struct SPLITCLIMB_API FLeeNarrativeEventContext
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	ELeeNarrativeTriggerType TriggerType = ELeeNarrativeTriggerType::StageStart;

	UPROPERTY(BlueprintReadOnly)
	FName TargetId = NAME_None;

	UPROPERTY(BlueprintReadOnly)
	int32 TotalFallCount = 0;

	UPROPERTY(BlueprintReadOnly)
	int32 CurrentCheckpointOrder = -1;

	UPROPERTY(BlueprintReadOnly)
	int32 PreviousCheckpointOrder = -1;
};

/** @brief ステージで使用する楽曲と台詞の再生設定。 */
UCLASS(BlueprintType)
class SPLITCLIMB_API ULeeStageAudioConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM")
	TObjectPtr<USoundBase> DefaultStageBgm = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM")
	TObjectPtr<USoundBase> StageClearBgm = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM", meta = (ClampMin = "0.0"))
	float DefaultCrossfadeSeconds = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM")
	bool bUpdateBgmOnRollback = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ducking", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float VoiceDuckingMultiplier = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ducking", meta = (ClampMin = "0.0"))
	float VoiceDuckFadeSeconds = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative", meta = (ClampMin = "0.0"))
	float GlobalNarrativeMinInterval = 2.0f;

	// 2026.12.10 李奕勋 start
	/** @brief ステージの演出設定で選択できる楽曲。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM")
	TArray<TObjectPtr<USoundBase>> MusicLibrary;
	// 2026.12.10 李奕勋 end
};
