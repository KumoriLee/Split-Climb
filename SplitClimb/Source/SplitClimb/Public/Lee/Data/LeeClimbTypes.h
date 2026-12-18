// 2026.12.18 李奕勋 start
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
	/** @brief 操作対象の準備が整うまでの開始待ち。 */
	WaitingToStart,
	/** @brief 登攀中の領域通知を受け付ける状態。 */
	Climbing,
	/** @brief 復帰処理が終わるまで新たな領域通知を抑止する状態。 */
	Respawning,
	/** @brief 記録を確定して結果を表示する状態。 */
	StageCleared
};

/** @brief 安全な復帰に成功したときの到達先。 */
UENUM(BlueprintType)
enum class ELeeRespawnOutcome : uint8
{
	/** @brief 復帰結果がまだ確定していない状態。 */
	None,
	/** @brief 現在のチェックポイントから再開。 */
	ReturnedToCurrentCheckpoint,
	/** @brief 下位のチェックポイントに戻って再開。 */
	RolledBackToLowerCheckpoint,
	/** @brief 開始地点を使って再開。 */
	ReturnedToPlayerStart
};

/** @brief 台詞の再生条件に用いる進行イベント。 */
UENUM(BlueprintType)
enum class ELeeNarrativeTriggerType : uint8
{
	/** @brief 登攀を開始した時。 */
	StageStart,
	/** @brief 指定地点に初めて到達した時。 */
	CheckpointFirstReach,
	/** @brief 訪問済みの地点を再び通過した時。 */
	CheckpointRevisit,
	/** @brief 落下後に同じ地点から再開した時。 */
	FallRespawnSameCheckpoint,
	/** @brief 落下後に下位の地点から再開した時。 */
	FallRollbackLowerCheckpoint,
	/** @brief 指定の累計落下回数に達した時。 */
	FallCountMilestone,
	/** @brief 大きく落下した後に復帰した時。 */
	HardFallRecovered,
	/** @brief ステージのクリアが確定した時。 */
	StageClear,
	/** @brief 個別のタグで指定された演出。 */
	CustomTag
};

/** @brief 台詞の表示中に別のイベントが発生した場合の処理。 */
UENUM(BlueprintType)
enum class ELeeVoiceInterruptPolicy : uint8
{
	/** @brief 再生中の行より優先度が高ければ割り込みを許す。 */
	InterruptLowerPriority,
	/** @brief 再生中なら空き枠に応じて予約する。 */
	EnqueueIfBusy,
	/** @brief 再生中なら今回の要求を見送る。 */
	SkipIfBusy
};

/** @brief 一度に表示する字幕とその表示時間。 */
USTRUCT(BlueprintType)
struct SPLITCLIMB_API FLeeSubtitleSegment
{
	GENERATED_BODY()

	/** @brief 字幕に添える話者名。空欄なら名前欄を畳む。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText SpeakerName;

	/** @brief この区間で表示する本文。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (MultiLine = "true"))
	FText SubtitleText;

	/** @brief 次の字幕に移るまでの表示秒数。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.1"))
	float DurationSeconds = 3.0f;
};

/** @brief 一件の台詞に対応する再生条件、音声、字幕。 */
USTRUCT(BlueprintType)
struct SPLITCLIMB_API FLeeVoiceSubtitleRow : public FTableRowBase
{
	GENERATED_BODY()

	/** @brief この行を候補に含めるイベントの種類。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ELeeNarrativeTriggerType TriggerType = ELeeNarrativeTriggerType::CheckpointFirstReach;

	/** @brief 対象地点やタグの指定。空欄は共通候補。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName TargetId = NAME_None;

	/** @brief この行の再生に必要な累計落下回数。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0"))
	int32 MinFallCount = 0;

	/** @brief 同じ行の再生回数の上限。0 以下は無制限。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0"))
	int32 MaxTriggerCount = 0;

	/** @brief 同じ行を再び開始できるまでの秒数。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.0"))
	float CooldownSeconds = 8.0f;

	/** @brief 割り込みと待ち順の比較値。大きいほど優先。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Priority = 50;

	/** @brief 他の台詞が再生中の場合の処理方法。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ELeeVoiceInterruptPolicy InterruptPolicy = ELeeVoiceInterruptPolicy::InterruptLowerPriority;

	/** @brief 字幕とともに開始する音声。字幕のみの場合は未指定。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<USoundBase> VoiceSound = nullptr;

	/** @brief 表示順に並べた字幕と各区間の長さ。 */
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

	/** @brief 今回発生した演出イベントの種類。 */
	UPROPERTY(BlueprintReadOnly)
	ELeeNarrativeTriggerType TriggerType = ELeeNarrativeTriggerType::StageStart;

	/** @brief イベントが対象とする地点または演出タグ。 */
	UPROPERTY(BlueprintReadOnly)
	FName TargetId = NAME_None;

	/** @brief イベント発生時点の累計落下回数。 */
	UPROPERTY(BlueprintReadOnly)
	int32 TotalFallCount = 0;

	/** @brief イベント反映後のチェックポイント順。 */
	UPROPERTY(BlueprintReadOnly)
	int32 CurrentCheckpointOrder = -1;

	/** @brief イベント反映前のチェックポイント順。 */
	UPROPERTY(BlueprintReadOnly)
	int32 PreviousCheckpointOrder = -1;
};

/** @brief ステージで使用する楽曲と台詞の再生設定。 */
UCLASS(BlueprintType)
class SPLITCLIMB_API ULeeStageAudioConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** @brief ステージ開始時などに使う標準曲。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM")
	TObjectPtr<USoundBase> DefaultStageBgm = nullptr;

	/** @brief ステージをクリアした時の楽曲。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM")
	TObjectPtr<USoundBase> StageClearBgm = nullptr;

	/** @brief 楽曲を入れ替える際の標準フェード秒数。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM", meta = (ClampMin = "0.0"))
	float DefaultCrossfadeSeconds = 1.5f;

	/** @brief 下位の地点に戻った際に楽曲も切り替えるか。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM")
	bool bUpdateBgmOnRollback = true;

	/** @brief 台詞再生中の楽曲音量に掛ける倍率。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ducking", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float VoiceDuckingMultiplier = 0.35f;

	/** @brief 台詞に合わせて楽曲音量を変化させる秒数。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ducking", meta = (ClampMin = "0.0"))
	float VoiceDuckFadeSeconds = 0.25f;

	/** @brief 異なる台詞の開始にも適用する最短間隔（秒）。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Narrative", meta = (ClampMin = "0.0"))
	float GlobalNarrativeMinInterval = 2.0f;

	// 2026.12.10 李奕勋 start
	/** @brief ステージの演出設定で選択できる楽曲。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BGM")
	TArray<TObjectPtr<USoundBase>> MusicLibrary;
	// 2026.12.10 李奕勋 end
};
// 2026.12.18 李奕勋 end
