// 2026.12.18 Ku start
#include "Ku/GameFramework/KuTitleGameMode.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Components/AudioComponent.h"
#include "Components/Button.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Ku/Actor/KuTitleBackdropActor.h"
#include "Ku/UI/KuTitleWidget.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

/** @brief タイトル専用の既定クラスと BGM アセットを初期化する。 */
AKuTitleGameMode::AKuTitleGameMode()
{
	DefaultPawnClass = nullptr;
	TitleWidgetClass = UKuTitleWidget::StaticClass();

	static ConstructorHelpers::FObjectFinder<USoundBase> BgmFinder(TEXT("/Game/BGM_SE/InThisMoment_Cue.InThisMoment_Cue"));
	if (BgmFinder.Succeeded())
	{
		TitleBgmCue = BgmFinder.Object;
	}
}

/** @brief 固定カメラ視点・背景板整列・UI専用操作・BGM 再生を初期化する。 */
void AKuTitleGameMode::BeginPlay()
{
	Super::BeginPlay();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	ACameraActor* TitleCamera = FindTitleCamera();
	for (TActorIterator<AKuTitleBackdropActor> It(World); It; ++It)
	{
		if (IsValid(*It))
		{
			It->AlignToTargetCamera();
		}
	}

	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (PC)
	{
		if (TitleCamera)
		{
			PC->SetViewTarget(TitleCamera);
		}

		if (TitleWidgetClass)
		{
			ActiveTitleWidget = CreateWidget<UUserWidget>(PC, TitleWidgetClass);
			if (ActiveTitleWidget)
			{
				ActiveTitleWidget->AddToViewport(10);
			}
		}

		PC->bShowMouseCursor = true;
		FInputModeUIOnly InputMode;
		if (UKuTitleWidget* KuTitle = Cast<UKuTitleWidget>(ActiveTitleWidget))
		{
			if (UButton* DefaultBtn = KuTitle->GetDefaultFocusButton())
			{
				InputMode.SetWidgetToFocus(DefaultBtn->TakeWidget());
			}
			else
			{
				InputMode.SetWidgetToFocus(KuTitle->TakeWidget());
			}
		}
		else if (ActiveTitleWidget)
		{
			InputMode.SetWidgetToFocus(ActiveTitleWidget->TakeWidget());
		}
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(InputMode);
	}

	if (TitleBgmCue && !ActiveBgmComponent)
	{
		ActiveBgmComponent = UGameplayStatics::SpawnSound2D(this, TitleBgmCue, TitleBgmVolume);
	}
}

/** @brief タグ一致を優先してタイトル画面用の固定カメラを検索する。 */
ACameraActor* AKuTitleGameMode::FindTitleCamera() const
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
		if (!TitleCameraTag.IsNone() && Cam->ActorHasTag(TitleCameraTag))
		{
			return Cam;
		}
	}
	return FirstCamera;
}
// 2026.12.18 Ku end
