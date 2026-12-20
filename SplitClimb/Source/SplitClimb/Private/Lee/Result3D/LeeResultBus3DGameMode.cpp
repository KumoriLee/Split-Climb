// 2026.12.20 李奕勋 start
#include "Lee/Result3D/LeeResultBus3DGameMode.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Components/AudioComponent.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Lee/Result3D/LeeResultBus3DWidget.h"
#include "Lee/UI/LeeResultWidget.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/**
	 * @brief 既存の WBP_ResultTicket を 3D バス前景向けに背景非表示・右下配置し、確定値を書き込む。
	 * @param Ticket 生成済みの乗車券インスタンス。
	 * @param Seconds クリア秒数。
	 * @param Count 落下回数または復帰回数。
	 * @param bHardFalls 垂直塔の落下回数を表示する場合は true。
	 * @param bConfigureLayout 初回生成時に背景非表示と右下アンカー適用を行う場合は true。
	 * @return 操作可能な戻るボタン。必須要素が欠けている場合は nullptr。
	 */
	UButton* ConfigureTicketFor3DScene(UUserWidget& Ticket, int32 Seconds, int32 Count, bool bHardFalls, bool bConfigureLayout)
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

		if (bConfigureLayout)
		{
			if (UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(Ticket.GetRootWidget()))
			{
				if (UImage* BgImage = Cast<UImage>(RootCanvas->GetChildAt(0)))
				{
					BgImage->SetVisibility(ESlateVisibility::Collapsed);
				}
			}
			if (UWidget* Placement = Ticket.GetWidgetFromName(TEXT("TicketPlacement")))
			{
				if (UCanvasPanelSlot* PlacementSlot = Cast<UCanvasPanelSlot>(Placement->Slot))
				{
					PlacementSlot->SetAnchors(FAnchors(0.58333f, 0.53457f, 0.95833f, 0.94198f));
				}
			}
		}

		Time->SetText(ULeeResultWidget::FormatTimeMMSS(static_cast<float>(FMath::Max(Seconds, 0))));
		Falls->SetText(FText::AsNumber(FMath::Max(Count, 0)));
		FallLabel->SetVisibility(bHardFalls ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		RespawnLabel->SetVisibility(bHardFalls ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		return Back;
	}
}

ALeeResultBus3DGameMode::ALeeResultBus3DGameMode()
{
	DefaultPawnClass = nullptr;
	FallbackWidgetClass = ULeeResultBus3DWidget::StaticClass();

	static ConstructorHelpers::FObjectFinder<USoundBase> BgmFinder(TEXT("/Game/BGM_SE/sb_solecism_Cue.sb_solecism_Cue"));
	if (BgmFinder.Succeeded())
	{
		ResultBgmCue = BgmFinder.Object;
	}
}

FString ALeeResultBus3DGameMode::MakeOptions(float Seconds, int32 Count, bool bHardFalls)
{
	return FString::Printf(TEXT("game=%s?ClimbSeconds=%d?FallCount=%d?HardFalls=%d"),
		*StaticClass()->GetPathName(), FMath::FloorToInt(Seconds), Count, bHardFalls ? 1 : 0);
}

void ALeeResultBus3DGameMode::StartPlay()
{
	Super::StartPlay();

	const int32 ParsedSeconds = UGameplayStatics::GetIntOption(OptionsString, TEXT("ClimbSeconds"), -1);
	const int32 ParsedCount = UGameplayStatics::GetIntOption(OptionsString, TEXT("FallCount"), -1);
	const bool bHasOptions = (ParsedSeconds >= 0 && ParsedCount >= 0);

	const int32 DisplaySeconds = bHasOptions ? ParsedSeconds : DefaultPreviewSeconds;
	const int32 DisplayCount = bHasOptions ? ParsedCount : DefaultPreviewCount;
	const bool bDisplayHardFalls = bHasOptions
		? (UGameplayStatics::GetIntOption(OptionsString, TEXT("HardFalls"), 1) != 0)
		: bDefaultPreviewHardFalls;

	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (PC)
	{
		if (ACameraActor* Cam = FindResultCamera())
		{
			PC->SetViewTarget(Cam);
		}

		// 既存の編集可能 WBP_ResultTicket を優先使用し、背景静止画だけ隠して 3D バスを透過表示する
		UClass* TicketClass = ResultTicketClass.LoadSynchronous();
		UUserWidget* TicketWidget = TicketClass ? CreateWidget<UUserWidget>(PC, TicketClass) : nullptr;
		if (UButton* TicketBack = TicketWidget ? ConfigureTicketFor3DScene(*TicketWidget, DisplaySeconds, DisplayCount, bDisplayHardFalls, true) : nullptr)
		{
			ActiveScreenWidget = TicketWidget;
			ActiveBackButton = TicketBack;
			TicketWidget->AddToViewport(10);
		}
		else if (FallbackWidgetClass)
		{
			UE_LOG(LogTemp, Warning, TEXT("WBP_ResultTicket unavailable in LV_Result_3D_Scene; falling back to ULeeResultBus3DWidget."));
			if (ULeeResultBus3DWidget* Fallback = CreateWidget<ULeeResultBus3DWidget>(PC, FallbackWidgetClass))
			{
				Fallback->SetResultData(DisplaySeconds, DisplayCount, bDisplayHardFalls);
				Fallback->AddToViewport(10);
				ActiveScreenWidget = Fallback;
				ActiveBackButton = Fallback->GetBackButton();
			}
		}

		PC->bShowMouseCursor = true;
		FInputModeUIOnly InputMode;
		if (UButton* BackBtn = ActiveBackButton.Get())
		{
			InputMode.SetWidgetToFocus(BackBtn->TakeWidget());
		}
		else if (ActiveScreenWidget)
		{
			InputMode.SetWidgetToFocus(ActiveScreenWidget->TakeWidget());
		}
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(InputMode);
	}

	if (ResultBgmCue && !ActiveBgmComponent)
	{
		ActiveBgmComponent = UGameplayStatics::SpawnSound2D(this, ResultBgmCue, ResultBgmVolume);
	}
}

bool ALeeResultBus3DGameMode::ApplyResultStats(int32 Seconds, int32 Count, bool bHardFalls)
{
	if (!ActiveScreenWidget)
	{
		return false;
	}
	if (ULeeResultBus3DWidget* Fallback = Cast<ULeeResultBus3DWidget>(ActiveScreenWidget))
	{
		Fallback->SetResultData(Seconds, Count, bHardFalls);
		return true;
	}
	return ConfigureTicketFor3DScene(*ActiveScreenWidget, Seconds, Count, bHardFalls, false) != nullptr;
}

ACameraActor* ALeeResultBus3DGameMode::FindResultCamera() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	ACameraActor* FirstCamera = nullptr;
	for (TActorIterator<ACameraActor> It(World); It; ++It)
	{
		ACameraActor* Cam = *It;
		if (!IsValid(Cam))
		{
			continue;
		}
		if (!FirstCamera)
		{
			FirstCamera = Cam;
		}
		if (!ResultCameraTag.IsNone() && Cam->ActorHasTag(ResultCameraTag))
		{
			return Cam;
		}
	}
	return FirstCamera;
}
// 2026.12.20 李奕勋 end
