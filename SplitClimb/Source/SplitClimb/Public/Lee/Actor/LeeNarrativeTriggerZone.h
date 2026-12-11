#pragma once

#include "CoreMinimal.h"
#include "Lee/Actor/LeeClimbTriggerVolume.h"
#include "LeeNarrativeTriggerZone.generated.h"

/** @brief キャラクターが入ったときに指定の会話を要求する領域。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API ALeeNarrativeTriggerZone : public ALeeClimbTriggerVolume
{
	GENERATED_BODY()

public:
	ALeeNarrativeTriggerZone();

	/** @return この領域が要求する会話の識別タグ。 */
	FName GetNarrativeTag() const { return NarrativeTag; }

protected:
	virtual bool MeetsActivationCondition(const ACharacter& Character) const override;
	virtual void Activate(ACharacter& Character, ALeeClimbGameMode& GameMode) override;

private:
	UPROPERTY(EditAnywhere, Category = "Narrative")
	FName NarrativeTag;
};
