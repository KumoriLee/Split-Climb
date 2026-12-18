#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/GameModeBase.h"
#include "Lee/Data/LeeClimbTypes.h"
#include "Misc/Optional.h"
#include "LeeClimbGameMode.generated.h"

class ACharacter;
class ALeeClimbCheckpoint;
class APlayerController;
class UDataTable;
class ULeeBgmComponent;
class ULeeMainHUDWidget;
class ULeeNarrativeComponent;
class ULeeResultWidget;
class USoundBase;

/** @brief 登攀の進行、復帰、計時、演出を管理するゲームモード。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API ALeeClimbGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALeeClimbGameMode();

	/**
	 * @brief チェックポイントへの到達を登録する。
	 * @param Character 到達した登攀キャラクター。
	 * @param Checkpoint 到達したチェックポイント。
	 */
	void NotifyCheckpointActivated(ACharacter* Character, ALeeClimbCheckpoint* Checkpoint);

	/**
	 * @brief 落下からの復帰を次のフレームに予約する。
	 * @param Character 落下した登攀キャラクター。
	 * @param OverrideTarget 優先する下位チェックポイント。未指定の場合は nullptr。
	 * @param FallTag 落下エリアに割り当てた演出タグ。
	 */
	void RequestFallRespawn(ACharacter* Character, ALeeClimbCheckpoint* OverrideTarget, FName FallTag);

	/**
	 * @brief 登攀を完了し、リザルトを表示する。
	 * @param Character ゴールに到達した登攀キャラクター。
	 */
	void NotifyGoalReached(ACharacter* Character);

	/**
	 * @brief 登攀中のタグ付き演出を要求する。
	 * @param Character 演出エリアに入った登攀キャラクター。
	 * @param Tag 演出の識別タグ。
	 */
	void NotifyNarrativeTrigger(ACharacter* Character, FName Tag);

	/**
	 * @brief 判定領域が通知を送れるキャラクターか調べる。
	 * @param Character 判定領域内のキャラクター。
	 * @return 登攀中で現在操作されているキャラクターなら true。
	 */
	bool CanAcceptTrigger(const ACharacter* Character) const;

	/** @return 登攀開始からの経過秒数。クリア後は確定した値。 */
	UFUNCTION(BlueprintPure, Category = "Climb|Progress")
	float GetElapsedClimbSeconds() const;

	// 2026.12.10 李奕勋 start
	/** @return このゲームモードに割り当てられた音響設定。 */
	ULeeStageAudioConfig* GetStageAudioConfig() const { return StageAudioConfig.Get(); }

	/** @return このゲームモードに割り当てられた台詞テーブル。 */
	UDataTable* GetNarrativeTable() const { return NarrativeTable.Get(); }
	// 2026.12.10 李奕勋 end

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Climb|Progress", Transient)
	ELeeMatchPhase MatchPhase = ELeeMatchPhase::WaitingToStart;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Climb|Progress", Transient)
	TObjectPtr<ALeeClimbCheckpoint> CurrentCheckpoint;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Climb|Progress", Transient)
	int32 HighestCheckpointOrder = INDEX_NONE;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Climb|Progress", Transient)
	int32 TotalFallCount = 0;

	// 2026.12.14 李奕勋 start
	/** @brief 物理落下のうち、大落下だけを集計する。 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Climb|Progress")
	int32 HardFallCount = 0;

	/** @brief 旧ステージの復帰規則を維持するため、新ステージのみ有効にする。 */
	UPROPERTY(EditDefaultsOnly, Category="Climb|Progress")
	bool bPhysicalTowerFalls = false;
	// 2026.12.14 李奕勋 end

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Climb|Progress", Transient)
	ELeeRespawnOutcome LastRespawnOutcome = ELeeRespawnOutcome::None;

protected:
	virtual void FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	// 2026.12.16 Tanimura start------------------------------------------------
	// 2P 以降のコントローラには別キャラをスポーンさせない
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	// 2026.12.16 Tanimura end--------------------------------------------------

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Climb|Audio")
	TObjectPtr<ULeeStageAudioConfig> StageAudioConfig;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Climb|Narrative")
	TObjectPtr<UDataTable> NarrativeTable;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Climb|Narrative")
	TArray<int32> FallCountMilestones = {3, 5, 10};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Climb|Narrative", meta = (ClampMin = "0.0", Units = "cm"))
	float HardFallNotifyDistanceCm = 350.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Climb|UI")
	TSubclassOf<ULeeMainHUDWidget> MainHUDClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Climb|UI")
	TSubclassOf<ULeeResultWidget> ResultWidgetClass;

private:
	struct FPendingRespawn
	{
		TWeakObjectPtr<ACharacter> Character;
		TWeakObjectPtr<ALeeClimbCheckpoint> OverrideTarget;
		FName FallTag;
		uint64 RequestFrame = 0;
	};

	void StartClimb(APlayerController& PlayerController);
	void ObserveCharacter(ACharacter* Character);
	void RefreshMainHUDTime();
	void ProcessPendingRespawn();
	ACharacter* TryRespawnAt(APlayerController& PlayerController, ACharacter& PreviousCharacter, const FTransform& Transform);
	void PlayBgm(USoundBase* Sound);
	void TriggerNarrative(ELeeNarrativeTriggerType TriggerType, FName TargetId = NAME_None, int32 PreviousOrder = INDEX_NONE);

	UFUNCTION()
	void OnCharacterMovementModeChanged(ACharacter* Character, EMovementMode PreviousMovementMode, uint8 PreviousCustomMode);

	UPROPERTY(VisibleAnywhere, Category = "Climb|Audio")
	TObjectPtr<ULeeBgmComponent> BgmComponent;

	UPROPERTY(VisibleAnywhere, Category = "Climb|Narrative")
	TObjectPtr<ULeeNarrativeComponent> NarrativeComponent;

	UPROPERTY(Transient)
	TObjectPtr<ULeeMainHUDWidget> MainHUD;

	UPROPERTY(Transient)
	TObjectPtr<ULeeResultWidget> ResultWidget;

	TWeakObjectPtr<APlayerController> ActiveController;
	TWeakObjectPtr<ACharacter> ActiveCharacter;
	TSet<TWeakObjectPtr<ALeeClimbCheckpoint>> VisitedCheckpoints;
	FPendingRespawn PendingRespawn;
	FTimerHandle RespawnTimer;
	FTimerHandle HUDTimer;
	TOptional<double> ActiveFallStartZ;
	// 2026.12.14 李奕勋 start
	void ResolveTowerLanding(ACharacter& Character, double Distance);
	// 2026.12.14 李奕勋 end
	double ClimbStartTime = 0.0;
	float ClearedTime = 0.0f;
};
