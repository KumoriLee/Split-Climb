// 2026.12.18 李奕勋 start
#include "Lee/Actor/LeeClimbFallZone.h"

#include "GameFramework/Character.h"
#include "Lee/Actor/LeeClimbCheckpoint.h"
#include "Lee/GameFramework/LeeClimbGameMode.h"

/** @brief 落下判定用のボックス名とデバッグ色を指定する。 */
ALeeClimbFallZone::ALeeClimbFallZone()
	: ALeeClimbTriggerVolume(TEXT("FallBox"), FColor::Red)
{
}

/** @brief 下降中に限る設定を落下状態と鉛直速度から判定する。 */
bool ALeeClimbFallZone::MeetsActivationCondition(const ACharacter& Character) const
{
	const UCharacterMovementComponent* Movement = Character.GetCharacterMovement();
	return !bRequireDownwardFalling || (Movement->IsFalling() && Movement->Velocity.Z < 0.0);
}

/** @brief 領域内で上昇から下降に転じる瞬間を監視するか調べる。 */
bool ALeeClimbFallZone::PollsMovementWhileOccupied() const
{
	return bRequireDownwardFalling;
}

/** @brief 指定の復帰先と落下タグを添えて復帰を要求する。 */
void ALeeClimbFallZone::Activate(ACharacter& Character, ALeeClimbGameMode& GameMode)
{
	GameMode.RequestFallRespawn(&Character, OverrideTargetCheckpoint, CustomFallTag);
}
// 2026.12.18 李奕勋 end
