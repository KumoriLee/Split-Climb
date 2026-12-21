// 2026.12.21 李奕勋 start
#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Tanimura/Actor/ClimbCharacter.h"
#include "Tanimura/Component/HandComponent.h"
#include "Tanimura/Data/ClimbSettings.h"

namespace LeeClimbGrabStabilityTest
{
	/** @brief 地面付近で掴んだ状態の上下振動および着地再掴み遷移をフレーム単位で検証する。 */
	class FNearGroundGrabCheck final : public IAutomationLatentCommand
	{
	public:
		explicit FNearGroundGrabCheck(FAutomationTestBase& InTest) : Test(InTest) {}

		bool Update() override
		{
			UWorld* World = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
			AClimbCharacter* Pawn = (World && World->HasBegunPlay())
				? Cast<AClimbCharacter>(UGameplayStatics::GetPlayerPawn(World, 0))
				: nullptr;

			if (FPlatformTime::Seconds() > Deadline)
			{
				Test.AddError(TEXT("Near-ground grab stability test timed out."));
				Cleanup(Pawn);
				return true;
			}

			if (!Pawn || !Pawn->GetLeftHand() || !Pawn->GetRightHand() || !Pawn->GetMesh())
			{
				return false;
			}

			if (!bSavedTickOption)
			{
				SavedTickOption = Pawn->GetMesh()->VisibilityBasedAnimTickOption;
				bSavedTickOption = true;
			}
			Pawn->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

			if (Phase == EPhase::Warmup)
			{
				if (++Frame < 20)
				{
					return false;
				}
				BaseZ = Pawn->GetActorLocation().Z;
				Phase = EPhase::SetupCase;
				Frame = 0;
				return false;
			}

			struct FCaseSpec
			{
				const TCHAR* Name;
				float LiftAboveGround;
				float HandZOffset;
				float TargetPullLiftCm;
				bool bBothHands;
				bool bReleaseLandRegrab;
			};
			static const FCaseSpec Cases[] = {
				{ TEXT("StandingPullSlightlyAndHang"), 0.f, 55.f, 12.f, false, false },
				{ TEXT("StandingPullUp25cmAndHang"), 0.f, 75.f, 25.f, false, false },
				{ TEXT("Hover20cmGrabHigh"), 20.f, 70.f, 0.f, false, false },
				{ TEXT("Hover35cmGrabHigh"), 35.f, 70.f, 0.f, false, false },
				{ TEXT("TwoHandsNearGround25cm"), 25.f, 65.f, 0.f, true, false },
				{ TEXT("StandingGrabMaxReach"), 0.f, 75.f, 0.f, false, false },
				{ TEXT("ReleaseLandAndRegrab"), 25.f, 70.f, 0.f, false, true },
				{ TEXT("HighAir200cmGrabHigh"), 200.f, 70.f, 0.f, false, false },
			};
			constexpr int32 NumCases = UE_ARRAY_COUNT(Cases);

			if (Phase == EPhase::SetupCase)
			{
				if (CaseIndex >= NumCases)
				{
					Cleanup(Pawn);
					return true;
				}
				const FCaseSpec& Spec = Cases[CaseIndex];
				ReleaseAllHands(Pawn);
				Pawn->SetActorLocation(FVector(0.f, 0.f, BaseZ + Spec.LiftAboveGround), false, nullptr, ETeleportType::TeleportPhysics);
				Pawn->GetCharacterMovement()->StopMovementImmediately();
				Pawn->GetCharacterMovement()->SetMovementMode(Spec.LiftAboveGround > 0.f ? MOVE_Falling : MOVE_Walking);

				Frame = 0;
				Phase = EPhase::Settle;
				return false;
			}

			const FCaseSpec& Spec = Cases[CaseIndex];
			if (Phase == EPhase::Settle)
			{
				if (Spec.LiftAboveGround > 0.f)
				{
					Pawn->SetActorLocation(FVector(0.f, 0.f, BaseZ + Spec.LiftAboveGround), false, nullptr, ETeleportType::TeleportPhysics);
					Pawn->GetCharacterMovement()->StopMovementImmediately();
				}
				if (++Frame < 8)
				{
					return false;
				}

				if (!PerformGrab(Pawn, Spec))
				{
					++CaseIndex;
					Phase = EPhase::SetupCase;
					Frame = 0;
					return false;
				}

				if (Spec.bReleaseLandRegrab)
				{
					PhaseStartTime = World->GetTimeSeconds();
					Phase = EPhase::CycleHold;
				}
				else if (Spec.TargetPullLiftCm > 0.f)
				{
					/** @brief スティック下入力で目標高さまで体を引き上げる。 */
					Pawn->GetLeftHand()->SetMoveInput(FVector2D(0.f, -1.f));
					PullStartZ = Pawn->GetActorLocation().Z;
					PullStartTime = FPlatformTime::Seconds();
					Frame = 0;
					Phase = EPhase::Pull;
				}
				else
				{
					BeginObserve(World->GetTimeSeconds());
				}
				return false;
			}

			if (Phase == EPhase::CycleHold)
			{
				if (World->GetTimeSeconds() - PhaseStartTime >= 0.25f)
				{
					/** @brief 離して落下着地させ、MOVE_Walking 復帰後に再度掴み直す。 */
					ReleaseAllHands(Pawn);
					Pawn->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
					CycleDeadline = FPlatformTime::Seconds() + 3.0;
					PhaseStartTime = -1.f;
					Phase = EPhase::CycleWaitLand;
				}
				return false;
			}

			if (Phase == EPhase::CycleWaitLand)
			{
				if (FPlatformTime::Seconds() > CycleDeadline)
				{
					Test.AddError(FString::Printf(TEXT("%s: failed to land back to MOVE_Walking"), Spec.Name));
					++CaseIndex;
					Phase = EPhase::SetupCase;
					Frame = 0;
					return false;
				}
				if (Pawn->GetCharacterMovement()->IsMovingOnGround())
				{
					if (PhaseStartTime < 0.f)
					{
						PhaseStartTime = World->GetTimeSeconds();
					}
					if (World->GetTimeSeconds() - PhaseStartTime >= 0.2f)
					{
						if (PerformGrab(Pawn, Spec))
						{
							BeginObserve(World->GetTimeSeconds());
						}
						else
						{
							++CaseIndex;
							Phase = EPhase::SetupCase;
							Frame = 0;
						}
					}
				}
				return false;
			}

			if (Phase == EPhase::Pull)
			{
				const float LiftedCm = Pawn->GetActorLocation().Z - PullStartZ;
				const bool bReachedTarget = LiftedCm >= Spec.TargetPullLiftCm;
				const bool bTimedOut = (FPlatformTime::Seconds() - PullStartTime) > 1.5;
				if (bReachedTarget || bTimedOut)
				{
					Test.TestTrue(FString::Printf(TEXT("%s: reached target lift (%.2f / %.2f cm)"), Spec.Name, LiftedCm, Spec.TargetPullLiftCm),
						LiftedCm >= Spec.TargetPullLiftCm * 0.5f);
					Pawn->GetLeftHand()->SetMoveInput(FVector2D::ZeroVector);
					BeginObserve(World->GetTimeSeconds());
				}
				return false;
			}

			if (Phase == EPhase::Observe)
			{
				++Frame;
				const float Elapsed = World->GetTimeSeconds() - ObserveStartTime;
				const bool bLeftGrabbing = Pawn->GetLeftHand()->IsGrabbing();
				const bool bRightGrabbing = Pawn->GetRightHand()->IsGrabbing();
				const bool bModeNone = Pawn->GetCharacterMovement()->MovementMode == MOVE_None;
				bMaintainedGrabState = bMaintainedGrabState && bLeftGrabbing && (!Spec.bBothHands || bRightGrabbing) && bModeNone;

				const float ActorZ = Pawn->GetActorLocation().Z;
				const float PelvisZ = Pawn->GetMesh()->GetSocketLocation(TEXT("pelvis")).Z;
				const float ShoulderZ = Pawn->GetLeftShoulderWorldLocation().Z;
				if (Elapsed >= ObserveSettleSeconds)
				{
					ZHistory.Add(ActorZ);
					PelvisRelHistory.Add(PelvisZ - ActorZ);
				}

				if (Frame <= 10 || Frame % 60 == 0)
				{
					UE_LOG(LogTemp, Display, TEXT("[GRAB_STABILITY] %s t=%.2f ActorZ=%.2f PelvisRel=%.2f ShRel=%.2f GrabZ=%.2f"),
						Spec.Name, Elapsed, ActorZ, PelvisZ - ActorZ, ShoulderZ - ActorZ, Pawn->GetLeftHand()->GetGrabLocation().Z);
				}

				if (Elapsed >= ObserveSettleSeconds + ObserveMeasureSeconds && ZHistory.Num() >= 10)
				{
					/** @brief 収束後の計測区間における上下振幅と反転回数を集計する。 */
					float MinZ = FLT_MAX, MaxZ = -FLT_MAX;
					float MinPelvis = FLT_MAX, MaxPelvis = -FLT_MAX;
					int32 Reversals = 0;
					float PrevDz = 0.f;
					for (int32 i = 0; i < ZHistory.Num(); ++i)
					{
						MinZ = FMath::Min(MinZ, ZHistory[i]);
						MaxZ = FMath::Max(MaxZ, ZHistory[i]);
						MinPelvis = FMath::Min(MinPelvis, PelvisRelHistory[i]);
						MaxPelvis = FMath::Max(MaxPelvis, PelvisRelHistory[i]);
						if (i > 0)
						{
							const float Dz = ZHistory[i] - ZHistory[i - 1];
							if (FMath::Abs(Dz) > 0.05f)
							{
								if (PrevDz * Dz < 0.f)
								{
									++Reversals;
								}
								PrevDz = Dz;
							}
						}
					}
					const float RangeZ = MaxZ - MinZ;
					const float RangePelvis = MaxPelvis - MinPelvis;
					UE_LOG(LogTemp, Display, TEXT("[GRAB_STABILITY] SUMMARY %s: Samples=%d ActorZ=[%.2f..%.2f] RangeZ=%.2f Reversals=%d PelvisRel=[%.2f..%.2f] RangePelvis=%.2f GrabHeld=%d"),
						Spec.Name, ZHistory.Num(), MinZ, MaxZ, RangeZ, Reversals, MinPelvis, MaxPelvis, RangePelvis, bMaintainedGrabState ? 1 : 0);

					Test.TestTrue(FString::Printf(TEXT("%s: maintained grabbing & MOVE_None"), Spec.Name), bMaintainedGrabState);
					Test.TestTrue(FString::Printf(TEXT("%s: no vertical oscillation (RangeZ=%.2f, Reversals=%d)"), Spec.Name, RangeZ, Reversals),
						RangeZ < 1.5f && Reversals <= 1);
					Test.TestTrue(FString::Printf(TEXT("%s: no pelvis FootIK oscillation (RangePelvis=%.2f)"), Spec.Name, RangePelvis),
						RangePelvis < 1.5f);

					++CaseIndex;
					Phase = EPhase::SetupCase;
					Frame = 0;
				}
			}

			return false;
		}

	private:
		/** @brief 両手の掴み状態と入力を初期化する。 */
		static void ReleaseAllHands(AClimbCharacter* Pawn)
		{
			if (!Pawn)
			{
				return;
			}
			for (UHandComponent* Hand : { Pawn->GetLeftHand(), Pawn->GetRightHand() })
			{
				if (!Hand)
				{
					continue;
				}
				Hand->ReleaseGrab();
				Hand->SetGrabHeld(false);
				Hand->SetMoveInput(FVector2D::ZeroVector);
			}
		}

		/** @brief テスト終了時にメッシュ更新設定と移動状態を元へ戻す。 */
		void Cleanup(AClimbCharacter* Pawn)
		{
			if (!Pawn)
			{
				return;
			}
			ReleaseAllHands(Pawn);
			if (bSavedTickOption && Pawn->GetMesh())
			{
				Pawn->GetMesh()->VisibilityBasedAnimTickOption = SavedTickOption;
			}
			if (UCharacterMovementComponent* Movement = Pawn->GetCharacterMovement())
			{
				Movement->StopMovementImmediately();
				Movement->SetMovementMode(MOVE_Falling);
			}
		}

		/** @brief 観察フェーズの計測履歴と状態フラグを初期化する。 */
		void BeginObserve(float WorldTimeSeconds)
		{
			Frame = 0;
			ObserveStartTime = WorldTimeSeconds;
			bMaintainedGrabState = true;
			ZHistory.Reset();
			PelvisRelHistory.Reset();
			Phase = EPhase::Observe;
		}

		/** @brief 指定条件に合わせて左手（必要に応じて両手）で壁を掴み MOVE_None へ切り替える。 */
		template<typename TCaseSpec>
		bool PerformGrab(AClimbCharacter* Pawn, const TCaseSpec& Spec)
		{
			UHandComponent* Left = Pawn->GetLeftHand();
			const FVector Shoulder = Pawn->GetLeftShoulderWorldLocation();
			Left->SetWorldLocation(FVector(30.f, Shoulder.Y, Shoulder.Z + Spec.HandZOffset));
			Left->SetGrabHeld(true);
			const bool bGrabbed = Left->TryGrab(FVector(1.f, 0.f, 0.f), 120.f, 2.f, ECC_GameTraceChannel1);
			Test.TestTrue(FString::Printf(TEXT("%s: Left TryGrab succeeded"), Spec.Name), bGrabbed);
			bool bAllGrabbed = bGrabbed;
			if (Spec.bBothHands)
			{
				UHandComponent* Right = Pawn->GetRightHand();
				const FVector RightShoulder = Pawn->GetRightShoulderWorldLocation();
				Right->SetWorldLocation(FVector(30.f, RightShoulder.Y, RightShoulder.Z + Spec.HandZOffset - 10.f));
				Right->SetGrabHeld(true);
				const bool bRightGrabbed = Right->TryGrab(FVector(1.f, 0.f, 0.f), 120.f, 2.f, ECC_GameTraceChannel1);
				Test.TestTrue(FString::Printf(TEXT("%s: Right TryGrab succeeded"), Spec.Name), bRightGrabbed);
				bAllGrabbed = bAllGrabbed && bRightGrabbed;
			}
			if (bAllGrabbed)
			{
				Pawn->GetCharacterMovement()->StopMovementImmediately();
				Pawn->GetCharacterMovement()->SetMovementMode(MOVE_None);
			}
			return bAllGrabbed;
		}

		static constexpr float ObserveSettleSeconds = 0.6f;
		static constexpr float ObserveMeasureSeconds = 0.6f;
		enum class EPhase { Warmup, SetupCase, Settle, Pull, CycleHold, CycleWaitLand, Observe };
		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 60.0;
		double PullStartTime = 0.0;
		double CycleDeadline = 0.0;
		float PhaseStartTime = 0.f;
		float ObserveStartTime = 0.f;
		float PullStartZ = 0.f;
		EPhase Phase = EPhase::Warmup;
		int32 CaseIndex = 0;
		int32 Frame = 0;
		float BaseZ = 0.f;
		bool bSavedTickOption = false;
		bool bMaintainedGrabState = true;
		EVisibilityBasedAnimTickOption SavedTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
		TArray<float> ZHistory;
		TArray<float> PelvisRelHistory;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLeeClimbGrabStabilityTest, "SplitClimb.Climb.NearGroundGrabStability",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

/** @brief 地面付近で掴んだ際に体が上下振動しないことを検証する。 */
bool FLeeClimbGrabStabilityTest::RunTest(const FString& Parameters)
{
	UWorld* World = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
	if (!World || !World->GetMapName().Contains(TEXT("LV_TestPlayer")))
	{
		AddError(TEXT("Launch standalone game on LV_TestPlayer."));
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(LeeClimbGrabStabilityTest::FNearGroundGrabCheck(*this));
	return true;
}

#endif
// 2026.12.21 李奕勋 end
