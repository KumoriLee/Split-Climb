#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "LeeClimbTriggerVolume.generated.h"

class ACharacter;
class ALeeClimbGameMode;
class UBoxComponent;
class UPrimitiveComponent;

/** @brief プレイヤーのカプセルが領域に滞在している間だけ判定を行う基底クラス。 */
UCLASS(Abstract)
class SPLITCLIMB_API ALeeClimbTriggerVolume : public AActor
{
	GENERATED_BODY()

public:
	ALeeClimbTriggerVolume();

	/**
	 * @brief 操作開始時にキャラクターと各領域の重なりを確認する。
	 * @param Character 操作を開始したキャラクター。
	 * @param SuppressedTrigger 今回の滞在で通知を省略する復帰先。
	 */
	static void RefreshForCharacter(ACharacter* Character, const ALeeClimbTriggerVolume* SuppressedTrigger = nullptr);

	/**
	 * @brief 指定したキャラクターのカプセルと判定箱の重なりを調べる。
	 * @param Character 検査対象のキャラクター。
	 * @return カプセルが判定箱の内側と重なっていれば true。
	 */
	bool IsCharacterInTrigger(const ACharacter* Character) const;

protected:
	ALeeClimbTriggerVolume(FName BoxName, FColor DebugColor = FColor::Transparent);
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	virtual bool MeetsActivationCondition(const ACharacter& Character) const;
	virtual bool PollsMovementWhileOccupied() const;
	virtual void Activate(ACharacter& Character, ALeeClimbGameMode& GameMode);
	virtual void DrawExtraDebug() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Trigger")
	TObjectPtr<UBoxComponent> TriggerVolume;

private:
	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* Component, AActor* OtherActor, UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleEndOverlap(UPrimitiveComponent* Component, AActor* OtherActor, UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex);

	UFUNCTION()
	void HandleMovementModeChanged(ACharacter* Character, EMovementMode PreviousMode, uint8 PreviousCustomMode);

	void ObserveCharacter(ACharacter* Character, bool bSuppressActivation = false);
	void EvaluateCharacter(ACharacter* Character);
	void UpdateTickEnabled();
	bool DrawsDebugInThisWorld() const;

	TMap<TWeakObjectPtr<ACharacter>, bool> Occupants;
	FColor DebugColor = FColor::Transparent;
};
