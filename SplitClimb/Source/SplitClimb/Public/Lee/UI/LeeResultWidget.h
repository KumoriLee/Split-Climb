#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LeeResultWidget.generated.h"

class UButton;
class UTextBlock;
class UWorld;

/** @brief クリア時間と復帰回数を表示し、タイトル画面へ戻る。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API ULeeResultWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/**
	 * @brief クリア時点の値を保持し、結果を表示する。
	 * @param Seconds クリア時間の秒数。
	 * @param FallCount 落下後に復帰した回数。
	 */
	UFUNCTION(BlueprintCallable, Category = "Climb|Result")
	void SetResult(float Seconds, int32 FallCount);

	/**
	 * @brief 秒数を分と秒の表示に変換する。
	 * @param Seconds 表示したい秒数。
	 * @return 分と秒をゼロ埋めで表した文字列。
	 */
	UFUNCTION(BlueprintPure, Category = "Climb|Result")
	static FText FormatTimeMMSS(float Seconds);

	/** @brief 設定されたタイトル画面を開く。 */
	UFUNCTION(BlueprintCallable, Category = "Climb|Result")
	void ReturnToTitle();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(EditDefaultsOnly, Category = "Climb|Result")
	TSoftObjectPtr<UWorld> TitleLevelAsset = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/LV_Title.LV_Title")));

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_ResultTime;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_FallCount;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> Btn_ReturnToTitle;

private:
	float ResultSeconds = 0.0f;
	int32 ResultFallCount = 0;
};
