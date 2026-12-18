// 2026.12.18 李奕勋 start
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
	/** @brief 保持中の字幕の有無に合わせて初期表示を同期する。 */
	virtual void NativeConstruct() override;

	/** @brief 話者と本文の更新後に表示演出を開始する。 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Climb|Subtitle")
	void BP_OnSubtitleShown();

	/** @brief 終了アニメーションを上書きする場合は再生完了時に非表示にする。 */
	UFUNCTION(BlueprintNativeEvent, Category = "Climb|Subtitle")
	void BP_OnSubtitleHidden();
	/** @brief 終了演出を上書きしない場合は直ちに表示領域を畳む。 */
	virtual void BP_OnSubtitleHidden_Implementation();

	// 2026.12.11 李奕勋 start
	// UPROPERTY(meta = (BindWidgetOptional))
	/** @brief 話者名がある時だけ表示する欄。 */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Speaker;
	// 2026.12.11 李奕勋 end

	// 2026.12.11 李奕勋 start
	// UPROPERTY(meta = (BindWidgetOptional))
	/** @brief 現在の台詞本文を表示する欄。 */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Subtitle;
	// 2026.12.11 李奕勋 end

private:
	/** @brief 話者と本文を反映し、話者名が空の時は名前欄を畳む。 */
	void RefreshText();

	/** @brief 表示内容の再構築に使う話者名。 */
	FText CurrentSpeaker;
	/** @brief 表示内容の再構築に使う字幕本文。 */
	FText CurrentSubtitle;
	/** @brief 終了通知をまだ送っていない字幕があるか。 */
	bool bHasSubtitle = false;
};
// 2026.12.18 李奕勋 end
