// 2026.12.20 李奕勋 start
#include "Lee/Component/LeeResultMovieComponent.h"

#include "Blueprint/UserWidget.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "MediaPlayer.h"
#include "MediaTexture.h"

ULeeResultMovieComponent::ULeeResultMovieComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void ULeeResultMovieComponent::StartPreview(UUserWidget& Screen)
{
	auto* Canvas = Cast<UCanvasPanel>(Screen.GetRootWidget());
	UWidget* Ticket = Screen.GetWidgetFromName(TEXT("TicketPlacement"));
	auto* Slot = Ticket ? Cast<UCanvasPanelSlot>(Ticket->Slot) : nullptr;
	auto* Image = Canvas ? Cast<UImage>(Canvas->GetChildAt(0)) : nullptr;
	if (!Slot || !Image)
	{
		UE_LOG(LogTemp, Warning, TEXT("Result movie: ticket or backdrop missing."));
		return;
	}

	Placement = Ticket;
	Background = Image;
	Still = Image->GetBrush().GetResourceObject();
	// 2026.12.21 李奕勋 start
	StillColor = Image->GetColorAndOpacity();
	// 2026.12.21 李奕勋 end
	StillAnchors = Slot->GetAnchors();
	Player = NewObject<UMediaPlayer>(this);
	Player->PlayOnOpen = true;
	Player->SetLooping(true);
	Player->SetDesiredPlayerName(TEXT("ElectraPlayer"));
	Movie = NewObject<UMediaTexture>(this);
	Movie->NewStyleOutput = true;
	Movie->AutoClear = false;
	Movie->SetMediaPlayer(Player);
	Movie->UpdateResource();
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("Movies/ResultBus.mp4"));
	if (!Player->OpenFile(Path))
	{
		RestoreStill();
		return;
	}
	Image->SetRenderOpacity(0.f);
	Ticket->SetRenderOpacity(0.f);
	SetComponentTickEnabled(true);
}

void ULeeResultMovieComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTick)
{
	Super::TickComponent(DeltaTime, TickType, ThisTick);
	// 2026.12.21 李奕勋 start
	/** @brief 終了処理中に ElectraPlayer が閉じた場合は退避背景へ戻さない。 */
	if (IsEngineExitRequested())
	{
		SetComponentTickEnabled(false);
		return;
	}
	// 2026.12.21 李奕勋 end
	UImage* Image = Background.Get();
	UWidget* Ticket = Placement.Get();
	// 2026.12.20 李奕勋 start
	/** @brief 再生開始後に映像が予期せず閉じた場合も元の背景に戻す。 */
	// if (!Image || !Ticket || Player->HasError())
	if (!Image || !Ticket || Player->HasError() || (bShowingMovie && Player->IsClosed()))
	// 2026.12.20 李奕勋 end
	{
		RestoreStill();
		return;
	}

	if (!bShowingMovie)
	{
		WaitSeconds += DeltaTime;
		if (!Player->IsPlaying() || Movie->GetWidth() < 16 || Movie->GetHeight() < 16)
		{
			if (WaitSeconds >= 4.f)
			{
				RestoreStill();
			}
			return;
		}
		Image->SetBrushResourceObject(Movie);
		// 2026.12.21 李奕勋 start
		/** @brief 背景の暗色乗算を外し、動画を本来の色味で表示する。 */
		Image->SetColorAndOpacity(FLinearColor::White);
		// 2026.12.21 李奕勋 end
		CastChecked<UCanvasPanelSlot>(Ticket->Slot)->SetAnchors(FAnchors(.58333f, .53457f, .95833f, .94198f));
		bShowingMovie = true;
		UE_LOG(LogTemp, Display, TEXT("Result movie: %dx%d, loop=%d"), Movie->GetWidth(), Movie->GetHeight(), Player->IsLooping());
	}

	/** @brief 画面比率の違いは背景の端で吸収し、人物の縦横比を保つ。 */
	const FVector2D Size = Image->GetCachedGeometry().GetLocalSize();
	if (Size.X > 0 && Size.Y > 0)
	{
		const double Ratio = (16.0 / 9.0) * Size.Y / Size.X;
		Image->SetRenderScale(FVector2D(FMath::Max(1.0, Ratio), FMath::Max(1.0, 1.0 / Ratio)));
	}

	/** @brief 動画が一周しても乗車券を再入場させない。 */
	if (IntroSeconds < 1.6f)
	{
		IntroSeconds += DeltaTime;
		Image->SetRenderOpacity(FMath::Min(IntroSeconds / .24f, 1.f));
		const float Alpha = FMath::SmoothStep(.95f, 1.55f, IntroSeconds);
		Ticket->SetRenderOpacity(Alpha);
		Ticket->SetRenderTranslation(FVector2D(0.f, (1.f - Alpha) * 42.f));
	}
}

void ULeeResultMovieComponent::RestoreStill()
{
	SetComponentTickEnabled(false);
	Player->Close();
	if (UImage* Image = Background.Get())
	{
		Image->SetBrushResourceObject(Still);
		// 2026.12.21 李奕勋 start
		Image->SetColorAndOpacity(Still ? StillColor : FLinearColor(0.015f, 0.025f, 0.035f, 1.f));
		// 2026.12.21 李奕勋 end
		Image->SetRenderScale(FVector2D(1.f));
		Image->SetRenderOpacity(1.f);
	}
	if (UWidget* Ticket = Placement.Get())
	{
		if (auto* Slot = Cast<UCanvasPanelSlot>(Ticket->Slot))
		{
			Slot->SetAnchors(StillAnchors);
		}
		Ticket->SetRenderTranslation(FVector2D::ZeroVector);
		Ticket->SetRenderOpacity(1.f);
	}
	UE_LOG(LogTemp, Warning, TEXT("Result movie unavailable. Retaining the still backdrop."));
}

void ULeeResultMovieComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Player)
	{
		Player->Close();
	}
	Super::EndPlay(Reason);
}
// 2026.12.20 李奕勋 end
