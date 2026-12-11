#pragma once

#include "CoreMinimal.h"
#include "Lee/Actor/LeeClimbTriggerVolume.h"
#include "LeeClimbFallZone.generated.h"

class ALeeClimbCheckpoint;

/** @brief 下降中のキャラクターが入ったときに復帰を要求する領域。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API ALeeClimbFallZone : public ALeeClimbTriggerVolume
{
	GENERATED_BODY()

public:
	ALeeClimbFallZone();

protected:
	virtual bool MeetsActivationCondition(const ACharacter& Character) const override;
	virtual bool PollsMovementWhileOccupied() const override;
	virtual void Activate(ACharacter& Character, ALeeClimbGameMode& GameMode) override;

private:
	/** @brief 指定されていれば優先する復帰先。 */
	UPROPERTY(EditInstanceOnly, Category = "Fall")
	TObjectPtr<ALeeClimbCheckpoint> OverrideTargetCheckpoint;

	UPROPERTY(EditAnywhere, Category = "Fall")
	FName CustomFallTag;

	UPROPERTY(EditAnywhere, Category = "Fall")
	bool bRequireDownwardFalling = true;
};
