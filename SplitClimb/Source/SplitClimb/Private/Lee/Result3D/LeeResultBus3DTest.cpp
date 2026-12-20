// 2026.12.20 李奕勋 start
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Lee/Result3D/LeeResultBus3DActor.h"
#include "Lee/Result3D/LeeResultBus3DGameMode.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace LeeResultBus3DTest
{
	// 2026.12.20 李奕勋 start
	/** @brief 集計種別に対応する見出しだけが表示されているか確認する。 */
	bool HasExpectedLabels(UUserWidget& Screen, bool bHardFalls)
	{
		const UWidget* Fall = Screen.GetWidgetFromName(TEXT("Txt_FallCountLabel"));
		const UWidget* Respawn = Screen.GetWidgetFromName(TEXT("Txt_RespawnCountLabel"));
		return Fall && Respawn && Fall->IsVisible() == bHardFalls && Respawn->IsVisible() != bHardFalls;
	}
	// 2026.12.20 李奕勋 end

	/** @brief 3D リザルトレベルの WBP 乗車券・骨格アニメ・フォーカス・12 秒連番撮影・タイトル復帰を検証する。 */
	class FVerifyAndCaptureBus3D final : public IAutomationLatentCommand
	{
	public:
		explicit FVerifyAndCaptureBus3D(FAutomationTestBase& InTest)
			: Test(InTest)
		{
			bCaptureFrames = FParse::Param(FCommandLine::Get(), TEXT("CaptureBus3DFrames"));
			FParse::Value(FCommandLine::Get(), TEXT("CaptureBus3DFps="), CaptureFps);
			FParse::Value(FCommandLine::Get(), TEXT("CaptureBus3DCount="), TotalFrames);
			CaptureFps = FMath::Clamp(CaptureFps, 10, 60);
			TotalFrames = FMath::Clamp(TotalFrames, 1, 360);
		}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("Result3D test timed out at phase %d (frame %d/%d)"), int32(Phase), CurrentFrame, TotalFrames));
				return true;
			}

			UWorld* World = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
			if (!World || !World->HasBegunPlay())
			{
				return false;
			}

			if (FScreenshotRequest::IsScreenshotRequested())
			{
				return false;
			}

			ALeeResultBus3DGameMode* GM = World->GetAuthGameMode<ALeeResultBus3DGameMode>();
			ALeeResultBus3DActor* BusActor = nullptr;
			for (TActorIterator<ALeeResultBus3DActor> It(World); It; ++It)
			{
				BusActor = *It;
				break;
			}

			if (Phase == EPhase::WaitForScene)
			{
				if (World->GetMapName() != TEXT("LV_Result_3D_Scene") || World->GetTimeSeconds() < 0.65f)
				{
					return false;
				}

				Test.TestNotNull(TEXT("Result3D GameMode active"), GM);
				Test.TestNotNull(TEXT("Result3D BusActor exists"), BusActor);
				if (BusActor)
				{
					// 2026.12.20 李奕勋 start
					Test.TestTrue(TEXT("Skeletal passenger animation required"), BusActor->IsUsingSkeletalPassengerAnimation());
					// 2026.12.20 李奕勋 end
					Test.AddInfo(FString::Printf(TEXT("Hero skeletal animation active: %s"),
						BusActor->IsUsingSkeletalPassengerAnimation() ? TEXT("true") : TEXT("false")));
				}

				TArray<UUserWidget*> Widgets;
				UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Widgets, UUserWidget::StaticClass());
				Test.TestEqual(TEXT("Single Result3D widget"), Widgets.Num(), 1);

				UUserWidget* Screen = Widgets.Num() == 1 ? Widgets[0] : nullptr;
				if (!Test.TestNotNull(TEXT("Result ticket widget active"), Screen))
				{
					return true;
				}

				// 2026.12.20 李奕勋 start
				/** @brief 背景や見出しが欠けた場合は検証を成功させない。 */
				Test.TestTrue(TEXT("Tower label only"), HasExpectedLabels(*Screen, true));
				// WBP_ResultTicket の背景画像が隠れて 3D バスが透過表示されていることを確認する
				if (UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(Screen->GetRootWidget()))
				{
					if (UImage* BgImg = Cast<UImage>(RootCanvas->GetChildAt(0)))
					{
						Test.TestEqual(TEXT("Ticket still backdrop collapsed"), BgImg->GetVisibility(), ESlateVisibility::Collapsed);
					}
					else
					{
						Test.AddError(TEXT("Missing ticket backdrop image."));
					}
				}
				else
				{
					Test.AddError(TEXT("Missing ticket canvas."));
				}
				// 2026.12.20 李奕勋 end

				auto* TimeText = Cast<UTextBlock>(Screen->GetWidgetFromName(TEXT("Txt_ResultTime")));
				auto* FallText = Cast<UTextBlock>(Screen->GetWidgetFromName(TEXT("Txt_FallCount")));
				auto* BackBtn = Cast<UButton>(Screen->GetWidgetFromName(TEXT("Button_BackToTitle")));
				const UWidget* TicketPlacement = Screen->GetWidgetFromName(TEXT("TicketPlacement"));

				Test.TestTrue(TEXT("Time text populated"), TimeText && TimeText->GetText().ToString() == TEXT("08:42"));
				Test.TestTrue(TEXT("Fall count populated"), FallText && FallText->GetText().ToString() == TEXT("4"));
				Test.TestTrue(TEXT("Back button focused"), BackBtn && BackBtn->HasAnyUserFocus());
				Test.TestNotNull(TEXT("TicketPlacement exists"), TicketPlacement);

				if (BackBtn && TicketPlacement && GIsClient && FApp::CanEverRender())
				{
					const FSlateRect TicketRect = TicketPlacement->GetCachedGeometry().GetRenderBoundingRect();
					const FSlateRect ButtonRect = BackBtn->GetCachedGeometry().GetRenderBoundingRect();
					const FSlateRect ScreenRect = Screen->GetCachedGeometry().GetRenderBoundingRect();
					Test.TestTrue(TEXT("Ticket inside viewport"), TicketRect.Left >= ScreenRect.Left && TicketRect.Right <= ScreenRect.Right
						&& TicketRect.Top >= ScreenRect.Top && TicketRect.Bottom <= ScreenRect.Bottom && TicketRect.GetSize().Y > 0.f);
					Test.TestTrue(TEXT("Return button visible"), ButtonRect.GetSize().X > 0.f && ButtonRect.GetSize().Y > 0.f);
				}

				if (GM)
				{
					GM->ApplyResultStats(522, 4, true);
				}
				if (BusActor)
				{
					BusActor->SetActorTickEnabled(false);
					BusActor->SetSimulationTime(1.5f);
				}
				Phase = EPhase::ShotTower;
				return false;
			}

			if (Phase == EPhase::ShotTower)
			{
				const FString ShotPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Result3DCapture/Result3D_Tower.png"));
				FScreenshotRequest::RequestScreenshot(ShotPath, true, false);
				Phase = EPhase::PrepFlow;
				return false;
			}

			if (Phase == EPhase::PrepFlow)
			{
				if (GM)
				{
					GM->ApplyResultStats(185, 7, false);
				}
				Phase = EPhase::ShotFlow;
				return false;
			}

			if (Phase == EPhase::ShotFlow)
			{
				// 2026.12.20 李奕勋 start
				/** @brief 撮影直前にフロー用の時間、復帰回数、見出しへの切り替えを検証する。 */
				UUserWidget* Screen = GM ? GM->GetActiveScreenWidget() : nullptr;
				if (!Test.TestNotNull(TEXT("Flow ticket active"), Screen))
				{
					return true;
				}
				const auto* Time = Cast<UTextBlock>(Screen->GetWidgetFromName(TEXT("Txt_ResultTime")));
				const auto* Count = Cast<UTextBlock>(Screen->GetWidgetFromName(TEXT("Txt_FallCount")));
				Test.TestTrue(TEXT("Flow time updated"), Time && Time->GetText().ToString() == TEXT("03:05"));
				Test.TestTrue(TEXT("Flow respawn count updated"), Count && Count->GetText().ToString() == TEXT("7"));
				Test.TestTrue(TEXT("Flow label only"), HasExpectedLabels(*Screen, false));
				// 2026.12.20 李奕勋 end
				const FString ShotPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Result3DCapture/Result3D_Flow.png"));
				FScreenshotRequest::RequestScreenshot(ShotPath, true, false);
				Phase = EPhase::RestoreTower;
				return false;
			}

			if (Phase == EPhase::RestoreTower)
			{
				if (GM)
				{
					GM->ApplyResultStats(522, 4, true);
				}
				Phase = bCaptureFrames ? EPhase::PrepareFrame : EPhase::TriggerReturn;
				return false;
			}

			if (Phase == EPhase::PrepareFrame)
			{
				if (CurrentFrame >= TotalFrames)
				{
					Phase = EPhase::TriggerReturn;
					return false;
				}
				if (BusActor)
				{
					BusActor->SetSimulationTime(static_cast<float>(CurrentFrame) / static_cast<float>(CaptureFps));
				}
				Phase = EPhase::RequestFrame;
				return false;
			}

			if (Phase == EPhase::RequestFrame)
			{
				const FString FramePath = FPaths::Combine(
					FPaths::ProjectSavedDir(),
					FString::Printf(TEXT("Result3DCapture/Frames/frame_%04d.png"), CurrentFrame));
				FScreenshotRequest::RequestScreenshot(FramePath, true, false);
				++CurrentFrame;
				Phase = EPhase::PrepareFrame;
				return false;
			}

			if (Phase == EPhase::TriggerReturn)
			{
				UUserWidget* Screen = GM ? GM->GetActiveScreenWidget() : nullptr;
				UButton* BackBtn = Screen ? Cast<UButton>(Screen->GetWidgetFromName(TEXT("Button_BackToTitle"))) : nullptr;
				if (!Test.TestTrue(TEXT("Return button clickable"), BackBtn && BackBtn->OnClicked.IsBound()))
				{
					return true;
				}
				BackBtn->OnClicked.Broadcast();
				Phase = EPhase::WaitForTitle;
				return false;
			}

			if (Phase == EPhase::WaitForTitle)
			{
				if (World->GetMapName() != TEXT("LV_Title_3D"))
				{
					return false;
				}
				Test.AddInfo(TEXT("Returned cleanly from LV_Result_3D_Scene to LV_Title_3D."));
				return true;
			}

			return false;
		}

	private:
		enum class EPhase : uint8
		{
			WaitForScene,
			ShotTower,
			PrepFlow,
			ShotFlow,
			RestoreTower,
			PrepareFrame,
			RequestFrame,
			TriggerReturn,
			WaitForTitle
		};

		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 360.0;
		EPhase Phase = EPhase::WaitForScene;
		bool bCaptureFrames = false;
		int32 CaptureFps = 24;
		int32 TotalFrames = 288;
		int32 CurrentFrame = 0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeeResultBus3DVerifyTest, "SplitClimb.Result3D.CaptureAndVerify",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

/** @brief 独立ゲームで 3D バスリザルトレベルの検証と 12 秒連番キャプチャを実行する。 */
bool FLeeResultBus3DVerifyTest::RunTest(const FString& Parameters)
{
	if (!GEngine || !GEngine->GameViewport || !GEngine->GameViewport->GetWorld())
	{
		AddError(TEXT("Launch standalone game on /Game/Maps/LV_Result_3D_Scene."));
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(LeeResultBus3DTest::FVerifyAndCaptureBus3D(*this));
	return true;
}

#endif
// 2026.12.20 李奕勋 end
