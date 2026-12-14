#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Lee/Interface/LeeClimbHoldInterface.h"
#include "LeeFerrisWheelHold.generated.h"

class UBoxComponent;

/** @brief 世界 X 軸を中心に回転する鉱山の吊り輪。 */
UCLASS()
class SPLITCLIMB_API ALeeFerrisWheelHold : public AActor, public ILeeClimbHoldInterface
{
	GENERATED_BODY()

public:
	ALeeFerrisWheelHold();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnHandGrabbed_Implementation(UHandComponent* Hand) override;
	virtual void OnHandReleased_Implementation(UHandComponent* Hand) override;
	virtual FVector GetHoldLinearVelocity_Implementation(FVector WorldLocation) const override;

	UPROPERTY(EditAnywhere, Category="Wheel", meta=(ClampMin="40"))
	float WheelRadius = 145.f;
	UPROPERTY(EditAnywhere, Category="Wheel", meta=(ClampMin="1", ClampMax="24"))
	int32 HoldCount = 4;
	UPROPERTY(EditAnywhere, Category="Wheel")
	float AngularSpeedDegPerSec = 30.f;
	UPROPERTY(EditAnywhere, Category="Wheel")
	float InitialAngleDeg = 0.f;
	UPROPERTY(EditAnywhere, Category="Wheel")
	bool bKeepHoldsUpright = true;
	UPROPERTY(EditAnywhere, Category="Wheel")
	bool bEnableNonInvasiveFollow = true;
	UPROPERTY(EditAnywhere, Category="Wheel")
	TObjectPtr<UStaticMesh> HandleMesh;
	UPROPERTY(VisibleAnywhere, Category="Wheel")
	TObjectPtr<UStaticMeshComponent> Rotor;
	UPROPERTY(VisibleAnywhere, Category="Wheel")
	TObjectPtr<UStaticMeshComponent> Hub;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Wheel")
	TArray<TObjectPtr<UBoxComponent>> Grips;

private:
	virtual void BeginPlay() override;
	void ApplyPose();
	int32 Locate(const FVector& Point) const;
	TMap<TWeakObjectPtr<UHandComponent>, int32> Attached;
	float Angle = 0;
	uint64 UpdatedFrame = MAX_uint64;
};
