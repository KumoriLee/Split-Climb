#include "Lee/Actor/LeeClimbGoalZone.h"

#include "GameFramework/Character.h"
#include "Lee/GameFramework/LeeClimbGameMode.h"

ALeeClimbGoalZone::ALeeClimbGoalZone()
	: ALeeClimbTriggerVolume(TEXT("GoalBox"))
{
}

bool ALeeClimbGoalZone::MeetsActivationCondition(const ACharacter& Character) const
{
	return !bRequireGrounded || Character.GetCharacterMovement()->IsMovingOnGround();
}

void ALeeClimbGoalZone::Activate(ACharacter& Character, ALeeClimbGameMode& GameMode)
{
	GameMode.NotifyGoalReached(&Character);
}
