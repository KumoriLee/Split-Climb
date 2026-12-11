#include "Lee/Actor/LeeClimbCheckpoint.h"

#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/Character.h"
#include "Lee/GameFramework/LeeClimbGameMode.h"

ALeeClimbCheckpoint::ALeeClimbCheckpoint()
	: ALeeClimbTriggerVolume(TEXT("TriggerBox"), FColor::Cyan)
{
	SpawnPoint = CreateDefaultSubobject<USceneComponent>(TEXT("SpawnPoint"));
	SpawnPoint->SetupAttachment(TriggerVolume);

#if WITH_EDITORONLY_DATA
	SpawnArrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("SpawnArrow"));
	if (SpawnArrow)
	{
		SpawnArrow->SetupAttachment(SpawnPoint);
		SpawnArrow->SetArrowColor(FLinearColor::Green);
		SpawnArrow->SetHiddenInGame(true);
	}
#endif
}

FTransform ALeeClimbCheckpoint::GetSpawnTransform() const
{
	return FTransform(SpawnPoint->GetComponentQuat(), SpawnPoint->GetComponentLocation());
}

bool ALeeClimbCheckpoint::MeetsActivationCondition(const ACharacter& Character) const
{
	return !bRequireGrounded || Character.GetCharacterMovement()->IsMovingOnGround();
}

void ALeeClimbCheckpoint::Activate(ACharacter& Character, ALeeClimbGameMode& GameMode)
{
	GameMode.NotifyCheckpointActivated(&Character, this);
}

void ALeeClimbCheckpoint::DrawExtraDebug() const
{
#if WITH_EDITOR && ENABLE_DRAW_DEBUG
	const FVector Position = SpawnPoint->GetComponentLocation();
	const FVector ArrowTip = Position + SpawnPoint->GetForwardVector() * 65.0;
	DrawDebugPoint(GetWorld(), Position, 11.0f, FColor::Green, false, 0.0f);
	DrawDebugDirectionalArrow(GetWorld(), Position, ArrowTip, 18.0f, FColor::Green, false, 0.0f, 0, 2.0f);
#endif
}
