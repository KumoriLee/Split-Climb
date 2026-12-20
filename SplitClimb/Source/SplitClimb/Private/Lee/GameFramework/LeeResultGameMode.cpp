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

	const int32 Seconds = UGameplayStatics::GetIntOption(OptionsString, TEXT("ClimbSeconds"), -1);
	const int32 Count = UGameplayStatics::GetIntOption(OptionsString, TEXT("FallCount"), -1);
	const bool bHardFalls = UGameplayStatics::GetIntOption(OptionsString, TEXT("HardFalls"), 0) != 0;
	APlayerController* Controller = UGameplayStatics::GetPlayerController(this, 0);
	if (!Controller || Seconds < 0 || Count < 0)
	{
		return;
	}

	/** @brief レベル側の背景、楽曲、ボタン処理を残し、画面の二重生成を防ぐ。 */
	TArray<UUserWidget*> Screens;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Screens, UUserWidget::StaticClass());
	for (UUserWidget* Screen : Screens)
	{
		if (UButton* Back = Cast<UButton>(Screen->GetWidgetFromName(TEXT("Button_BackToTitle"))))
		{
			// 2026.12.20 李奕勋 start
			/** @brief 乗車券の準備に成功した場合だけ、レベルが生成した画面を差し替える。 */
			UClass* TicketClass = ResultTicketClass.LoadSynchronous();
			UUserWidget* Ticket = TicketClass ? CreateWidget<UUserWidget>(Controller, TicketClass) : nullptr;
			if (UButton* TicketBack = Ticket ? PrepareResultTicket(*Ticket, Seconds, Count, bHardFalls) : nullptr)
			{
				Screen->RemoveFromParent();
				Ticket->AddToViewport();
				Back = TicketBack;
				// 2026.12.20 李奕勋 start
				// /** @brief 試写を指定した場合だけ、乗車券の背景を動画に切り替える。 */
				/** @brief 通常クリア時と手動試写時に乗車券の背景を動画に切り替える。 */
				if (UGameplayStatics::GetIntOption(OptionsString, TEXT("BusPreview"), 0) == 1
					|| FParse::Param(FCommandLine::Get(), TEXT("LeeBusPreview")))
				{
					ULeeResultMovieComponent* Movie = NewObject<ULeeResultMovieComponent>(this);
					Movie->RegisterComponent();
					Movie->StartPreview(*Ticket);
				}
				// 2026.12.20 李奕勋 end
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("Result ticket unavailable. Using the original result screen."));
				ULeeResultWidget::AddResultStats(*Screen, *Back, Seconds, Count, bHardFalls);
			}
			// 2026.12.20 李奕勋 end
			Controller->bShowMouseCursor = true;
			FInputModeUIOnly InputMode;
			InputMode.SetWidgetToFocus(Back->TakeWidget());
			Controller->SetInputMode(InputMode);
			return;
		}
	}
	UE_LOG(LogTemp, Error, TEXT("Result screen with Button_BackToTitle was not found."));
}
// 2026.12.19 李奕勋 end
