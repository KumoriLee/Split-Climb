// 2026.12.18 李奕勋 start
#include "Lee/UI/LeeMainHUDWidget.h"

#include "Components/TextBlock.h"
#include "Lee/UI/LeeResultWidget.h"
#include "Lee/UI/LeeSubtitleWidget.h"

// 2026.12.20 李奕勋 start
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Lee/GameFramework/LeeClimbGameMode.h"
// 2026.12.21 李奕勋 start
#include "Lee/GameFramework/LeeEscapeSubsystem.h"
// 2026.12.21 李奕勋 end
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

void ULeeMainHUDWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
	Super::NativeTick(Geometry, DeltaSeconds);
	UWorld* World = GetWorld();
	const auto* Mode = World ? World->GetAuthGameMode<ALeeClimbGameMode>() : nullptr;
	float HeldSeconds = 0.f;
	if (Mode && (Mode->MatchPhase == ELeeMatchPhase::Climbing || Mode->MatchPhase == ELeeMatchPhase::Respawning))
	{
		/** @brief 入力元の切替で押下時間が加算されないよう、最長の継続時間だけを使う。 */
		for (auto It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (const APlayerController* PC = It->Get(); PC && PC->IsLocalController())
			{
				HeldSeconds = FMath::Max3(HeldSeconds, PC->GetInputKeyTimeDown(EKeys::Escape),
					PC->GetInputKeyTimeDown(EKeys::Gamepad_Special_Right));
			}
		}
	}

	constexpr float HoldDuration = 1.5f;
	const float Progress = FMath::Clamp(HeldSeconds / HoldDuration, 0.f, 1.f);
	if (Progress != ReturnProgress)
	{
		ReturnProgress = Progress;
		Invalidate(EInvalidateWidgetReason::Paint);
		if (Progress >= 1.f)
		{
			UGameplayStatics::OpenLevel(World, TEXT("/Game/Maps/LV_Title_3D"), true);
		}
	}
}

int32 ULeeMainHUDWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullRect,
	FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	int32 Top = Super::NativePaint(Args, Geometry, CullRect, Elements, Layer, Style, bEnabled);
	// 2026.12.21 李奕勋 start
	/** @brief Esc を離すと終了する時間帯は、解除で取り消せるという案内を出さない。 */
	// if (ReturnProgress <= 0.f)
	const auto* Escape = UWorld::GetSubsystem<ULeeEscapeSubsystem>(GetWorld());
	if (ReturnProgress <= 0.f || (Escape && Escape->IsTapPending()))
	// 2026.12.21 李奕勋 end
	{
		return Top;
	}

	const float X = (Geometry.GetLocalSize().X - 320.f) * 0.5f;
	const FSlateBrush* Brush = FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
	auto Rect = [&](float Left, float Y, float Width, float Height)
	{
		return Geometry.ToPaintGeometry(FVector2f(Width, Height), FSlateLayoutTransform(FVector2f(X + Left, Y)));
	};
	FSlateDrawElement::MakeBox(Elements, ++Top, Rect(0, 32, 320, 64), Brush,
		ESlateDrawEffect::None, FLinearColor(0.012f, 0.025f, 0.045f, 0.94f));
	FSlateDrawElement::MakeText(Elements, ++Top, Rect(18, 43, 284, 30),
		NSLOCTEXT("LeeMainHUD", "ReturnHold", "タイトルに戻る　離すと中止"),
		FCoreStyle::GetDefaultFontStyle("Bold", 17));
	FSlateDrawElement::MakeBox(Elements, ++Top, Rect(16, 80, 288, 6), Brush,
		ESlateDrawEffect::None, FLinearColor(0.13f, 0.19f, 0.25f));
	FSlateDrawElement::MakeBox(Elements, ++Top, Rect(16, 80, 288 * ReturnProgress, 6), Brush,
		ESlateDrawEffect::None, FLinearColor(0.20f, 0.85f, 0.90f));
	return Top;
}
// 2026.12.20 李奕勋 end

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

/** @brief HUD を入力に干渉しない状態にして保持中の時間を反映する。 */
void ULeeMainHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	SetClimbTime(ClimbTimeSeconds);
}

/** @brief 経過秒数を保持し、分秒表示とブループリント通知を更新する。 */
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

/** @brief 字幕欄が組み込まれていれば話者と本文を渡す。 */
void ULeeMainHUDWidget::ShowSubtitle(const FText& SpeakerName, const FText& SubtitleText)
{
	if (SubtitleWidget)
	{
		SubtitleWidget->ShowSubtitle(SpeakerName, SubtitleText);
	}
}

/** @brief 字幕欄に現在の表示を終了させる。 */
void ULeeMainHUDWidget::ClearSubtitle()
{
	if (SubtitleWidget)
	{
		SubtitleWidget->ClearSubtitle();
	}
}
// 2026.12.18 李奕勋 end
