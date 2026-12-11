#include "Lee/Actor/LeeClimbTriggerVolume.h"

#include "Algo/AnyOf.h"
#include "CollisionQueryParams.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Lee/GameFramework/LeeClimbGameMode.h"

#if WITH_EDITOR && ENABLE_DRAW_DEBUG
namespace
{
	TAutoConsoleVariable<int32> DebugCheckpoints(
		TEXT("splitclimb.DebugCheckpoints"), 1,
		// 2026.12.11 李奕勋 start
		// TEXT("Draw checkpoint and fall zone volumes in Play In Editor."));
		TEXT("Draw checkpoint, fall, narrative and goal volumes in Play In Editor."));
		// 2026.12.11 李奕勋 end
}
#endif

ALeeClimbTriggerVolume::ALeeClimbTriggerVolume()
	: ALeeClimbTriggerVolume(TEXT("TriggerBox"))
{
}

ALeeClimbTriggerVolume::ALeeClimbTriggerVolume(FName BoxName, FColor InDebugColor)
	: DebugColor(InDebugColor)
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickGroup = TG_PostPhysics;

	TriggerVolume = CreateDefaultSubobject<UBoxComponent>(BoxName);
	SetRootComponent(TriggerVolume);
	TriggerVolume->InitBoxExtent(FVector(100.0));
	TriggerVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TriggerVolume->SetCollisionObjectType(ECC_WorldDynamic);
	TriggerVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	TriggerVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	TriggerVolume->SetGenerateOverlapEvents(true);
	TriggerVolume->SetCanEverAffectNavigation(false);
	TriggerVolume->SetHiddenInGame(true);
	if (InDebugColor != FColor::Transparent)
	{
		TriggerVolume->ShapeColor = InDebugColor;
	}
}

void ALeeClimbTriggerVolume::RefreshForCharacter(ACharacter* Character, const ALeeClimbTriggerVolume* SuppressedTrigger)
{
	if (!IsValid(Character) || !Character->HasAuthority() || !Character->GetWorld())
	{
		return;
	}

	for (TActorIterator<ALeeClimbTriggerVolume> Trigger(Character->GetWorld()); Trigger; ++Trigger)
	{
		if (Trigger->HasActorBegunPlay())
		{
			Trigger->ObserveCharacter(Character, *Trigger == SuppressedTrigger);
		}
	}
}

bool ALeeClimbTriggerVolume::IsCharacterInTrigger(const ACharacter* Character) const
{
	UCapsuleComponent* Capsule = IsValid(Character) ? Character->GetCapsuleComponent() : nullptr;
	if (!Capsule || !TriggerVolume->IsQueryCollisionEnabled() || !Capsule->IsQueryCollisionEnabled()
		|| !TriggerVolume->GetGenerateOverlapEvents() || !Capsule->GetGenerateOverlapEvents()
		|| TriggerVolume->GetCollisionResponseToChannel(Capsule->GetCollisionObjectType()) != ECR_Overlap
		|| Capsule->GetCollisionResponseToChannel(TriggerVolume->GetCollisionObjectType()) == ECR_Ignore)
	{
		return false;
	}

	return TriggerVolume->IsOverlappingComponent(Capsule)
		|| TriggerVolume->ComponentOverlapComponent(Capsule, Capsule->GetComponentLocation(),
			Capsule->GetComponentQuat(), FCollisionQueryParams::DefaultQueryParam);
}

void ALeeClimbTriggerVolume::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		TriggerVolume->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::HandleBeginOverlap);
		TriggerVolume->OnComponentEndOverlap.AddDynamic(this, &ThisClass::HandleEndOverlap);

		TArray<AActor*> OverlappingCharacters;
		TriggerVolume->GetOverlappingActors(OverlappingCharacters, ACharacter::StaticClass());
		for (AActor* Actor : OverlappingCharacters)
		{
			ObserveCharacter(Cast<ACharacter>(Actor));
		}
	}
	UpdateTickEnabled();
}

void ALeeClimbTriggerVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	TriggerVolume->OnComponentBeginOverlap.RemoveDynamic(this, &ThisClass::HandleBeginOverlap);
	TriggerVolume->OnComponentEndOverlap.RemoveDynamic(this, &ThisClass::HandleEndOverlap);
	for (const TPair<TWeakObjectPtr<ACharacter>, bool>& Occupant : Occupants)
	{
		if (ACharacter* Character = Occupant.Key.Get())
		{
			Character->MovementModeChangedDelegate.RemoveDynamic(this, &ThisClass::HandleMovementModeChanged);
		}
	}
	Occupants.Reset();
	Super::EndPlay(EndPlayReason);
}

void ALeeClimbTriggerVolume::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (PollsMovementWhileOccupied())
	{
		TArray<TWeakObjectPtr<ACharacter>> CharactersToEvaluate;
		for (auto Occupant = Occupants.CreateIterator(); Occupant; ++Occupant)
		{
			if (!Occupant.Key().IsValid())
			{
				Occupant.RemoveCurrent();
			}
			else if (!Occupant.Value())
			{
				CharactersToEvaluate.Add(Occupant.Key());
			}
		}
		for (const TWeakObjectPtr<ACharacter>& Character : CharactersToEvaluate)
		{
			EvaluateCharacter(Character.Get());
		}
		UpdateTickEnabled();
	}

#if WITH_EDITOR && ENABLE_DRAW_DEBUG
	if (DrawsDebugInThisWorld() && DebugCheckpoints.GetValueOnGameThread() > 0)
	{
		const FVector Center = TriggerVolume->GetComponentLocation();
		DrawDebugBox(GetWorld(), Center, TriggerVolume->GetScaledBoxExtent(), TriggerVolume->GetComponentQuat(),
			DebugColor, false, 0.0f, 0, 2.0f);
		DrawDebugString(GetWorld(), Center + FVector(0.0, 0.0, 14.0), GetActorNameOrLabel(), nullptr,
			DebugColor, 0.0f, true);
		DrawExtraDebug();
	}
#endif
}

bool ALeeClimbTriggerVolume::MeetsActivationCondition(const ACharacter&) const
{
	return true;
}

bool ALeeClimbTriggerVolume::PollsMovementWhileOccupied() const
{
	return false;
}

void ALeeClimbTriggerVolume::Activate(ACharacter&, ALeeClimbGameMode&)
{
}

void ALeeClimbTriggerVolume::DrawExtraDebug() const
{
}

void ALeeClimbTriggerVolume::HandleBeginOverlap(UPrimitiveComponent*, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, int32, bool, const FHitResult&)
{
	ACharacter* Character = Cast<ACharacter>(OtherActor);
	if (Character && OtherComponent == Character->GetCapsuleComponent())
	{
		ObserveCharacter(Character);
	}
}

void ALeeClimbTriggerVolume::HandleEndOverlap(UPrimitiveComponent*, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, int32)
{
	ACharacter* Character = Cast<ACharacter>(OtherActor);
	if (Character && OtherComponent == Character->GetCapsuleComponent() && Occupants.Remove(Character) > 0)
	{
		Character->MovementModeChangedDelegate.RemoveDynamic(this, &ThisClass::HandleMovementModeChanged);
		UpdateTickEnabled();
	}
}

void ALeeClimbTriggerVolume::HandleMovementModeChanged(ACharacter* Character, EMovementMode, uint8)
{
	EvaluateCharacter(Character);
}

void ALeeClimbTriggerVolume::ObserveCharacter(ACharacter* Character, bool bSuppressActivation)
{
	if (!IsCharacterInTrigger(Character))
	{
		return;
	}
	APlayerController* Controller = Cast<APlayerController>(Character->GetController());
	if (!Controller || Controller->GetPawn() != Character)
	{
		return;
	}

	const bool bAlreadyActivated = Occupants.FindRef(Character);
	Occupants.Add(Character, bAlreadyActivated || bSuppressActivation);
	Character->MovementModeChangedDelegate.AddUniqueDynamic(this, &ThisClass::HandleMovementModeChanged);
	EvaluateCharacter(Character);
	UpdateTickEnabled();
}

void ALeeClimbTriggerVolume::EvaluateCharacter(ACharacter* Character)
{
	if (!IsValid(Character))
	{
		return;
	}
	bool* bActivated = Occupants.Find(Character);
	APlayerController* Controller = Cast<APlayerController>(Character->GetController());
	if (!bActivated || *bActivated || !Controller || Controller->GetPawn() != Character
		|| !IsCharacterInTrigger(Character) || !MeetsActivationCondition(*Character))
	{
		return;
	}

	if (ALeeClimbGameMode* GameMode = GetWorld()->GetAuthGameMode<ALeeClimbGameMode>();
		GameMode && GameMode->CanAcceptTrigger(Character))
	{
		*bActivated = true;
		Activate(*Character, *GameMode);
	}
}

void ALeeClimbTriggerVolume::UpdateTickEnabled()
{
	const bool bHasPendingOccupant = HasAuthority() && PollsMovementWhileOccupied()
		&& Algo::AnyOf(Occupants, [](const TPair<TWeakObjectPtr<ACharacter>, bool>& Occupant)
		{
			return Occupant.Key.IsValid() && !Occupant.Value;
		});
	SetActorTickEnabled(DrawsDebugInThisWorld() || bHasPendingOccupant);
}

bool ALeeClimbTriggerVolume::DrawsDebugInThisWorld() const
{
#if WITH_EDITOR && ENABLE_DRAW_DEBUG
	return DebugColor != FColor::Transparent && GetWorld() && GetWorld()->WorldType == EWorldType::PIE;
#else
	return false;
#endif
}
