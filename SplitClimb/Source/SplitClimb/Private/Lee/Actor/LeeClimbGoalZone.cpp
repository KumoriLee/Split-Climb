#include "Lee/Actor/LeeClimbGoalZone.h"

#include "GameFramework/Character.h"
#include "Lee/GameFramework/LeeClimbGameMode.h"

ALeeClimbGoalZone::ALeeClimbGoalZone()
	// 2026.12.11 李奕勋 start
	// : ALeeClimbTriggerVolume(TEXT("GoalBox"))
	: ALeeClimbTriggerVolume(TEXT("GoalBox"), FColor(255, 198, 58))
	// 2026.12.11 李奕勋 end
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
