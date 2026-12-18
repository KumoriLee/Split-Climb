// 2026.12.18 李奕勋 start
#include "Lee/Actor/LeeClimbGoalZone.h"

#include "GameFramework/Character.h"
#include "Lee/GameFramework/LeeClimbGameMode.h"

/** @brief ゴールの判定箱を専用の色で識別できるようにする。 */
ALeeClimbGoalZone::ALeeClimbGoalZone()
	// 2026.12.11 李奕勋 start
	// : ALeeClimbTriggerVolume(TEXT("GoalBox"))
	: ALeeClimbTriggerVolume(TEXT("GoalBox"), FColor(255, 198, 58))
	// 2026.12.11 李奕勋 end
{
}

/** @brief ゴールに必要な接地条件を調べる。 */
bool ALeeClimbGoalZone::MeetsActivationCondition(const ACharacter& Character) const
{
	return !bRequireGrounded || Character.GetCharacterMovement()->IsMovingOnGround();
}

/** @brief ゴールしたキャラクターをゲームモードに通知する。 */
void ALeeClimbGoalZone::Activate(ACharacter& Character, ALeeClimbGameMode& GameMode)
{
	GameMode.NotifyGoalReached(&Character);
}
// 2026.12.18 李奕勋 end
