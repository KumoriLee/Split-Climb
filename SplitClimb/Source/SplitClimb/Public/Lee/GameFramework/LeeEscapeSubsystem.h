// 2026.12.21 李奕勋 start
#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "LeeEscapeSubsystem.generated.h"

class FLeeEscapeInput;

/** @brief 本編の各マップで Esc の短押しを監視し、マップ遷移時に押下状態を破棄する。 */
UCLASS()
class SPLITCLIMB_API ULeeEscapeSubsystem final : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** @brief 独立したゲームの本編マップでのみ入力監視を開始する。 */
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** @brief ワールドを離れる際に Slate の登録を解除する。 */
	virtual void Deinitialize() override;

	/** @return 今 Esc を離すとゲームを終了する場合は true。 */
	bool IsTapPending() const;

protected:
	/** @brief エディタと PIE の終了ショートカットには干渉しない。 */
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

private:
	TSharedPtr<FLeeEscapeInput> Input;
};
// 2026.12.21 李奕勋 end
