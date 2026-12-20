// 2026.12.19 李奕勋 start
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Components/AudioComponent.h"
#include "Components/Button.h"
// 2026.12.20 李奕勋 start
#include "Components/CanvasPanel.h"
#include "Components/Image.h"
#include "MediaPlayer.h"
#include "MediaTexture.h"
// 2026.12.20 李奕勋 end
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Ku/UI/KuTitleWidget.h"
#include "Lee/Actor/LeeClimbFallZone.h"
// 2026.12.19 李奕勋 start
#include "Lee/Actor/LeeClimbGoalZone.h"
#include "Lee/GameFramework/LeeResultGameMode.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
// 2026.12.19 李奕勋 end
#include "Lee/GameFramework/LeeClimbGameMode.h"
#include "Lee/UI/LeeMainHUDWidget.h"
#include "Lee/UI/LeeResultWidget.h"
#include "Sound/SoundBase.h"
#include "Tanimura/Actor/ClimbCharacter.h"
#include "Tanimura/Component/HandComponent.h"

namespace LeeClimbModeTest
{
	/** @brief 現在のビューポートに一つだけ表示されている対象を取得する。 */
	template<typename T>
	T* FindScreen(UWorld* World)
	{
		TArray<UUserWidget*> Screens;
		UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Screens, T::StaticClass());
		return Screens.Num() == 1 ? Cast<T>(Screens[0]) : nullptr;
	}

	/** @brief 実際のボタンに登録された処理を呼び出す。 */
	bool Click(UUserWidget* Screen, FName Name)
	{
		UButton* Button = Screen ? Cast<UButton>(Screen->GetWidgetFromName(Name)) : nullptr;
		if (!Button || !Button->OnClicked.IsBound())
		{
			return false;
		}
		Button->OnClicked.Broadcast();
		return true;
	}

	/** @brief 登攀開始時の字幕および音声デバイス上のステージ曲を確認する。 */
	void CheckOpening(FAutomationTestBase& Test, ALeeClimbGameMode& Mode, ULeeMainHUDWidget* HUD)
	{
		auto* Subtitle = HUD ? Cast<UUserWidget>(HUD->GetWidgetFromName(TEXT("SubtitleWidget"))) : nullptr;
		auto* Text = Subtitle ? Cast<UTextBlock>(Subtitle->GetWidgetFromName(TEXT("Txt_Subtitle"))) : nullptr;
		Test.TestTrue(TEXT("Opening subtitle"), Text && Subtitle->IsVisible() && !Text->GetText().IsEmpty());

		const ULeeStageAudioConfig* Config = Mode.GetStageAudioConfig();
		if (Test.TestTrue(TEXT("Stage music assigned"), Config && Config->DefaultStageBgm))
		{
			if (!Mode.GetWorld()->GetAudioDeviceRaw())
			{
				Test.AddInfo(TEXT("No audio device. Playback not verified."));
				return;
			}
			TInlineComponentArray<UAudioComponent*> Tracks(&Mode);
			const bool bPlaying = Tracks.ContainsByPredicate([Config](UAudioComponent* Track)
			{
				return Track->GetSound() == Config->DefaultStageBgm && Track->IsPlaying();
			});
			Test.TestTrue(TEXT("Stage music playing"), bPlaying);
		}
	}

	/** @brief 左右で違う方向を入力し、トリガーとキーの解放も検証する。 */
	void SendInput(UWorld* World, bool bSolo, bool bKeyboard, bool bPressed)
	{
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const int32 Index = bSolo ? 0 : Side;
			APlayerController* PC = UGameplayStatics::GetPlayerController(World, Index);
			const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(Index);
			auto Key = [&](FKey Button)
			{
				PC->InputKey(FInputKeyEventArgs(nullptr, Device, Button, bPressed ? IE_Pressed : IE_Released,
					bPressed ? 1.f : 0.f, false, FPlatformTime::Cycles64()));
			};
			if (bKeyboard)
			{
				Key(Side ? EKeys::Left : EKeys::D);
				Key(Side ? EKeys::RightControl : EKeys::SpaceBar);
			}
			else
			{
				const FKey Stick = bSolo && Side ? EKeys::Gamepad_RightX : EKeys::Gamepad_LeftX;
				PC->InputKey(FInputKeyEventArgs(nullptr, Device, Stick, bPressed ? (Side ? -1.f : 1.f) : 0.f,
					World->GetDeltaSeconds(), 1, FPlatformTime::Cycles64()));
				Key(Side ? EKeys::Gamepad_RightTrigger : EKeys::Gamepad_LeftTrigger);
			}
		}
	}

	/** @brief 同じゲームインスタンスで二人、一人、二人の順に開始・復帰・クリアを繰り返す。 */
	class FPlayRounds final : public IAutomationLatentCommand
	{
	public:
		explicit FPlayRounds(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(FString::Printf(TEXT("Round %d timed out at step %d"), Round, int32(Step)));
				return true;
			}
			UWorld* World = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
			if (!World || !World->HasBegunPlay() || World->GetTimeSeconds() < 0.25f)
			{
				return false;
			}
			const bool bSolo = Round == 1;
			const int32 Players = World->GetGameInstance()->GetNumLocalPlayers();
			if (Step == EStep::Title)
			{
				if (World->GetMapName() != TEXT("LV_Title_3D"))
				{
					return false;
				}
				// 2026.12.19 李奕勋 start
				// if (!Test.TestEqual(TEXT("Title player count"), Players, 1) || Round == 3)
				if (!Test.TestEqual(TEXT("Title player count"), Players, 1) || Round == 4)
				{
					return true;
				}
				if (Round == 3)
				{
					Step = EStep::Approach;
					UGameplayStatics::OpenLevel(World, TEXT("/Game/Maps/LV_ClimbFlowZonesTest"));
					return false;
				}
				// 2026.12.19 李奕勋 end
				Step = EStep::Press;
				return !Test.TestTrue(TEXT("Title button"), Click(FindScreen<UKuTitleWidget>(World),
					bSolo ? TEXT("Btn_SinglePlayer") : TEXT("Btn_StartGame")));
			}
			// 2026.12.19 李奕勋 start
			if (Step == EStep::Result)
			{
				if (World->GetMapName() != TEXT("LV_Result"))
				{
					return false;
				}
				// 2026.12.20 李奕勋 start
				/** @brief 通常のクリア経路で動画が再生され、乗車券の入場が完了するまで待つ。 */
				if (FApp::CanEverRender())
				{
					auto* Result = FindScreen<UUserWidget>(World);
					auto* Canvas = Result ? Cast<UCanvasPanel>(Result->GetRootWidget()) : nullptr;
					auto* Image = Canvas ? Cast<UImage>(Canvas->GetChildAt(0)) : nullptr;
					auto* Texture = Image ? Cast<UMediaTexture>(Image->GetBrush().GetResourceObject()) : nullptr;
					auto* Player = Texture ? Texture->GetMediaPlayer() : nullptr;
					auto* Ticket = Result ? Result->GetWidgetFromName(TEXT("TicketPlacement")) : nullptr;
					if (!Player || !Player->IsPlaying() || !Ticket || Ticket->GetRenderOpacity() < 1.f)
					{
						if (World->GetTimeSeconds() < 7.f)
						{
							return false;
						}
						Test.AddError(FString::Printf(TEXT("Round %d: missing default result movie or visible ticket."), Round));
						return true;
					}
				}
				// 2026.12.20 李奕勋 end
				Test.TestNotNull(TEXT("Result mode"), World->GetAuthGameMode<ALeeResultGameMode>());
				Test.TestEqual(TEXT("Result player count"), Players, 1);
				auto* Screen = FindScreen<UUserWidget>(World);
				if (!Test.TestNotNull(TEXT("Single result screen"), Screen))
				{
					return true;
				}
				auto* Time = Cast<UTextBlock>(Screen->GetWidgetFromName(TEXT("Txt_ResultTime")));
				auto* Count = Cast<UTextBlock>(Screen->GetWidgetFromName(TEXT("Txt_FallCount")));
				auto* Back = Cast<UButton>(Screen->GetWidgetFromName(TEXT("Button_BackToTitle")));
				// 2026.12.20 李奕勋 start
				/** @brief 旧画面への意図しない退避と集計ラベルの取り違えを検出する。 */
				Test.TestNotNull(TEXT("Ticket layout"), Screen->GetWidgetFromName(TEXT("TicketPlacement")));
				const auto* FallLabel = Cast<UTextBlock>(Screen->GetWidgetFromName(TEXT("Txt_FallCountLabel")));
				const auto* RespawnLabel = Cast<UTextBlock>(Screen->GetWidgetFromName(TEXT("Txt_RespawnCountLabel")));
				Test.TestTrue(TEXT("Tower fall label"), FallLabel && FallLabel->IsVisible() == (Round != 3)
					&& FallLabel->GetText().ToString() == TEXT("落下回数"));
				Test.TestTrue(TEXT("Flow respawn label"), RespawnLabel && RespawnLabel->IsVisible() == (Round == 3)
					&& RespawnLabel->GetText().ToString() == TEXT("復帰回数"));
				// 2026.12.20 李奕勋 end
				Test.TestTrue(TEXT("Frozen time"), Time && Time->GetText().ToString() == ExpectedTime);
				Test.TestTrue(TEXT("Stage count"), Count && Count->GetText().ToString() == ExpectedCount);
				Test.TestTrue(TEXT("Return button focus"), Back && Back->HasAnyUserFocus());
				const UWidget* Stats = Screen->GetWidgetFromName(TEXT("ResultStats"));
				if (Back && Test.TestNotNull(TEXT("Result stats"), Stats) && GIsClient && FApp::CanEverRender())
				{
					const auto PanelRect = Stats->GetCachedGeometry().GetRenderBoundingRect();
					const auto ButtonRect = Back->GetCachedGeometry().GetRenderBoundingRect();
					const auto ScreenRect = Screen->GetCachedGeometry().GetRenderBoundingRect();
					Test.TestTrue(TEXT("Stats above return button"), PanelRect.Bottom < ButtonRect.Top);
					Test.TestTrue(TEXT("Stats visible"), PanelRect.Left >= ScreenRect.Left && PanelRect.Right <= ScreenRect.Right
						&& PanelRect.GetSize().Y > 0 && ButtonRect.Bottom <= ScreenRect.Bottom && ButtonRect.GetSize().Y > 0);
				}
				Test.AddInfo(FString::Printf(TEXT("Round %d result %s / %s"), Round, *ExpectedTime, *ExpectedCount));
				if (FParse::Param(FCommandLine::Get(), TEXT("LeeResultShot")))
				{
					FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("LeeResult%d"), Round), true, true);
					Step = EStep::Return;
					return false;
				}
				Step = EStep::Return;
			}
			if (Step == EStep::Return)
			{
				if (FScreenshotRequest::IsScreenshotRequested())
				{
					return false;
				}
				bRespawned = false;
				++Round;
				Step = EStep::Title;
				return !Test.TestTrue(TEXT("Return button"), Click(FindScreen<UUserWidget>(World), TEXT("Button_BackToTitle")));
			}
			// if (World->GetMapName() != TEXT("LV_ReleaseMechanicsTest"))
			if (World->GetMapName() != (Round == 3 ? TEXT("LV_ClimbFlowZonesTest") : TEXT("LV_ReleaseMechanicsTest")))
			// 2026.12.19 李奕勋 end
			{
				return false;
			}
			auto* Mode = World->GetAuthGameMode<ALeeClimbGameMode>();
			auto* Pawn = Cast<AClimbCharacter>(UGameplayStatics::GetPlayerPawn(World, 0));
			if (!Test.TestNotNull(TEXT("Climb mode"), Mode) || !Test.TestNotNull(TEXT("Climber"), Pawn))
			{
				return true;
			}
			switch (Step)
			{
			case EStep::Press:
			{
				if (bRespawned && Mode->TotalFallCount == 0 && World->GetTimeSeconds() < FallDeadline)
				{
					return false;
				}
				int32 Count = 0;
				for (TActorIterator<AClimbCharacter> It(World); It; ++It)
				{
					++Count;
				}
				Test.TestEqual(TEXT("One shared climber"), Count, 1);
				Test.TestEqual(TEXT("Mode class"), Mode->GetClass()->GetName(),
					FString(bSolo ? TEXT("BP_SinglePlayerGameMode_C") : TEXT("BP_ReleaseTestGameMode_C")));
				Test.TestEqual(TEXT("Pawn class"), Pawn->GetClass()->GetName(),
					FString(bSolo ? TEXT("BP_SinglePlayerClimber_C") : TEXT("BP_ExoWheelchairClimber_C")));
				auto* HUD = FindScreen<ULeeMainHUDWidget>(World);
				Test.TestNotNull(TEXT("Main HUD"), HUD);
				if (!bRespawned)
				{
					CheckOpening(Test, *Mode, HUD);
				}
				Test.TestTrue(TEXT("Climb timer"), Mode->GetElapsedClimbSeconds() > 0.f);
				Test.TestEqual(TEXT("Respawn count"), Mode->TotalFallCount, bRespawned ? 1 : 0);
				if (!Test.TestEqual(TEXT("Local players"), Players, bSolo ? 1 : 2)
					|| (!bSolo && !Test.TestNotNull(TEXT("Right controller"), UGameplayStatics::GetPlayerController(World, 1))))
				{
					return true;
				}
				SendInput(World, bSolo, bSolo && !bRespawned, true);
				Step = EStep::Held;
				break;
			}
			case EStep::Held:
				Test.TestTrue(TEXT("Left hand moves right"), Pawn->GetLeftHand()->GetMoveInput().X > 0.5);
				Test.TestTrue(TEXT("Right hand moves left"), Pawn->GetRightHand()->GetMoveInput().X < -0.5);
				Test.TestTrue(TEXT("Left held"), Pawn->GetLeftHand()->IsGrabHeld());
				Test.TestTrue(TEXT("Right held"), Pawn->GetRightHand()->IsGrabHeld());
				SendInput(World, bSolo, bSolo && !bRespawned, false);
				Step = EStep::Released;
				break;
			case EStep::Released:
				for (UHandComponent* Hand : {Pawn->GetLeftHand(), Pawn->GetRightHand()})
				{
					Test.TestFalse(TEXT("Grab released"), Hand->IsGrabHeld());
					Test.TestTrue(TEXT("Motion stopped"), Hand->GetMoveInput().IsNearlyZero());
				}
				if (!bRespawned)
				{
					/** @brief 開始地点を空け、実際の場外判定から復帰させる。 */
					TActorIterator<ALeeClimbFallZone> Zone(World);
					if (!Test.TestTrue(TEXT("Fall zone exists"), bool(Zone)))
					{
						return true;
					}
					Pawn->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
					Pawn->GetCharacterMovement()->Velocity.Z = -100.f;
					Pawn->SetActorLocation(Zone->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
					FallDeadline = World->GetTimeSeconds() + 5.f;
					bRespawned = true;
					Step = EStep::Press;
					break;
				}
				// 2026.12.19 李奕勋 start
				// Mode->NotifyGoalReached(Pawn);
				Step = EStep::Approach;
				break;
			case EStep::Approach:
			{
				/** @brief 異なる記録で前回値の混入と集計対象の取り違えを検出する。 */
				if (Mode->GetElapsedClimbSeconds() < Round * 1.2f)
				{
					return false;
				}
				Test.TestEqual(TEXT("Physical tower rules"), Mode->bPhysicalTowerFalls, Round != 3);
				if (Round == 3)
				{
					Mode->TotalFallCount = 7;
				}
				Mode->HardFallCount = Round * 2;
				TActorIterator<ALeeClimbGoalZone> Goal(World);
				if (!Test.TestTrue(TEXT("Goal exists"), bool(Goal)))
				{
					return true;
				}
				Pawn->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
				Pawn->SetActorLocation(Goal->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
				Step = EStep::Goal;
				break;
			}
			case EStep::Goal:
				if (Mode->MatchPhase != ELeeMatchPhase::StageCleared)
				{
					return false;
				}
				Test.TestFalse(TEXT("Input after goal"), Pawn->InputEnabled());
				// bRespawned = false;
				// ++Round;
				// Step = EStep::Title;
				// return !Test.TestTrue(TEXT("Return button"), Click(FindScreen<ULeeResultWidget>(World), TEXT("Btn_ReturnToTitle")));
				Test.TestNull(TEXT("No in-stage result"), FindScreen<ULeeResultWidget>(World));
				ExpectedTime = ULeeResultWidget::FormatTimeMMSS(Mode->GetElapsedClimbSeconds()).ToString();
				ExpectedCount = FText::AsNumber(Round == 3 ? Mode->TotalFallCount : Mode->HardFallCount).ToString();
				Mode->NotifyGoalReached(Pawn);
				Step = EStep::Result;
				break;
				// 2026.12.19 李奕勋 end
			default:
				break;
			}
			return false;
		}

	private:
		// 2026.12.19 李奕勋 start
		// enum class EStep { Title, Press, Held, Released };
		enum class EStep { Title, Press, Held, Released, Approach, Goal, Result, Return };
		FString ExpectedTime;
		FString ExpectedCount;
		// 2026.12.19 李奕勋 end
		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 120.0;
		double FallDeadline = 0.0;
		EStep Step = EStep::Title;
		int32 Round = 0;
		bool bRespawned = false;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeeClimbModeTest, "SplitClimb.Title.ModeTravel",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

/** @brief 独立ゲームでタイトルから切替テストを実行する。 */
bool FLeeClimbModeTest::RunTest(const FString& Parameters)
{
	if (!GEngine->GameViewport || !GEngine->GameViewport->GetWorld()
		|| GEngine->GameViewport->GetWorld()->GetMapName() != TEXT("LV_Title_3D"))
	{
		AddError(TEXT("Launch the standalone game on LV_Title_3D."));
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(LeeClimbModeTest::FPlayRounds(*this));
	return true;
}

#endif
// 2026.12.19 李奕勋 end
