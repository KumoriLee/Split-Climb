// 2026.12.18 李奕勋 start
#include "Lee/UI/LeeResultWidget.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

// 2026.12.11 李奕勋 start
/** @brief 旧レイアウト。表示構成は Widget Blueprint に移行済み。 */
/*
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "Fonts/SlateFontInfo.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "LeeResultWidget"

TSharedRef<SWidget> ULeeResultWidget::RebuildWidget()
{
	const UCanvasPanel* EmptyCanvas = WidgetTree ? Cast<UCanvasPanel>(WidgetTree->RootWidget) : nullptr;
	if (WidgetTree && (!WidgetTree->RootWidget || (EmptyCanvas && EmptyCanvas->GetChildrenCount() == 0)))
	{
		UOverlay* Overlay = WidgetTree->ConstructWidget<UOverlay>();
		WidgetTree->RootWidget = Overlay;

		UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>();
		Backdrop->SetBrushColor(FLinearColor(0.01f, 0.017f, 0.022f, 0.62f));
		UOverlaySlot* BackdropSlot = Overlay->AddChildToOverlay(Backdrop);
		BackdropSlot->SetHorizontalAlignment(HAlign_Fill);
		BackdropSlot->SetVerticalAlignment(VAlign_Fill);

		USizeBox* CardSize = WidgetTree->ConstructWidget<USizeBox>();
		CardSize->SetMinDesiredWidth(340.0f);
		UOverlaySlot* CardSlot = Overlay->AddChildToOverlay(CardSize);
		CardSlot->SetHorizontalAlignment(HAlign_Center);
		CardSlot->SetVerticalAlignment(VAlign_Center);

		UBorder* Card = WidgetTree->ConstructWidget<UBorder>();
		Card->SetBrushColor(FLinearColor(0.025f, 0.038f, 0.047f));
		Card->SetPadding(FMargin(32.0f, 24.0f));
		CardSize->SetContent(Card);
		UVerticalBox* Rows = WidgetTree->ConstructWidget<UVerticalBox>();
		Card->SetContent(Rows);

		UTextBlock* Heading = WidgetTree->ConstructWidget<UTextBlock>();
		Heading->SetText(LOCTEXT("StageCleared", "登頂達成"));
		FSlateFontInfo HeadingFont = Heading->GetFont();
		HeadingFont.Size = 28.0f;
		Heading->SetFont(HeadingFont);
		Heading->SetColorAndOpacity(FSlateColor(FLinearColor(0.38f, 0.83f, 0.80f)));
		Rows->AddChildToVerticalBox(Heading)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 20.0f));

		Txt_ResultTime = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_ResultTime"));
		Rows->AddChildToVerticalBox(Txt_ResultTime)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
		Txt_FallCount = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_FallCount"));
		Rows->AddChildToVerticalBox(Txt_FallCount)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 22.0f));

		Btn_ReturnToTitle = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Btn_ReturnToTitle"));
		Btn_ReturnToTitle->SetBackgroundColor(FLinearColor(0.16f, 0.41f, 0.39f));
		UTextBlock* ReturnLabel = WidgetTree->ConstructWidget<UTextBlock>();
		ReturnLabel->SetText(LOCTEXT("ReturnToTitle", "タイトルに戻る"));
		Btn_ReturnToTitle->SetContent(ReturnLabel);
		Rows->AddChildToVerticalBox(Btn_ReturnToTitle);
	}
	return Super::RebuildWidget();
}

#undef LOCTEXT_NAMESPACE
*/
// 2026.12.11 李奕勋 end

/** @brief タイトルボタンに操作とフォーカスを設定して結果を再表示する。 */
void ULeeResultWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (Btn_ReturnToTitle)
	{
		Btn_ReturnToTitle->OnClicked.AddUniqueDynamic(this, &ThisClass::ReturnToTitle);
		SetIsFocusable(true);
		SetDesiredFocusWidget(Btn_ReturnToTitle);
	}
	SetResult(ResultSeconds, ResultFallCount);
}

/** @brief 画面を閉じる際にタイトルボタンの購読を解除する。 */
void ULeeResultWidget::NativeDestruct()
{
	if (Btn_ReturnToTitle)
	{
		Btn_ReturnToTitle->OnClicked.RemoveDynamic(this, &ThisClass::ReturnToTitle);
	}
	Super::NativeDestruct();
}

/** @brief クリア時間と負数を除いた落下回数を保持して表示する。 */
void ULeeResultWidget::SetResult(float Seconds, int32 FallCount)
{
	ResultSeconds = Seconds;
	ResultFallCount = FMath::Max(FallCount, 0);
	if (Txt_ResultTime)
	{
		// 2026.12.11 李奕勋 start
		// Txt_ResultTime->SetText(FText::Format(LOCTEXT("ResultTime", "登攀時間  {0}"), FormatTimeMMSS(ResultSeconds)));
		Txt_ResultTime->SetText(FormatTimeMMSS(ResultSeconds));
		// 2026.12.11 李奕勋 end
	}
	if (Txt_FallCount)
	{
		// 2026.12.11 李奕勋 start
		// Txt_FallCount->SetText(FText::Format(LOCTEXT("FallCount", "落下回数  {0}"), FText::AsNumber(ResultFallCount)));
		Txt_FallCount->SetText(FText::AsNumber(ResultFallCount));
		// 2026.12.11 李奕勋 end
	}
}

/** @brief 有限な秒数を整数範囲に収め、小数部を切り捨てて分秒に分ける。 */
FText ULeeResultWidget::FormatTimeMMSS(float Seconds)
{
	const double ValidSeconds = FMath::IsFinite(Seconds) ? FMath::Clamp<double>(Seconds, 0.0, MAX_int32) : 0.0;
	const int32 WholeSeconds = FMath::FloorToInt32(ValidSeconds);
	return FText::AsCultureInvariant(FString::Printf(TEXT("%02d:%02d"), WholeSeconds / 60, WholeSeconds % 60));
}

/** @brief タイトル用レベルの参照が設定されている場合に移動する。 */
void ULeeResultWidget::ReturnToTitle()
{
	if (!TitleLevelAsset.IsNull())
	{
		UGameplayStatics::OpenLevelBySoftObjectPtr(this, TitleLevelAsset);
	}
}
// 2026.12.18 李奕勋 end
