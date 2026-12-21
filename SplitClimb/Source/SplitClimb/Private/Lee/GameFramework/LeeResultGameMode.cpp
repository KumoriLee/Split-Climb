// 2026.12.19 李奕勋 start
#include "Lee/GameFramework/LeeResultGameMode.h"

#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Button.h"
// 2026.12.20 李奕勋 start
#include "Components/TextBlock.h"
// 2026.12.20 李奕勋 end
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Lee/UI/LeeResultWidget.h"
// 2026.12.20 李奕勋 start
#include "Lee/Component/LeeResultMovieComponent.h"
#include "Misc/CommandLine.h"
// 2026.12.20 李奕勋 end
// 2026.12.21 李奕勋 start
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
// 2026.12.21 李奕勋 end

// 2026.12.20 李奕勋 start
namespace
{
	/**
	 * @brief 乗車券の配置と見出しはデザイナーに任せ、確定値と集計種別だけを反映する。
	 * @param Ticket 表示前の乗車券。
	 * @param Seconds 通過時点の秒数。
	 * @param Count ステージごとの集計値。
	 * @param bHardFalls 垂直塔の落下回数を表示する場合は true。
	 * @return 操作可能な戻るボタン。必須要素が欠けている場合は nullptr。
	 */
	UButton* PrepareResultTicket(UUserWidget& Ticket, int32 Seconds, int32 Count, bool bHardFalls)
	{
		auto* Back = Cast<UButton>(Ticket.GetWidgetFromName(TEXT("Button_BackToTitle")));
		auto* Time = Cast<UTextBlock>(Ticket.GetWidgetFromName(TEXT("Txt_ResultTime")));
		auto* Falls = Cast<UTextBlock>(Ticket.GetWidgetFromName(TEXT("Txt_FallCount")));
		auto* FallLabel = Cast<UTextBlock>(Ticket.GetWidgetFromName(TEXT("Txt_FallCountLabel")));
		auto* RespawnLabel = Cast<UTextBlock>(Ticket.GetWidgetFromName(TEXT("Txt_RespawnCountLabel")));
		if (!Back || !Back->OnClicked.IsBound() || !Time || !Falls || !FallLabel || !RespawnLabel)
		{
			return nullptr;
		}

		Time->SetText(ULeeResultWidget::FormatTimeMMSS(Seconds));
		Falls->SetText(FText::AsNumber(Count));
		FallLabel->SetVisibility(bHardFalls ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		RespawnLabel->SetVisibility(bHardFalls ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		return Back;
	}
}
// 2026.12.20 李奕勋 end

ALeeResultGameMode::ALeeResultGameMode()
{
	DefaultPawnClass = nullptr;
	// 2026.12.21 李奕勋 start
	static ConstructorHelpers::FObjectFinder<USoundBase> BgmFinder(TEXT("/Game/BGM_SE/sb_solecism_Cue.sb_solecism_Cue"));
	if (BgmFinder.Succeeded())
	{
		ResultBgmCue = BgmFinder.Object;
	}
	// 2026.12.21 李奕勋 end
}

FString ALeeResultGameMode::MakeOptions(float Seconds, int32 Count, bool bHardFalls)
{
	// 2026.12.20 李奕勋 start
	/** @brief 通常クリア時は成績とともにバス動画の再生指定を渡す。 */
	// return FString::Printf(TEXT("game=%s?ClimbSeconds=%d?FallCount=%d?HardFalls=%d"),
	return FString::Printf(TEXT("game=%s?ClimbSeconds=%d?FallCount=%d?HardFalls=%d?BusPreview=1"),
		*StaticClass()->GetPathName(), FMath::FloorToInt(Seconds), Count, bHardFalls ? 1 : 0);
	// 2026.12.20 李奕勋 end
}

void ALeeResultGameMode::StartPlay()
{
	Super::StartPlay();

	// 2026.12.21 李奕勋 start
	/** @brief 旧画面（WBP_ResultScreen）撤去に伴い、乗車券と楽曲をゲームモード側で直接生成する。 */
	if (ResultBgmCue && !ActiveBgmComponent)
	{
		ActiveBgmComponent = UGameplayStatics::SpawnSound2D(this, ResultBgmCue);
	}

	const int32 ParsedSeconds = UGameplayStatics::GetIntOption(OptionsString, TEXT("ClimbSeconds"), -1);
	const int32 ParsedCount = UGameplayStatics::GetIntOption(OptionsString, TEXT("FallCount"), -1);
	const bool bHasOptions = ParsedSeconds >= 0 && ParsedCount >= 0;
	const int32 Seconds = bHasOptions ? ParsedSeconds : 0;
	const int32 Count = bHasOptions ? ParsedCount : 0;
	const bool bHardFalls = bHasOptions ? (UGameplayStatics::GetIntOption(OptionsString, TEXT("HardFalls"), 0) != 0) : true;
	APlayerController* Controller = UGameplayStatics::GetPlayerController(this, 0);
	if (!Controller)
	{
		return;
	}

	UClass* TicketClass = ResultTicketClass.LoadSynchronous();
	UUserWidget* Ticket = TicketClass ? CreateWidget<UUserWidget>(Controller, TicketClass) : nullptr;
	if (UButton* Back = Ticket ? PrepareResultTicket(*Ticket, Seconds, Count, bHardFalls) : nullptr)
	{
		Ticket->AddToViewport();
		if (UGameplayStatics::GetIntOption(OptionsString, TEXT("BusPreview"), 1) != 0
			|| FParse::Param(FCommandLine::Get(), TEXT("LeeBusPreview")))
		{
			ULeeResultMovieComponent* Movie = NewObject<ULeeResultMovieComponent>(this);
			Movie->RegisterComponent();
			Movie->StartPreview(*Ticket);
		}

		Controller->bShowMouseCursor = true;
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(Back->TakeWidget());
		Controller->SetInputMode(InputMode);
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("Result ticket unavailable. Falling back to WBP_Result."));
	UClass* FallbackClass = FallbackResultWidgetClass.LoadSynchronous();
	if (ULeeResultWidget* Fallback = FallbackClass ? CreateWidget<ULeeResultWidget>(Controller, FallbackClass) : nullptr)
	{
		Fallback->SetResult(static_cast<float>(Seconds), Count);
		Fallback->AddToViewport();
		Controller->bShowMouseCursor = true;
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(Fallback->TakeWidget());
		Controller->SetInputMode(InputMode);
		return;
	}
	UE_LOG(LogTemp, Error, TEXT("Neither WBP_ResultTicket nor fallback WBP_Result could be created."));
	/*
	const int32 Seconds = UGameplayStatics::GetIntOption(OptionsString, TEXT("ClimbSeconds"), -1);
	const int32 Count = UGameplayStatics::GetIntOption(OptionsString, TEXT("FallCount"), -1);
	const bool bHardFalls = UGameplayStatics::GetIntOption(OptionsString, TEXT("HardFalls"), 0) != 0;
	APlayerController* Controller = UGameplayStatics::GetPlayerController(this, 0);
	if (!Controller || Seconds < 0 || Count < 0)
	{
		return;
	}

	TArray<UUserWidget*> Screens;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Screens, UUserWidget::StaticClass());
	for (UUserWidget* Screen : Screens)
	{
		if (UButton* Back = Cast<UButton>(Screen->GetWidgetFromName(TEXT("Button_BackToTitle"))))
		{
			UClass* TicketClass = ResultTicketClass.LoadSynchronous();
			UUserWidget* Ticket = TicketClass ? CreateWidget<UUserWidget>(Controller, TicketClass) : nullptr;
			if (UButton* TicketBack = Ticket ? PrepareResultTicket(*Ticket, Seconds, Count, bHardFalls) : nullptr)
			{
				Screen->RemoveFromParent();
				Ticket->AddToViewport();
				Back = TicketBack;
				if (UGameplayStatics::GetIntOption(OptionsString, TEXT("BusPreview"), 0) == 1
					|| FParse::Param(FCommandLine::Get(), TEXT("LeeBusPreview")))
				{
					ULeeResultMovieComponent* Movie = NewObject<ULeeResultMovieComponent>(this);
					Movie->RegisterComponent();
					Movie->StartPreview(*Ticket);
				}
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("Result ticket unavailable. Using the original result screen."));
				ULeeResultWidget::AddResultStats(*Screen, *Back, Seconds, Count, bHardFalls);
			}
			Controller->bShowMouseCursor = true;
			FInputModeUIOnly InputMode;
			InputMode.SetWidgetToFocus(Back->TakeWidget());
			Controller->SetInputMode(InputMode);
			return;
		}
	}
	UE_LOG(LogTemp, Error, TEXT("Result screen with Button_BackToTitle was not found."));
	*/
	// 2026.12.21 李奕勋 end
}
// 2026.12.19 李奕勋 end
