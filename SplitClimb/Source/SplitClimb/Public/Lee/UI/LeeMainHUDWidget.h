#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Templates/SubclassOf.h"
#include "LeeMainHUDWidget.generated.h"

class ULeeSubtitleWidget;
class UTextBlock;

/** @brief ゲームから受け取った経過時間と字幕を登攀中に表示する。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API ULeeMainHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/**
	 * @brief 経過時間の表示を更新する。
	 * @param Seconds ゲームモードが計測した秒数。
	 */
	UFUNCTION(BlueprintCallable, Category = "Climb|HUD")
	void SetClimbTime(float Seconds);

	/**
	 * @brief 字幕ウィジェットに新しい字幕を渡す。
	 * @param SpeakerName 話者名。
	 * @param SubtitleText 現在の字幕。
	 */
	UFUNCTION(BlueprintCallable, Category = "Climb|HUD")
	void ShowSubtitle(const FText& SpeakerName, const FText& SubtitleText);

	/** @brief 現在の字幕を閉じる。 */
	UFUNCTION(BlueprintCallable, Category = "Climb|HUD")
	void ClearSubtitle();

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Climb|HUD")
	void BP_OnClimbTimeUpdated(float Seconds);

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_ClimbTime;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<ULeeSubtitleWidget> SubtitleWidget;

private:
	/** @brief 既定レイアウトに挿入する字幕ウィジェットのクラス。 */
	UPROPERTY(EditDefaultsOnly, Category = "Climb|HUD")
	TSubclassOf<ULeeSubtitleWidget> SubtitleWidgetClass;

	float ClimbTimeSeconds = 0.0f;
};
