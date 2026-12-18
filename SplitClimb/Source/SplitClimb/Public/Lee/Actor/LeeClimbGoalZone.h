// 2026.12.18 李奕勋 start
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
	/** @brief ゴールの判定箱を専用の色で識別できるようにする。 */
	ALeeClimbGoalZone();

protected:
	/**
	 * @brief ゴールに必要な接地条件を調べる。
	 * @param Character 判定対象の登攀キャラクター。
	 * @return 接地不要または地上移動中なら true。
	 */
	virtual bool MeetsActivationCondition(const ACharacter& Character) const override;
	/**
	 * @brief ゴールしたキャラクターをゲームモードに通知する。
	 * @param Character 判定対象の登攀キャラクター。
	 * @param GameMode 進行を管理するゲームモード。
	 */
	virtual void Activate(ACharacter& Character, ALeeClimbGameMode& GameMode) override;

private:
	/** @brief 着地するまでゴールを確定しない場合は true。 */
	UPROPERTY(EditAnywhere, Category = "Goal")
	bool bRequireGrounded = true;
};
// 2026.12.18 李奕勋 end
