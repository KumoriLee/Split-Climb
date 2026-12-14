#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Lee/Interface/LeeClimbHoldInterface.h"
#include "LeeTimedClimbHold.generated.h"

class UBoxComponent;

UENUM(BlueprintType)
enum class ELeeRockState : uint8
{
	Intact, Crumbling, Broken, Respawning
};

/** @brief 荷重に応じて崩落し、一定時間後に復元する足掛かり。 */
UCLASS()
class SPLITCLIMB_API ALeeTimedClimbHold : public AActor, public ILeeClimbHoldInterface
{
	GENERATED_BODY()

public:
	ALeeTimedClimbHold();
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void OnHandGrabbed_Implementation(UHandComponent* Hand) override;
	virtual void OnHandReleased_Implementation(UHandComponent* Hand) override;
	virtual FVector GetHoldLinearVelocity_Implementation(FVector WorldLocation) const override { return FVector::ZeroVector; }

	UPROPERTY(VisibleAnywhere, Category="Hold")
	TObjectPtr<UBoxComponent> Grip;
	UPROPERTY(VisibleAnywhere, Category="Hold")
	TObjectPtr<UStaticMeshComponent> Rock;
	UPROPERTY(EditAnywhere, Category="Hold")
	TObjectPtr<UMaterialInterface> GhostMaterial;
	UPROPERTY(EditAnywhere, Category="Hold")
	FVector2D FaceSize = FVector2D(55,45);
	UPROPERTY(EditAnywhere, Category="Hold", meta=(ClampMin="0.1"))
	float Lifetime = 2.5f;
	UPROPERTY(EditAnywhere, Category="Hold", meta=(ClampMin="1"))
	float DualMultiplier = 1.6f;
	UPROPERTY(EditAnywhere, Category="Hold", meta=(ClampMin="0.1"))
	float RespawnDelay = 5.f;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Hold")
	ELeeRockState State = ELeeRockState::Intact;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Hold")
	float DamageRatio = 0.f;

private:
	virtual void BeginPlay() override;
	void Collapse();
	void ShowChips(float Age);
	TSet<TWeakObjectPtr<UHandComponent>> Hands;
	float AgeSinceBreak = 0.f;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Chips;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> Original;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Fissure;
};
