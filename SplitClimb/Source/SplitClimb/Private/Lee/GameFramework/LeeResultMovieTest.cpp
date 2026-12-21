// 2026.12.20 李奕勋 start
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
// 2026.12.21 李奕勋 start
#include "Components/CanvasPanelSlot.h"
// 2026.12.21 李奕勋 end
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/GameplayStatics.h"
#include "Lee/GameFramework/LeeResultGameMode.h"
#include "MediaPlayer.h"
#include "MediaTexture.h"
#include "Misc/App.h"
#include "UnrealClient.h"

namespace LeeResultMovieTest
{
	/** @brief 動画の周回、乗車券の継続表示、タイトル復帰を確認する。 */
	class FCheckPreview : public IAutomationLatentCommand
	{
	public:
		explicit FCheckPreview(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(TEXT("Result movie did not loop and return to title in time."));
				return true;
			}
			UWorld* World = GEngine->GameViewport->GetWorld();
			if (!World || !World->HasBegunPlay())
			{
				return false;
			}
			if (bReturning)
			{
				return World->GetMapName() == TEXT("LV_Title_3D");
			}
			if (World->GetMapName() != TEXT("LV_Result"))
			{
				return false;
			}
			TArray<UUserWidget*> Screens;
			UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Screens, UUserWidget::StaticClass());
			if (Screens.Num() != 1)
			{
				return false;
			}
			UUserWidget* Screen = Screens[0];
			auto* Canvas = Cast<UCanvasPanel>(Screen->GetRootWidget());
			auto* Image = Canvas ? Cast<UImage>(Canvas->GetChildAt(0)) : nullptr;
			auto* Texture = Image ? Cast<UMediaTexture>(Image->GetBrush().GetResourceObject()) : nullptr;
			auto* Player = Texture ? Texture->GetMediaPlayer() : nullptr;
			// 2026.12.20 李奕勋 start
			/** @brief 動画が閉じた後に元の背景と乗車券が復元されることを確認する。 */
			if (bCheckingFallback)
			{
				if (Texture)
				{
					return false;
				}
				auto* Ticket = Screen->GetWidgetFromName(TEXT("TicketPlacement"));
				auto* ReturnButton = Cast<UButton>(Screen->GetWidgetFromName(TEXT("Button_BackToTitle")));
				// 2026.12.21 李奕勋 start
				/** @brief 旧静止画（Result）撤去後は、単色背景と元の乗車券アンカーへ安全に退避することを確認する。 */
				// Test.TestTrue(TEXT("Still backdrop restored"), Image && Image->GetBrush().GetResourceObject()
				// 	&& Image->GetRenderOpacity() == 1.f);
				const FLinearColor ExpectedFallbackColor(0.015f, 0.025f, 0.035f, 1.f);
				Test.TestTrue(TEXT("Solid fallback backdrop restored"), Image && !Image->GetBrush().GetResourceObject()
					&& Image->GetRenderOpacity() == 1.f
					&& Image->GetColorAndOpacity().Equals(ExpectedFallbackColor, 0.005f));
				const auto* TicketSlot = Ticket ? Cast<UCanvasPanelSlot>(Ticket->Slot) : nullptr;
				Test.TestTrue(TEXT("Fallback ticket anchors restored"), TicketSlot
					&& TicketSlot->GetAnchors().Minimum.X < 0.3f && TicketSlot->GetAnchors().Maximum.X < 0.8f);
				// 2026.12.21 李奕勋 end
				Test.TestTrue(TEXT("Fallback ticket visible"), Ticket && Ticket->GetRenderOpacity() == 1.f);
				if (!Test.TestTrue(TEXT("Fallback return button"), ReturnButton && ReturnButton->HasAnyUserFocus()
					&& ReturnButton->OnClicked.IsBound()))
				{
					return true;
				}
				bReturning = true;
				ReturnButton->OnClicked.Broadcast();
				return false;
			}
			// 2026.12.20 李奕勋 end
			if (!Player || !Player->IsPlaying())
			{
				if (World->GetTimeSeconds() > 6.f)
				{
					Test.AddError(TEXT("The preview backdrop is not playing."));
					return true;
				}
				return false;
			}
			const double Time = Player->GetTime().GetTotalSeconds();
			if (Time < LastTime - 5.)
			{
				bLooped = true;
			}
			LastTime = Time;
			if (!bLooped || Time < 1.0)
			{
				return false;
			}
			UWidget* Placement = Screen->GetWidgetFromName(TEXT("TicketPlacement"));
			auto* Back = Cast<UButton>(Screen->GetWidgetFromName(TEXT("Button_BackToTitle")));
			auto* Duration = Cast<UTextBlock>(Screen->GetWidgetFromName(TEXT("Txt_ResultTime")));
			auto* Count = Cast<UTextBlock>(Screen->GetWidgetFromName(TEXT("Txt_FallCount")));
			Test.TestTrue(TEXT("Still playing after loop"), Player->IsLooping());
			Test.TestTrue(TEXT("Ticket remains visible"), Placement && Placement->GetRenderOpacity() == 1.f);
			Test.TestTrue(TEXT("Time preserved"), Duration && Duration->GetText().ToString() == TEXT("08:42"));
			Test.TestTrue(TEXT("Count preserved"), Count && Count->GetText().ToString() == TEXT("4"));
			if (!Test.TestTrue(TEXT("Back button focus"), Back && Back->HasAnyUserFocus() && Back->OnClicked.IsBound()))
			{
				return true;
			}
			// 2026.12.20 李奕勋 start
			// bReturning = true;
			// Back->OnClicked.Broadcast();
			/** @brief ファイルを変更せずに再生中の切断を再現する。 */
			bCheckingFallback = true;
			Player->Close();
			// 2026.12.20 李奕勋 end
			return false;
		}

	private:
		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 50.;
		double LastTime = 0.;
		bool bLooped = false;
		// 2026.12.20 李奕勋 start
		bool bCheckingFallback = false;
		// 2026.12.20 李奕勋 end
		bool bReturning = false;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeeResultMovieTest, "SplitClimb.Result.Movie",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

/** @brief 独立ゲームの試写モードで、固定スコアを実際の遷移経路に渡す。 */
bool FLeeResultMovieTest::RunTest(const FString& Parameters)
{
	if (!GEngine->GameViewport || !FApp::CanEverRender() || GIsEditor)
	{
		AddError(TEXT("Run the result movie test in a rendered standalone game."));
		return false;
	}
	UGameplayStatics::OpenLevel(GEngine->GameViewport->GetWorld(), TEXT("/Game/Maps/LV_Result"), true,
		// 2026.12.20 李奕勋 start
		// ALeeResultGameMode::MakeOptions(522.f, 4, true) + TEXT("?BusPreview=1"));
		ALeeResultGameMode::MakeOptions(522.f, 4, true));
		// 2026.12.20 李奕勋 end
	ADD_LATENT_AUTOMATION_COMMAND(LeeResultMovieTest::FCheckPreview(*this));
	return true;
}

#endif
// 2026.12.20 李奕勋 end
