#pragma once

#include "CoreMinimal.h"
#include "Lee/Actor/LeeClimbTriggerVolume.h"
#include "LeeClimbCheckpoint.generated.h"

class UArrowComponent;
class USceneComponent;
class USoundBase;

/** @brief 足場の到達判定と復帰位置を設定するチェックポイント。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API ALeeClimbCheckpoint : public ALeeClimbTriggerVolume
{
	GENERATED_BODY()

public:
	ALeeClimbCheckpoint();

	/** @return このチェックポイントを識別する名前。 */
	FName GetCheckpointId() const { return CheckpointId; }

	/** @return ルート上でのチェックポイントの順番。 */
	int32 GetCheckpointOrder() const { return CheckpointOrder; }

	/** @return この区間に設定された BGM。 */
	USoundBase* GetCheckpointBgmOverride() const { return CheckpointBgmOverride; }

	/** @return 復帰時に使うワールド座標と向き。 */
	FTransform GetSpawnTransform() const;

protected:
	virtual bool MeetsActivationCondition(const ACharacter& Character) const override;
	virtual void Activate(ACharacter& Character, ALeeClimbGameMode& GameMode) override;
	virtual void DrawExtraDebug() const override;

private:
	/** @brief チェックポイントごとに一意の名前。 */
	UPROPERTY(EditAnywhere, Category = "Checkpoint")
	FName CheckpointId;

	/** @brief 高い区間ほど大きい値を設定する。 */
	UPROPERTY(EditAnywhere, Category = "Checkpoint", meta = (ClampMin = "0"))
	int32 CheckpointOrder = 0;

	UPROPERTY(EditAnywhere, Category = "Checkpoint")
	TObjectPtr<USoundBase> CheckpointBgmOverride;

	UPROPERTY(EditAnywhere, Category = "Checkpoint")
	bool bRequireGrounded = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Checkpoint", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> SpawnPoint;

#if WITH_EDITORONLY_DATA
	UPROPERTY()
	TObjectPtr<UArrowComponent> SpawnArrow;
#endif
};
