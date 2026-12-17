#include "Lee/Actor/LeeTimedClimbHold.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Tanimura/Actor/ClimbCharacter.h"
#include "Tanimura/Component/HandComponent.h"

ALeeTimedClimbHold::ALeeTimedClimbHold()
{
	PrimaryActorTick.bCanEverTick = true;
	Grip = CreateDefaultSubobject<UBoxComponent>(TEXT("Grip"));
	SetRootComponent(Grip);
	Grip->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Grip->SetCollisionResponseToAllChannels(ECR_Ignore);
	Grip->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);
	Grip->SetGenerateOverlapEvents(false);
	Rock = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rock"));
	Rock->SetupAttachment(Grip);
	Rock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ALeeTimedClimbHold::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Grip->SetBoxExtent(FVector(1, FaceSize.X / 2, FaceSize.Y / 2));
	Rock->SetRelativeScale3D(FVector(1, FaceSize.X / 54, FaceSize.Y / 44));
}

void ALeeTimedClimbHold::BeginPlay()
{
	Super::BeginPlay();
	for (int32 Slot = 0; Slot < Rock->GetNumMaterials(); ++Slot)
	{
		Original.Add(Rock->GetMaterial(Slot));
	}
	if (Original.Num())
	{
		Fissure = Rock->CreateDynamicMaterialInstance(0);
		Original[0] = Fissure;
	}
}

void ALeeTimedClimbHold::OnHandGrabbed_Implementation(UHandComponent* Hand)
{
	if (IsValid(Hand) && Grip->IsQueryCollisionEnabled())
	{
		Hands.Add(Hand);
	}
}

void ALeeTimedClimbHold::OnHandReleased_Implementation(UHandComponent* Hand)
{
	Hands.Remove(Hand);
}

/** @brief 破片を使い回し、当たり判定を持たない放物運動だけを描画する。 */
void ALeeTimedClimbHold::ShowChips(float Age)
{
	if (Chips.IsEmpty() && Rock->GetStaticMesh())
	{
		for (int32 Index = 0; Index < 8; ++Index)
		{
			UStaticMeshComponent* Chip = NewObject<UStaticMeshComponent>(this);
			Chip->SetupAttachment(Grip);
			Chip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Chip->SetStaticMesh(Rock->GetStaticMesh());
			Chip->SetCastShadow(false);
			Chip->RegisterComponent();
			Chips.Add(Chip);
		}
	}
	for (int32 Index = 0; Index < Chips.Num(); ++Index)
	{
		UStaticMeshComponent* Chip = Chips[Index];
		const float T = Age - Index * .019f;
		Chip->SetVisibility(T >= 0 && T < .67f);
		if (Chip->IsVisible())
		{
			Chip->SetRelativeLocationAndRotation(FVector(-10 - 31*T, (Index - 3.5f)*(5+27*T), (Index%3)*40*T - 490*T*T),
				FRotator(Index*31, 0, T*430 + Index*65));
			Chip->SetRelativeScale3D(FVector((.13f + .05f*(Index%3)) * (1 - T/.67f)));
		}
	}
}

void ALeeTimedClimbHold::Collapse()
{
	State = ELeeRockState::Broken;
	AgeSinceBreak = 0;
	Grip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rock->SetRelativeLocation(FVector::ZeroVector);
	Rock->SetVisibility(GhostMaterial != nullptr);
	for (int32 Slot = 0; Slot < Original.Num(); ++Slot)
	{
		Rock->SetMaterial(Slot, GhostMaterial);
	}
	ShowChips(0);
	const auto Releasing = MoveTemp(Hands);
	for (const auto& WeakHand : Releasing)
	{
		UHandComponent* Hand = WeakHand.Get();
		if (!Hand || !Hand->IsGrabbing()) continue;
		Hand->ReleaseGrab();
		AClimbCharacter* Climber = Cast<AClimbCharacter>(Hand->GetOwner());
		if (Climber && !Climber->GetLeftHand()->IsGrabbing() && !Climber->GetRightHand()->IsGrabbing())
		{
			Climber->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		}
	}
}

void ALeeTimedClimbHold::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (State == ELeeRockState::Broken || State == ELeeRockState::Respawning)
	{
		AgeSinceBreak += DeltaSeconds;
		if (State == ELeeRockState::Broken)
		{
			ShowChips(AgeSinceBreak);
			if (AgeSinceBreak >= FMath::Min(.85f, RespawnDelay * .5f))
			{
				ShowChips(1);
				State = ELeeRockState::Respawning;
			}
		}
		if (AgeSinceBreak < RespawnDelay) return;
		for (int32 Slot = 0; Slot < Original.Num(); ++Slot) Rock->SetMaterial(Slot, Original[Slot]);
		Rock->SetVisibility(true);
		Grip->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		State = ELeeRockState::Intact;
		DamageRatio = 0;
	}

	/** @brief 掌の面オフセットを含めて前フレームの掴みを再検証する。 */
	Hands.Reset();
	for (TActorIterator<AClimbCharacter> It(GetWorld()); It; ++It)
	{
		for (UHandComponent* Hand : {It->GetLeftHand(), It->GetRightHand()})
		{
			if (!Hand || !Hand->IsGrabbing()) continue;
			const FVector P = Grip->GetComponentTransform().InverseTransformPosition(Hand->GrabLocation);
			if (FBox::BuildAABB(FVector::ZeroVector, Grip->GetUnscaledBoxExtent() + FVector(4,1,1)).IsInsideOrOn(P))
			{
				OnHandGrabbed_Implementation(Hand);
			}
		}
	}
	// 2026.12.17 Lee start
	// if (!Hands.IsEmpty()) State = ELeeRockState::Crumbling;
	/** @brief 最後の手が離れたフレームで耐久を戻し、後段の共通処理で振動と発光も初期化する。 */
	if (!Hands.IsEmpty())
	{
		State = ELeeRockState::Crumbling;
	}
	else if (State == ELeeRockState::Crumbling)
	{
		State = ELeeRockState::Intact;
		DamageRatio = 0.f;
	}
	// 2026.12.17 Lee end
	if (State == ELeeRockState::Crumbling)
	{
		DamageRatio = FMath::Min(1.f, DamageRatio + DeltaSeconds * (Hands.Num() >= 2 ? DualMultiplier : 1.f) / FMath::Max(.1f,Lifetime));
		if (DamageRatio >= 1.f)
		{
			Collapse();
			return;
		}
	}
	const float Phase = GetWorld()->GetTimeSeconds();
	const float Heat = DamageRatio * DamageRatio;
	Rock->SetRelativeLocation(FVector(0, FMath::Sin(Phase*68), FMath::Cos(Phase*74)) * Heat * 2.3);
	if (Fissure)
	{
		Fissure->SetScalarParameterValue(TEXT("DamageRatio"), DamageRatio);
		Fissure->SetScalarParameterValue(TEXT("Glow"), 2.3f + Heat * (4.f + 3.8f*FMath::Sin(Phase*22)));
	}
}
