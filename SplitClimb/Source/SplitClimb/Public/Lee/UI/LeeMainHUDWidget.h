#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
// 2026.12.11 李奕勋 start
// #include "Templates/SubclassOf.h"
// 2026.12.11 李奕勋 end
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
	// 2026.12.11 李奕勋 start
	// virtual TSharedRef<SWidget> RebuildWidget() override;
	// 2026.12.11 李奕勋 end
	virtual void NativeConstruct() override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Climb|HUD")
	void BP_OnClimbTimeUpdated(float Seconds);

	// 2026.12.11 李奕勋 start
	// UPROPERTY(meta = (BindWidgetOptional))
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_ClimbTime;
	// 2026.12.11 李奕勋 end

	// 2026.12.11 李奕勋 start
	// UPROPERTY(meta = (BindWidgetOptional))
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<ULeeSubtitleWidget> SubtitleWidget;
	// 2026.12.11 李奕勋 end

private:
	/** @brief 既定レイアウトに挿入する字幕ウィジェットのクラス。 */
	// 2026.12.11 李奕勋 start
	// UPROPERTY(EditDefaultsOnly, Category = "Climb|HUD")
	// TSubclassOf<ULeeSubtitleWidget> SubtitleWidgetClass;
	// 2026.12.11 李奕勋 end

	float ClimbTimeSeconds = 0.0f;
};
