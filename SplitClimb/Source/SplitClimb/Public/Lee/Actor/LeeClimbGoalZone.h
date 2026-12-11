#pragma once

#include "CoreMinimal.h"
#include "Lee/Actor/LeeClimbTriggerVolume.h"
#include "LeeClimbGoalZone.generated.h"

/** @brief 山頂への到達をゲームモードに知らせる領域。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API ALeeClimbGoalZone : public ALeeClimbTriggerVolume
{
	GENERATED_BODY()

public:
	ALeeClimbGoalZone();

protected:
	virtual bool MeetsActivationCondition(const ACharacter& Character) const override;
	virtual void Activate(ACharacter& Character, ALeeClimbGameMode& GameMode) override;

private:
	UPROPERTY(EditAnywhere, Category = "Goal")
	bool bRequireGrounded = true;
};
