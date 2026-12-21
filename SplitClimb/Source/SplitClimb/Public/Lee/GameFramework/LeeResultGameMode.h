// 2026.12.19 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LeeResultGameMode.generated.h"

// 2026.12.20 李奕勋 start
class UUserWidget;
// 2026.12.20 李奕勋 end
// 2026.12.21 李奕勋 start
class UAudioComponent;
class ULeeResultWidget;
class USoundBase;
// 2026.12.21 李奕勋 end

// 2026.12.21 李奕勋 start
// /** @brief リザルト用レベルの既存画面に今回の記録を渡す。 */
/** @brief リザルト用レベルで乗車券 UI と楽曲を直接生成し、今回の記録を表示する。 */
// 2026.12.21 李奕勋 end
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

	// 2026.12.21 李奕勋 start
	// /** @brief レベルスクリプトが画面を生成した後に記録と操作対象を設定する。 */
	/** @brief 楽曲と乗車券 UI を生成し、記録・背景動画・操作フォーカスを設定する。 */
	// 2026.12.21 李奕勋 end
	virtual void StartPlay() override;

	// 2026.12.20 李奕勋 start
private:
	// 2026.12.21 李奕勋 start
	// /** @brief 記録を表示する乗車券。未設定の場合はレベルの従来画面を使用する。 */
	/** @brief 記録を表示する乗車券。未設定または読込失敗時は代替リザルト画面を使用する。 */
	// 2026.12.21 李奕勋 end
	UPROPERTY(EditDefaultsOnly, Category = "Climb|Result")
	TSoftClassPtr<UUserWidget> ResultTicketClass{FSoftObjectPath(TEXT("/Game/UI/WBP_ResultTicket.WBP_ResultTicket_C"))};
	// 2026.12.20 李奕勋 end

	// 2026.12.21 李奕勋 start
	/** @brief 乗車券の生成に失敗した場合にタイトルへ戻る操作を保証する代替画面。 */
	UPROPERTY(EditDefaultsOnly, Category = "Climb|Result")
	TSoftClassPtr<ULeeResultWidget> FallbackResultWidgetClass{FSoftObjectPath(TEXT("/Game/UI/WBP_Result.WBP_Result_C"))};

	/** @brief リザルト画面で再生する楽曲。 */
	UPROPERTY(EditDefaultsOnly, Category = "Climb|Result")
	TObjectPtr<USoundBase> ResultBgmCue;

	/** @brief 再生中のリザルト楽曲コンポーネント。 */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveBgmComponent;
	// 2026.12.21 李奕勋 end
};
// 2026.12.19 李奕勋 end
