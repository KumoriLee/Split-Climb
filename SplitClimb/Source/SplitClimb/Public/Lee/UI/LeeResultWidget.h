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
	// 2026.12.11 李奕勋 start
	// virtual TSharedRef<SWidget> RebuildWidget() override;
	// 2026.12.11 李奕勋 end
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(EditDefaultsOnly, Category = "Climb|Result")
	TSoftObjectPtr<UWorld> TitleLevelAsset = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/LV_Title.LV_Title")));

	// 2026.12.11 李奕勋 start
	// UPROPERTY(meta = (BindWidgetOptional))
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_ResultTime;
	// 2026.12.11 李奕勋 end

	// 2026.12.11 李奕勋 start
	// UPROPERTY(meta = (BindWidgetOptional))
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_FallCount;
	// 2026.12.11 李奕勋 end

	// 2026.12.11 李奕勋 start
	// UPROPERTY(meta = (BindWidgetOptional))
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Btn_ReturnToTitle;
	// 2026.12.11 李奕勋 end

private:
	float ResultSeconds = 0.0f;
	int32 ResultFallCount = 0;
};
