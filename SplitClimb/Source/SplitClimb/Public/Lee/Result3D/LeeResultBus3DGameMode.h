// 2026.12.20 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LeeResultBus3DGameMode.generated.h"

class ACameraActor;
class UAudioComponent;
class UButton;
class ULeeResultBus3DWidget;
class USoundBase;
class UUserWidget;

/** @brief 3D バス返程リザルト専用レベルの視点・WBP 乗車券 UI・BGM・成績受け渡しを管理するゲームモード。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API ALeeResultBus3DGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	/** @brief ポーン生成を抑止し、既定の乗車券 WBP と楽曲を設定する。 */
	ALeeResultBus3DGameMode();

	/**
	 * @brief 既存リザルトと同一の URL オプション形式で遷移先パラメータを組む。
	 * @param Seconds 確定したクリア時間。
	 * @param Count 落下回数または復帰回数。
	 * @param bHardFalls 垂直塔の落下回数を表示する場合は true。
	 * @return レベル遷移用オプション文字列。
	 */
	static FString MakeOptions(float Seconds, int32 Count, bool bHardFalls);

	/** @brief カメラ切替、背景非表示済み WBP 乗車券の生成、UI 入力モードと BGM 再生を行う。 */
	virtual void StartPlay() override;

	/**
	 * @brief 表示中のリザルト画面（WBP 乗車券またはフォールバック UI）の成績値を更新する。
	 * @param Seconds 確定したクリア時間。
	 * @param Count 落下回数または復帰回数。
	 * @param bHardFalls 垂直塔の落下回数を表示する場合は true。
	 * @return 反映に成功した場合は true。
	 */
	UFUNCTION(BlueprintCallable, Category = "ResultBus3D|UI")
	bool ApplyResultStats(int32 Seconds, int32 Count, bool bHardFalls);

	/** @brief 生成済みリザルト画面を返す。 */
	UUserWidget* GetActiveScreenWidget() const { return ActiveScreenWidget; }

protected:
	/** @brief デザイナー編集可能な乗車券 WBP。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "ResultBus3D|UI")
	TSoftClassPtr<UUserWidget> ResultTicketClass{ FSoftObjectPath(TEXT("/Game/UI/WBP_ResultTicket.WBP_ResultTicket_C")) };

	/** @brief 乗車券 WBP が取得できない場合のフォールバック UI クラス。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "ResultBus3D|UI")
	TSubclassOf<ULeeResultBus3DWidget> FallbackWidgetClass;

	/** @brief 視点を固定するカメラアクタのタグ。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "ResultBus3D|Camera")
	FName ResultCameraTag = TEXT("ResultBusCamera");

	/** @brief リザルト画面で再生する BGM。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "ResultBus3D|Audio")
	TObjectPtr<USoundBase> ResultBgmCue;

	/** @brief BGM 再生音量倍率。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "ResultBus3D|Audio", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float ResultBgmVolume = 1.0f;

	/** @brief URL オプション無しで直接レベルを開いた際のプレビュー秒数。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "ResultBus3D|Preview")
	int32 DefaultPreviewSeconds = 522;

	/** @brief URL オプション無しで直接レベルを開いた際のプレビュー回数。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "ResultBus3D|Preview")
	int32 DefaultPreviewCount = 4;

	/** @brief URL オプション無しで直接レベルを開いた際の統計種別。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "ResultBus3D|Preview")
	bool bDefaultPreviewHardFalls = true;

private:
	/** @brief タグ一致を優先してレベル内の固定カメラを検索する。 */
	ACameraActor* FindResultCamera() const;

	/** @brief 再生中の BGM コンポーネント。 */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveBgmComponent;

	/** @brief 表示中のリザルト UI（原則 WBP_ResultTicket インスタンス）。 */
	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> ActiveScreenWidget;

	/** @brief フォーカス対象となる戻るボタン。 */
	TWeakObjectPtr<UButton> ActiveBackButton;
};
// 2026.12.20 李奕勋 end
