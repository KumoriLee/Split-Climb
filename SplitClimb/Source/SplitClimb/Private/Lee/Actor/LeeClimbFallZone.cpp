#include "Lee/Actor/LeeClimbFallZone.h"

#include "GameFramework/Character.h"
#include "Lee/Actor/LeeClimbCheckpoint.h"
#include "Lee/GameFramework/LeeClimbGameMode.h"

ALeeClimbFallZone::ALeeClimbFallZone()
	: ALeeClimbTriggerVolume(TEXT("FallBox"), FColor::Red)
{
}

bool ALeeClimbFallZone::MeetsActivationCondition(const ACharacter& Character) const
{
	const UCharacterMovementComponent* Movement = Character.GetCharacterMovement();
	return !bRequireDownwardFalling || (Movement->IsFalling() && Movement->Velocity.Z < 0.0);
}

bool ALeeClimbFallZone::PollsMovementWhileOccupied() const
{
	return bRequireDownwardFalling;
}

void ALeeClimbFallZone::Activate(ACharacter& Character, ALeeClimbGameMode& GameMode)
{
	GameMode.RequestFallRespawn(&Character, OverrideTargetCheckpoint, CustomFallTag);
}
