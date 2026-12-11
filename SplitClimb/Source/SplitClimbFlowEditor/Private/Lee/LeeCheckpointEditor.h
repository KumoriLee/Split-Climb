#pragma once

#include "CoreMinimal.h"

class AActor;
class ALeeClimbCheckpoint;
class ALeeClimbFallZone;
class AGameModeBase;
class USceneComponent;
class UWorld;

/** @brief 現在の編集ワールドに対するチェックポイント操作。 */
namespace LeeCheckpointEditor
{
	enum class EPlacementKind : uint8 { Checkpoint, Narrative, Goal };

	UWorld* GetWorld();
	const AGameModeBase* GetGameMode(UWorld& World);
	bool CanEdit(const AActor* Actor);
	void Select(AActor& Actor, USceneComponent* Component = nullptr);
	USceneComponent* GetSpawnPoint(ALeeClimbCheckpoint& Checkpoint);
	void SetOrder(ALeeClimbCheckpoint& Checkpoint, int32 Order);
	ALeeClimbCheckpoint* GetFallTarget(ALeeClimbFallZone& Zone);
	void SetFallTarget(ALeeClimbFallZone& Zone, ALeeClimbCheckpoint* Target);
	ALeeClimbCheckpoint* Place(UWorld& World, const FVector& Origin, const FVector& Direction, FText& Result);
	AActor* PlaceZone(UWorld& World, EPlacementKind Kind, const FVector& Origin, const FVector& Direction, FText& Result);
}
