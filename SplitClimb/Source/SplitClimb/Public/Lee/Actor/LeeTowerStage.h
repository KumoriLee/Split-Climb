#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "LeeTowerStage.generated.h"

// 2026.12.15 李奕勋 start
class USoundBase;

/** @brief 足場の当たり判定と独立した左右の折り戸。 */
struct FLeeLedgeShutters
{
	explicit FLeeLedgeShutters(AActor* InDeck);
	void Update(bool bOpen, bool bLanded, float DeltaSeconds, USoundBase* Sound, const FVector& FootPosition);

	TWeakObjectPtr<AActor> Deck;
	TArray<TWeakObjectPtr<AActor>> Panels;
	int32 LeftPanelCount = 0;
	float Progress = -1.f;
	float ImpactTime = 0.f;
};
// 2026.12.15 李奕勋 end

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
	// 2026.12.15 李奕勋 start
	// TArray<TWeakObjectPtr<AActor>> Ledges;
	TArray<FLeeLedgeShutters> Ledges;
	TWeakObjectPtr<AActor> PreviousFloor;

	UPROPERTY(EditInstanceOnly, Category="Tower")
	TObjectPtr<USoundBase> ShutterSound;
	// 2026.12.15 李奕勋 end
};
