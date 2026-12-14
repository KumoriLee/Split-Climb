#include "Lee/Actor/LeeTowerStage.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"

ALeeTowerStage::ALeeTowerStage()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	GetCameraComponent()->SetFieldOfView(67.f);
	GetCameraComponent()->SetConstraintAspectRatio(false);
}

void ALeeTowerStage::BeginPlay()
{
	Super::BeginPlay();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("ReleaseLedge"))) Ledges.Add(*It);
		if (!bShowSwingBridge && It->ActorHasTag(TEXT("ReleaseBridge")))
		{
			It->SetActorHiddenInGame(true);
			It->SetActorEnableCollision(false);
		}
	}
}

void ALeeTowerStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ACharacter* Pawn = PC ? PC->GetCharacter() : nullptr;
	if (!Pawn) return;
	const FVector P = Pawn->GetActorLocation();
	UCapsuleComponent* Capsule = Pawn->GetCapsuleComponent();
	const double Foot = P.Z - Capsule->GetScaledCapsuleHalfHeight();
	for (const auto& Weak : Ledges)
	{
		if (AActor* Deck = Weak.Get())
		{
			const double Surface = Deck->GetComponentsBoundingBox().Max.Z;
			Capsule->IgnoreActorWhenMoving(Deck, Foot < Surface - 1.);
		}
	}
	const FVector Target(-CameraDistance,FMath::Clamp(P.Y,270.,1330.),P.Z + 122.);
	const bool bAcquire = PC->GetViewTarget() != this;
	SetActorLocationAndRotation(bAcquire ? Target : FMath::VInterpTo(GetActorLocation(),Target,DeltaSeconds,10.f),
		FRotator(-5,0,0));
	if (bAcquire) PC->SetViewTarget(this);
}
