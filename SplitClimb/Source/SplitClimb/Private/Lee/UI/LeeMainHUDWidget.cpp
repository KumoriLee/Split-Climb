#include "Lee/UI/LeeMainHUDWidget.h"

#include "Components/TextBlock.h"
#include "Lee/UI/LeeResultWidget.h"
#include "Lee/UI/LeeSubtitleWidget.h"

// 2026.12.11 李奕勋 start
/** @brief 旧レイアウト。表示構成は Widget Blueprint に移行済み。 */
/*
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Fonts/SlateFontInfo.h"
#include "Lee/UI/LeeResultWidget.h"
#include "Lee/UI/LeeSubtitleWidget.h"

#define LOCTEXT_NAMESPACE "LeeMainHUDWidget"

TSharedRef<SWidget> ULeeMainHUDWidget::RebuildWidget()
{
	UCanvasPanel* EmptyCanvas = WidgetTree ? Cast<UCanvasPanel>(WidgetTree->RootWidget) : nullptr;
	if (WidgetTree && (!WidgetTree->RootWidget || (EmptyCanvas && EmptyCanvas->GetChildrenCount() == 0)))
	{
		UCanvasPanel* Canvas = EmptyCanvas ? EmptyCanvas : WidgetTree->ConstructWidget<UCanvasPanel>();
		WidgetTree->RootWidget = Canvas;

		UBorder* TimerPanel = WidgetTree->ConstructWidget<UBorder>();
		TimerPanel->SetBrushColor(FLinearColor(0.025f, 0.038f, 0.047f, 0.86f));
		TimerPanel->SetPadding(FMargin(16.0f, 8.0f));
		Txt_ClimbTime = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_ClimbTime"));
		FSlateFontInfo ClockFont = Txt_ClimbTime->GetFont();
		ClockFont.Size = 17.0f;
		Txt_ClimbTime->SetFont(ClockFont);
		TimerPanel->SetContent(Txt_ClimbTime);

		UCanvasPanelSlot* TimerSlot = Canvas->AddChildToCanvas(TimerPanel);
		TimerSlot->SetAnchors(FAnchors(1.0f, 0.0f));
		TimerSlot->SetAlignment(FVector2D(1.0, 0.0));
		TimerSlot->SetPosition(FVector2D(-24.0, 24.0));
		TimerSlot->SetAutoSize(true);

		UClass* ConfiguredSubtitleClass = SubtitleWidgetClass.Get();
		UClass* SubtitleClass = ConfiguredSubtitleClass ? ConfiguredSubtitleClass : ULeeSubtitleWidget::StaticClass();
		SubtitleWidget = WidgetTree->ConstructWidget<ULeeSubtitleWidget>(SubtitleClass, TEXT("SubtitleWidget"));
		if (SubtitleWidget)
		{
			UCanvasPanelSlot* SubtitleSlot = Canvas->AddChildToCanvas(SubtitleWidget);
			SubtitleSlot->SetAnchors(FAnchors(0.18f, 0.94f, 0.82f, 0.94f));
			SubtitleSlot->SetAlignment(FVector2D(0.0, 1.0));
			SubtitleSlot->SetOffsets(FMargin(0.0f));
			SubtitleSlot->SetAutoSize(true);
		}
	}
	return Super::RebuildWidget();
}

#undef LOCTEXT_NAMESPACE
*/
// 2026.12.11 李奕勋 end

void ULeeMainHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	SetClimbTime(ClimbTimeSeconds);
}

void ULeeMainHUDWidget::SetClimbTime(float Seconds)
{
	ClimbTimeSeconds = Seconds;
	if (Txt_ClimbTime)
	{
		// 2026.12.11 李奕勋 start
		// Txt_ClimbTime->SetText(FText::Format(LOCTEXT("ClimbClock", "登攀時間  {0}"), ULeeResultWidget::FormatTimeMMSS(Seconds)));
		Txt_ClimbTime->SetText(ULeeResultWidget::FormatTimeMMSS(Seconds));
		// 2026.12.11 李奕勋 end
	}
	BP_OnClimbTimeUpdated(Seconds);
}

void ULeeMainHUDWidget::ShowSubtitle(const FText& SpeakerName, const FText& SubtitleText)
{
	if (SubtitleWidget)
	{
		SubtitleWidget->ShowSubtitle(SpeakerName, SubtitleText);
	}
}

void ULeeMainHUDWidget::ClearSubtitle()
{
	if (SubtitleWidget)
	{
		SubtitleWidget->ClearSubtitle();
	}
}
