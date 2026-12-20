// 2026.12.20 李奕勋 start
#include "Lee/Result3D/LeeResultBus3DWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/SlateFontInfo.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Lee/UI/LeeResultWidget.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "Types/SlateEnums.h"

#define LOCTEXT_NAMESPACE "LeeResultBus3DWidget"

namespace
{
	/** @brief 指定パスのテクスチャを未設定時のみ読み込む。 */
	UTexture2D* LoadResultButtonTextureIfNull(TObjectPtr<UTexture2D>& Slot, const TCHAR* AssetPath)
	{
		if (!Slot)
		{
			Slot = LoadObject<UTexture2D>(nullptr, AssetPath);
		}
		return Slot.Get();
	}

	/** @brief ボタン画像描画用の SlateBrush を生成する。 */
	FSlateBrush MakeButtonImageBrush(UTexture2D* Texture, const FVector2D& Size)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = Size;
		Brush.TintColor = FSlateColor(FLinearColor::White);
		return Brush;
	}
}

void ULeeResultBus3DWidget::EnsureDefaultTextures()
{
	LoadResultButtonTextureIfNull(BackNormalTexture, TEXT("/Game/Image/07_BackToTitle_Normal.07_BackToTitle_Normal"));
	LoadResultButtonTextureIfNull(BackHoveredTexture, TEXT("/Game/Image/08_BackToTitle_Glow.08_BackToTitle_Glow"));
	LoadResultButtonTextureIfNull(BackPressedTexture, TEXT("/Game/Image/09_BackToTitle_Dim.09_BackToTitle_Dim"));
}

TSharedRef<SWidget> ULeeResultBus3DWidget::RebuildWidget()
{
	EnsureDefaultTextures();

	const UCanvasPanel* ExistingCanvas = WidgetTree ? Cast<UCanvasPanel>(WidgetTree->RootWidget) : nullptr;
	if (WidgetTree && (!WidgetTree->RootWidget || (ExistingCanvas && ExistingCanvas->GetChildrenCount() == 0)))
	{
		UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		WidgetTree->RootWidget = RootCanvas;

		// --- 右上：透明背景の登頂達成バナー ---
		BannerPanel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ResultBanner"));
		BannerPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
		BannerPanel->SetBrushColor(FLinearColor(0.020f, 0.042f, 0.056f, 0.78f));
		BannerPanel->SetPadding(FMargin(28.0f, 16.0f, 28.0f, 18.0f));

		UVerticalBox* BannerCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BannerCol"));
		BannerPanel->SetContent(BannerCol);

		// オレンジ＋ティールの2色アクセントライン
		UHorizontalBox* AccentRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BannerAccentRow"));
		{
			USizeBox* OrangeBarSize = WidgetTree->ConstructWidget<USizeBox>();
			OrangeBarSize->SetWidthOverride(156.0f);
			OrangeBarSize->SetHeightOverride(6.0f);
			UBorder* OrangeBar = WidgetTree->ConstructWidget<UBorder>();
			OrangeBar->SetBrushColor(FLinearColor(1.0f, 0.34f, 0.06f, 1.0f));
			OrangeBarSize->SetContent(OrangeBar);
			AccentRow->AddChildToHorizontalBox(OrangeBarSize);

			USizeBox* TealBarSize = WidgetTree->ConstructWidget<USizeBox>();
			TealBarSize->SetWidthOverride(156.0f);
			TealBarSize->SetHeightOverride(6.0f);
			UBorder* TealBar = WidgetTree->ConstructWidget<UBorder>();
			TealBar->SetBrushColor(FLinearColor(0.11f, 0.65f, 0.61f, 1.0f));
			TealBarSize->SetContent(TealBar);
			AccentRow->AddChildToHorizontalBox(TealBarSize)->SetPadding(FMargin(8.0f, 0.0f, 0.0f, 0.0f));
		}
		BannerCol->AddChildToVerticalBox(AccentRow)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));

		UTextBlock* Heading = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_ResultHeading"));
		Heading->SetText(LOCTEXT("SummitCleared", "登頂達成"));
		Heading->SetJustification(ETextJustify::Center);
		{
			FSlateFontInfo Font = Heading->GetFont();
			Font.Size = 42.0f;
			Font.TypefaceFontName = TEXT("Bold");
			Heading->SetFont(Font);
		}
		Heading->SetColorAndOpacity(FSlateColor(FLinearColor(0.99f, 0.98f, 0.95f, 1.0f)));
		Heading->SetShadowOffset(FVector2D(0.0f, 2.0f));
		Heading->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f));
		BannerCol->AddChildToVerticalBox(Heading)->SetHorizontalAlignment(HAlign_Center);

		UTextBlock* SubHeading = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Txt_ResultSubHeading"));
		SubHeading->SetText(LOCTEXT("ThankYouSub", "STAGE CLEARED  //  RETURN SHUTTLE"));
		SubHeading->SetJustification(ETextJustify::Center);
		{
			FSlateFontInfo Font = SubHeading->GetFont();
			Font.Size = 13.0f;
			Font.TypefaceFontName = TEXT("Bold");
			SubHeading->SetFont(Font);
		}
		SubHeading->SetColorAndOpacity(FSlateColor(FLinearColor(0.64f, 0.89f, 0.86f, 0.95f)));
		UVerticalBoxSlot* SubSlot = BannerCol->AddChildToVerticalBox(SubHeading);
		SubSlot->SetHorizontalAlignment(HAlign_Center);
		SubSlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));

		if (UCanvasPanelSlot* BannerSlot = RootCanvas->AddChildToCanvas(BannerPanel))
		{
			BannerSlot->SetAnchors(FAnchors(0.765f, 0.165f));
			BannerSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			BannerSlot->SetPosition(FVector2D::ZeroVector);
			BannerSlot->SetAutoSize(true);
			BannerSlot->SetZOrder(1);
		}

		// --- 右下上段：半透明フロスト調の成績カード（ResultStats） ---
		ResultStats = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ResultStats"));
		ResultStats->SetVisibility(ESlateVisibility::HitTestInvisible);
		ResultStats->SetBrushColor(FLinearColor(0.022f, 0.044f, 0.058f, 0.86f));
		ResultStats->SetPadding(FMargin(8.0f, 8.0f));

		UHorizontalBox* StatsOuterRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("StatsOuterRow"));
		ResultStats->SetContent(StatsOuterRow);

		// 左オレンジ縦ストライプ
		{
			USizeBox* LeftStripeSize = WidgetTree->ConstructWidget<USizeBox>();
			LeftStripeSize->SetWidthOverride(8.0f);
			UBorder* LeftStripe = WidgetTree->ConstructWidget<UBorder>();
			LeftStripe->SetBrushColor(FLinearColor(1.0f, 0.34f, 0.06f, 1.0f));
			LeftStripeSize->SetContent(LeftStripe);
			StatsOuterRow->AddChildToHorizontalBox(LeftStripeSize)->SetVerticalAlignment(VAlign_Fill);
		}

		auto BuildMetricColumn = [&](FName LabelName, const FText& LabelText, FName ValueName, TObjectPtr<UTextBlock>& OutLabel, TObjectPtr<UTextBlock>& OutValue)
		{
			UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>();
			OutLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), LabelName);
			OutLabel->SetText(LabelText);
			OutLabel->SetJustification(ETextJustify::Center);
			{
				FSlateFontInfo Font = OutLabel->GetFont();
				Font.Size = 18.0f;
				Font.TypefaceFontName = TEXT("Bold");
				OutLabel->SetFont(Font);
			}
			OutLabel->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.78f, 0.50f, 1.0f)));
			Col->AddChildToVerticalBox(OutLabel)->SetHorizontalAlignment(HAlign_Center);

			OutValue = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), ValueName);
			OutValue->SetJustification(ETextJustify::Center);
			{
				FSlateFontInfo Font = OutValue->GetFont();
				Font.Size = 38.0f;
				Font.TypefaceFontName = TEXT("Bold");
				OutValue->SetFont(Font);
			}
			OutValue->SetColorAndOpacity(FSlateColor(FLinearColor::White));
			OutValue->SetShadowOffset(FVector2D(0.0f, 2.0f));
			OutValue->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.5f));
			UVerticalBoxSlot* ValueSlot = Col->AddChildToVerticalBox(OutValue);
			ValueSlot->SetHorizontalAlignment(HAlign_Center);
			ValueSlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));

			USizeBox* ColBox = WidgetTree->ConstructWidget<USizeBox>();
			ColBox->SetMinDesiredWidth(168.0f);
			ColBox->SetContent(Col);
			UHorizontalBoxSlot* HSlot = StatsOuterRow->AddChildToHorizontalBox(ColBox);
			HSlot->SetPadding(FMargin(18.0f, 12.0f, 18.0f, 12.0f));
			HSlot->SetVerticalAlignment(VAlign_Center);
		};

		BuildMetricColumn(TEXT("Txt_ResultTimeLabel"), LOCTEXT("TimeLabel", "クリアタイム"), TEXT("Txt_ResultTime"), Txt_ResultTimeLabel, Txt_ResultTime);

		// 中央区切り線
		{
			USizeBox* DivSize = WidgetTree->ConstructWidget<USizeBox>();
			DivSize->SetWidthOverride(2.0f);
			DivSize->SetHeightOverride(66.0f);
			UBorder* Div = WidgetTree->ConstructWidget<UBorder>();
			Div->SetBrushColor(FLinearColor(0.32f, 0.45f, 0.50f, 0.75f));
			DivSize->SetContent(Div);
			StatsOuterRow->AddChildToHorizontalBox(DivSize)->SetVerticalAlignment(VAlign_Center);
		}

		BuildMetricColumn(TEXT("Txt_FallCountLabel"), LOCTEXT("FallsLabel", "落下回数"), TEXT("Txt_FallCount"), Txt_FallCountLabel, Txt_FallCount);

		// 右ティール縦ストライプ
		{
			USizeBox* RightStripeSize = WidgetTree->ConstructWidget<USizeBox>();
			RightStripeSize->SetWidthOverride(8.0f);
			UBorder* RightStripe = WidgetTree->ConstructWidget<UBorder>();
			RightStripe->SetBrushColor(FLinearColor(0.11f, 0.65f, 0.61f, 1.0f));
			RightStripeSize->SetContent(RightStripe);
			StatsOuterRow->AddChildToHorizontalBox(RightStripeSize)->SetVerticalAlignment(VAlign_Fill);
		}

		if (UCanvasPanelSlot* StatsSlot = RootCanvas->AddChildToCanvas(ResultStats))
		{
			StatsSlot->SetAnchors(FAnchors(0.765f, 0.635f));
			StatsSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			StatsSlot->SetPosition(FVector2D::ZeroVector);
			StatsSlot->SetAutoSize(true);
			StatsSlot->SetZOrder(2);
		}

		// --- 右下下段：既存 3 状態テクスチャを用いたタイトル復帰ボタン ---
		Button_BackToTitle = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Button_BackToTitle"));
		ApplyBackButtonStyle(true);
		if (UCanvasPanelSlot* BackSlot = RootCanvas->AddChildToCanvas(Button_BackToTitle))
		{
			BackSlot->SetAnchors(FAnchors(0.765f, 0.835f));
			BackSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			BackSlot->SetPosition(FVector2D::ZeroVector);
			BackSlot->SetSize(BackButtonDisplaySize);
			BackSlot->SetZOrder(3);
		}
	}

	return Super::RebuildWidget();
}

void ULeeResultBus3DWidget::NativeConstruct()
{
	Super::NativeConstruct();
	EnsureDefaultTextures();
	SetIsFocusable(true);
	IntroElapsed = 0.0f;

	if (Button_BackToTitle)
	{
		Button_BackToTitle->OnClicked.AddUniqueDynamic(this, &ThisClass::ReturnToTitle);
		Button_BackToTitle->OnHovered.AddUniqueDynamic(this, &ThisClass::HandleBackHovered);
		Button_BackToTitle->SetNavigationRuleBase(EUINavigation::Up, EUINavigationRule::Stop);
		Button_BackToTitle->SetNavigationRuleBase(EUINavigation::Down, EUINavigationRule::Stop);
		Button_BackToTitle->SetNavigationRuleBase(EUINavigation::Left, EUINavigationRule::Stop);
		Button_BackToTitle->SetNavigationRuleBase(EUINavigation::Right, EUINavigationRule::Stop);
		ApplyBackButtonStyle(true);
		SetDesiredFocusWidget(Button_BackToTitle);
		Button_BackToTitle->SetKeyboardFocus();
	}

	RefreshResultTexts();
}

void ULeeResultBus3DWidget::NativeDestruct()
{
	if (Button_BackToTitle)
	{
		Button_BackToTitle->OnClicked.RemoveDynamic(this, &ThisClass::ReturnToTitle);
		Button_BackToTitle->OnHovered.RemoveDynamic(this, &ThisClass::HandleBackHovered);
	}
	Super::NativeDestruct();
}

void ULeeResultBus3DWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 滑らかなフェード・スライド入場演出
	constexpr float IntroDuration = 0.42f;
	if (IntroElapsed < IntroDuration)
	{
		IntroElapsed = FMath::Min(IntroDuration, IntroElapsed + FMath::Max(InDeltaTime, 0.0f));
		const float Alpha = FMath::InterpEaseOut(0.0f, 1.0f, IntroElapsed / IntroDuration, 2.4f);
		const float SlideX = (1.0f - Alpha) * 24.0f;
		if (BannerPanel)
		{
			BannerPanel->SetRenderOpacity(Alpha);
			BannerPanel->SetRenderTranslation(FVector2D(SlideX, 0.0f));
		}
		if (ResultStats)
		{
			ResultStats->SetRenderOpacity(Alpha);
			ResultStats->SetRenderTranslation(FVector2D(SlideX, 0.0f));
		}
		if (Button_BackToTitle)
		{
			Button_BackToTitle->SetRenderOpacity(Alpha);
			Button_BackToTitle->SetRenderTranslation(FVector2D(SlideX, 0.0f));
		}
	}

	// 背景クリック等でフォーカスが外れた場合もゲームパッド決定を維持する
	if (Button_BackToTitle && !Button_BackToTitle->HasAnyUserFocus())
	{
		Button_BackToTitle->SetKeyboardFocus();
	}
}

FReply ULeeResultBus3DWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Enter || Key == EKeys::SpaceBar)
	{
		if (Button_BackToTitle && !Button_BackToTitle->HasAnyUserFocus())
		{
			Button_BackToTitle->SetKeyboardFocus();
		}
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

void ULeeResultBus3DWidget::SetResultData(int32 Seconds, int32 Count, bool bHardFalls)
{
	CachedSeconds = FMath::Max(Seconds, 0);
	CachedCount = FMath::Max(Count, 0);
	bCachedHardFalls = bHardFalls;
	RefreshResultTexts();
}

void ULeeResultBus3DWidget::RefreshResultTexts()
{
	if (Txt_ResultTime)
	{
		Txt_ResultTime->SetText(ULeeResultWidget::FormatTimeMMSS(static_cast<float>(CachedSeconds)));
	}
	if (Txt_FallCountLabel)
	{
		Txt_FallCountLabel->SetText(bCachedHardFalls
			? LOCTEXT("FallsLabel", "落下回数")
			: LOCTEXT("RespawnsLabel", "復帰回数"));
	}
	if (Txt_FallCount)
	{
		Txt_FallCount->SetText(FText::AsNumber(CachedCount));
	}
}

void ULeeResultBus3DWidget::ApplyBackButtonStyle(bool bSelected)
{
	if (!Button_BackToTitle || !BackNormalTexture)
	{
		return;
	}

	UTexture2D* NormalTex = BackNormalTexture.Get();
	UTexture2D* GlowTex = BackHoveredTexture ? BackHoveredTexture.Get() : NormalTex;
	UTexture2D* DimTex = BackPressedTexture ? BackPressedTexture.Get() : NormalTex;

	FButtonStyle Style = Button_BackToTitle->GetStyle();
	Style.Normal = MakeButtonImageBrush(bSelected ? GlowTex : NormalTex, BackButtonDisplaySize);
	Style.Hovered = MakeButtonImageBrush(GlowTex, BackButtonDisplaySize);
	Style.Pressed = MakeButtonImageBrush(DimTex, BackButtonDisplaySize);
	Style.Disabled = MakeButtonImageBrush(DimTex, BackButtonDisplaySize);
	Style.NormalPadding = FMargin(0.0f);
	Style.PressedPadding = FMargin(0.0f, 2.0f, 0.0f, 0.0f);
	Button_BackToTitle->SetStyle(Style);
	Button_BackToTitle->SetBackgroundColor(FLinearColor::White);
}

void ULeeResultBus3DWidget::HandleBackHovered()
{
	ApplyBackButtonStyle(true);
	if (Button_BackToTitle)
	{
		Button_BackToTitle->SetKeyboardFocus();
	}
}

void ULeeResultBus3DWidget::ReturnToTitle()
{
	if (!TitleLevelAsset.IsNull())
	{
		UGameplayStatics::OpenLevelBySoftObjectPtr(this, TitleLevelAsset);
	}
}

#undef LOCTEXT_NAMESPACE
// 2026.12.20 李奕勋 end
