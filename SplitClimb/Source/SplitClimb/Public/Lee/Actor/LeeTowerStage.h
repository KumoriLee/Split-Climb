#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "LeeTowerStage.generated.h"

/** @brief 縦長ステージ専用の追従カメラと下から通り抜けられる足場。 */
UCLASS()
class SPLITCLIMB_API ALeeTowerStage : public ACameraActor
{
	GENERATED_BODY()

public:
	ALeeTowerStage();
	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;

	UPROPERTY(EditAnywhere, Category="Tower")
	bool bShowSwingBridge = true;
	UPROPERTY(EditAnywhere, Category="Tower")
	float CameraDistance = 900.f;

private:
	TArray<TWeakObjectPtr<AActor>> Ledges;
};
