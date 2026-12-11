#include "Lee/Actor/LeeNarrativeTriggerZone.h"

#include "Lee/GameFramework/LeeClimbGameMode.h"

ALeeNarrativeTriggerZone::ALeeNarrativeTriggerZone()
	// 2026.12.11 李奕勋 start
	// : ALeeClimbTriggerVolume(TEXT("TriggerBox"))
	: ALeeClimbTriggerVolume(TEXT("TriggerBox"), FColor(187, 112, 255))
	// 2026.12.11 李奕勋 end
{
}

bool ALeeNarrativeTriggerZone::MeetsActivationCondition(const ACharacter&) const
{
	return !NarrativeTag.IsNone();
}

void ALeeNarrativeTriggerZone::Activate(ACharacter& Character, ALeeClimbGameMode& GameMode)
{
	GameMode.NotifyNarrativeTrigger(&Character, NarrativeTag);
}
