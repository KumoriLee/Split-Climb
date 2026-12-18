// 2026.12.18 李奕勋 start
#include "Lee/Actor/LeeNarrativeTriggerZone.h"

#include "Lee/GameFramework/LeeClimbGameMode.h"

/** @brief 台詞を起動する領域の判定箱と表示色を指定する。 */
ALeeNarrativeTriggerZone::ALeeNarrativeTriggerZone()
	// 2026.12.11 李奕勋 start
	// : ALeeClimbTriggerVolume(TEXT("TriggerBox"))
	: ALeeClimbTriggerVolume(TEXT("TriggerBox"), FColor(187, 112, 255))
	// 2026.12.11 李奕勋 end
{
}

/** @brief 台詞を識別するタグが設定されているか確認する。 */
bool ALeeNarrativeTriggerZone::MeetsActivationCondition(const ACharacter&) const
{
	return !NarrativeTag.IsNone();
}

/** @brief 領域に割り当てた台詞タグをゲームモードに通知する。 */
void ALeeNarrativeTriggerZone::Activate(ACharacter& Character, ALeeClimbGameMode& GameMode)
{
	GameMode.NotifyNarrativeTrigger(&Character, NarrativeTag);
}
// 2026.12.18 李奕勋 end
