// 2026.12.19 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LeeResultGameMode.generated.h"

// 2026.12.20 李奕勋 start
class UUserWidget;
// 2026.12.20 李奕勋 end

/** @brief リザルト用レベルの既存画面に今回の記録を渡す。 */
UCLASS()
class SPLITCLIMB_API ALeeResultGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	/** @brief リザルトでは操作用ポーンを生成しない。 */
	ALeeResultGameMode();

	/**
	 * @brief 今回の移動だけに使用する表示値とゲームモードをまとめる。
	 * @param Seconds 確定したクリア時間。
	 * @param Count ステージの規則に従った回数。
	 * @param bHardFalls 大落下を集計した場合は true。
	 * @return レベル遷移用のオプション。
	 */
	static FString MakeOptions(float Seconds, int32 Count, bool bHardFalls);

	/** @brief レベルスクリプトが画面を生成した後に記録と操作対象を設定する。 */
	virtual void StartPlay() override;

	// 2026.12.20 李奕勋 start
private:
	/** @brief 記録を表示する乗車券。未設定の場合はレベルの従来画面を使用する。 */
	UPROPERTY(EditDefaultsOnly, Category = "Climb|Result")
	TSoftClassPtr<UUserWidget> ResultTicketClass{FSoftObjectPath(TEXT("/Game/UI/WBP_ResultTicket.WBP_ResultTicket_C"))};
	// 2026.12.20 李奕勋 end
};
// 2026.12.19 李奕勋 end
