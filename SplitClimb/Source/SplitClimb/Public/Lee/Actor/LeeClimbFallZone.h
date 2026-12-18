// 2026.12.18 李奕勋 start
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
	/** @brief 落下判定用のボックス名とデバッグ色を指定する。 */
	ALeeClimbFallZone();

protected:
	/**
	 * @brief 下降中に限る設定を落下状態と鉛直速度から判定する。
	 * @param Character 判定対象の登攀キャラクター。
	 * @return 落下条件を満たせば true。
	 */
	virtual bool MeetsActivationCondition(const ACharacter& Character) const override;
	/**
	 * @brief 領域内で上昇から下降に転じる瞬間を監視するか調べる。
	 * @return 下降を必須とする場合は true。
	 */
	virtual bool PollsMovementWhileOccupied() const override;
	/**
	 * @brief 指定の復帰先と落下タグを添えて復帰を要求する。
	 * @param Character 判定対象の登攀キャラクター。
	 * @param GameMode 進行を管理するゲームモード。
	 */
	virtual void Activate(ACharacter& Character, ALeeClimbGameMode& GameMode) override;

private:
	/** @brief 指定されていれば優先する復帰先。 */
	UPROPERTY(EditInstanceOnly, Category = "Fall")
	TObjectPtr<ALeeClimbCheckpoint> OverrideTargetCheckpoint;

	/** @brief 落下時の演出選択に渡す識別タグ。 */
	UPROPERTY(EditAnywhere, Category = "Fall")
	FName CustomFallTag;

	/** @brief 落下中かつ鉛直速度が負になるまで発動を保留するか。 */
	UPROPERTY(EditAnywhere, Category = "Fall")
	bool bRequireDownwardFalling = true;
};
// 2026.12.18 李奕勋 end
