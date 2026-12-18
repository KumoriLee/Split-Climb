// 2026.12.18 李奕勋 start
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
	/** @brief 台詞を起動する領域の判定箱と表示色を指定する。 */
	ALeeNarrativeTriggerZone();

	/// @brief 領域が通知する演出の識別子を取得する。
	/** @return この領域が要求する会話の識別タグ。 */
	FName GetNarrativeTag() const { return NarrativeTag; }

protected:
	/**
	 * @brief 台詞を識別するタグが設定されているか確認する。
	 * @param Character 判定対象の登攀キャラクター。
	 * @return タグが空でなければ true。
	 */
	virtual bool MeetsActivationCondition(const ACharacter& Character) const override;
	/**
	 * @brief 領域に割り当てた台詞タグをゲームモードに通知する。
	 * @param Character 判定対象の登攀キャラクター。
	 * @param GameMode 進行を管理するゲームモード。
	 */
	virtual void Activate(ACharacter& Character, ALeeClimbGameMode& GameMode) override;

private:
	/** @brief 台詞テーブルの対象を絞り込むタグ。未設定時は発動しない。 */
	UPROPERTY(EditAnywhere, Category = "Narrative")
	FName NarrativeTag;
};
// 2026.12.18 李奕勋 end
