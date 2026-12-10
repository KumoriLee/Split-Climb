#include "Lee/Actor/LeeNarrativeTriggerZone.h"

#include "Lee/GameFramework/LeeClimbGameMode.h"

ALeeNarrativeTriggerZone::ALeeNarrativeTriggerZone()
	: ALeeClimbTriggerVolume(TEXT("TriggerBox"))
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
