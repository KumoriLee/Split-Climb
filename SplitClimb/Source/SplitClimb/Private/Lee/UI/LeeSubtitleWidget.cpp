// 2026.12.18 李奕勋 start
#include "Lee/UI/LeeSubtitleWidget.h"

#include "Components/TextBlock.h"

// 2026.12.11 李奕勋 start
/** @brief 旧レイアウト。表示構成は Widget Blueprint に移行済み。 */
/*
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Fonts/SlateFontInfo.h"

TSharedRef<SWidget> ULeeSubtitleWidget::RebuildWidget()
{
	const UCanvasPanel* EmptyCanvas = WidgetTree ? Cast<UCanvasPanel>(WidgetTree->RootWidget) : nullptr;
	if (WidgetTree && (!WidgetTree->RootWidget || (EmptyCanvas && EmptyCanvas->GetChildrenCount() == 0)))
	{
		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>();
		Panel->SetBrushColor(FLinearColor(0.025f, 0.038f, 0.047f, 0.92f));
		Panel->SetPadding(FMargin(24.0f, 12.0f));
		WidgetTree->RootWidget = Panel;

		UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>();
		Panel->SetContent(Lines);
		Txt_Speaker = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_Speaker"));
		FSlateFontInfo SpeakerFont = Txt_Speaker->GetFont();
		SpeakerFont.Size = 14.0f;
		Txt_Speaker->SetFont(SpeakerFont);
		Txt_Speaker->SetColorAndOpacity(FSlateColor(FLinearColor(0.38f, 0.83f, 0.80f)));
		Lines->AddChildToVerticalBox(Txt_Speaker)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 4.0f));

		Txt_Subtitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_Subtitle"));
		FSlateFontInfo SubtitleFont = Txt_Subtitle->GetFont();
		SubtitleFont.Size = 19.0f;
		Txt_Subtitle->SetFont(SubtitleFont);
		Txt_Subtitle->SetAutoWrapText(true);
		Lines->AddChildToVerticalBox(Txt_Subtitle);
	}
	return Super::RebuildWidget();
}
*/
// 2026.12.11 李奕勋 end

/** @brief 保持中の字幕の有無に合わせて初期表示を同期する。 */
void ULeeSubtitleWidget::NativeConstruct()
{
	Super::NativeConstruct();
	RefreshText();
	SetVisibility(bHasSubtitle ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

/** @brief 空の本文は終了として扱い、表示内容の反映後に開始を通知する。 */
void ULeeSubtitleWidget::ShowSubtitle(const FText& SpeakerName, const FText& SubtitleText)
{
	if (SubtitleText.IsEmpty())
	{
		ClearSubtitle();
		return;
	}

	CurrentSpeaker = SpeakerName;
	CurrentSubtitle = SubtitleText;
	bHasSubtitle = true;
	RefreshText();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	BP_OnSubtitleShown();
}

/** @brief 表示中の字幕に対して一度だけ終了を通知する。 */
void ULeeSubtitleWidget::ClearSubtitle()
{
	if (bHasSubtitle)
	{
		bHasSubtitle = false;
		BP_OnSubtitleHidden();
	}
}

/** @brief 終了演出を上書きしない場合は直ちに表示領域を畳む。 */
void ULeeSubtitleWidget::BP_OnSubtitleHidden_Implementation()
{
	SetVisibility(ESlateVisibility::Collapsed);
}

/** @brief 話者と本文を反映し、話者名が空の時は名前欄を畳む。 */
void ULeeSubtitleWidget::RefreshText()
{
	if (Txt_Speaker)
	{
		Txt_Speaker->SetText(CurrentSpeaker);
		Txt_Speaker->SetVisibility(CurrentSpeaker.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (Txt_Subtitle)
	{
		Txt_Subtitle->SetText(CurrentSubtitle);
	}
}
// 2026.12.18 李奕勋 end
