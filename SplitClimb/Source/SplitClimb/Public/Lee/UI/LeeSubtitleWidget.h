#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LeeSubtitleWidget.generated.h"

class UTextBlock;

/** @brief 話者と現在の字幕を表示するウィジェット。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API ULeeSubtitleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/**
	 * @brief 字幕を表示し、表示アニメーションを通知する。
	 * @param SpeakerName 話者名。空欄の場合は名前を表示しない。
	 * @param SubtitleText 現在の字幕。
	 */
	UFUNCTION(BlueprintCallable, Category = "Climb|Subtitle")
	void ShowSubtitle(const FText& SpeakerName, const FText& SubtitleText);

	/** @brief 字幕を閉じる。 */
	UFUNCTION(BlueprintCallable, Category = "Climb|Subtitle")
	void ClearSubtitle();

protected:
	// 2026.12.11 李奕勋 start
	// virtual TSharedRef<SWidget> RebuildWidget() override;
	// 2026.12.11 李奕勋 end
	virtual void NativeConstruct() override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Climb|Subtitle")
	void BP_OnSubtitleShown();

	/** @brief 終了アニメーションを上書きする場合は再生完了時に非表示にする。 */
	UFUNCTION(BlueprintNativeEvent, Category = "Climb|Subtitle")
	void BP_OnSubtitleHidden();
	virtual void BP_OnSubtitleHidden_Implementation();

	// 2026.12.11 李奕勋 start
	// UPROPERTY(meta = (BindWidgetOptional))
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Speaker;
	// 2026.12.11 李奕勋 end

	// 2026.12.11 李奕勋 start
	// UPROPERTY(meta = (BindWidgetOptional))
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Subtitle;
	// 2026.12.11 李奕勋 end

private:
	void RefreshText();

	FText CurrentSpeaker;
	FText CurrentSubtitle;
	bool bHasSubtitle = false;
};
