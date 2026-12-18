// 2026.12.18 Ku start
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "KuTitleGameMode.generated.h"

class ACameraActor;
class UAudioComponent;
class USoundBase;
class UUserWidget;

/** @brief 固定カメラ・透明タイトルUI・BGM を統括するタイトル専用ゲームモード。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API AKuTitleGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	/** @brief プレイヤブルポーン生成を無効化し既定の UI / BGM を設定する。 */
	AKuTitleGameMode();

protected:
	/** @brief 固定カメラへ視点を切り替え、UI専用入力モードとBGMを開始する。 */
	virtual void BeginPlay() override;

	/** @brief タイトル画面として表示するウィジェットクラス。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title")
	TSubclassOf<UUserWidget> TitleWidgetClass;

	/** @brief 視点を固定するカメラアクタの検索タグ。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title")
	FName TitleCameraTag = TEXT("TitleCamera");

	/** @brief タイトル画面で再生する BGM サウンド。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Audio")
	TObjectPtr<USoundBase> TitleBgmCue;

	/** @brief タイトル BGM の再生音量倍率。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Audio", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float TitleBgmVolume = 1.0f;

private:
	/** @brief 生成したタイトル UI の保持参照。 */
	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> ActiveTitleWidget;

	/** @brief 再生中のタイトル BGM コンポーネント。 */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveBgmComponent;

	/** @brief タグ一致または最初のカメラアクタをレベルから取得する。 */
	ACameraActor* FindTitleCamera() const;
};
// 2026.12.18 Ku end
