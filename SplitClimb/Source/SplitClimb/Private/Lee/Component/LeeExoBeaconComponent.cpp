#include "Lee/Component/LeeExoBeaconComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Tanimura/Actor/ClimbCharacter.h"
#include "Tanimura/Component/HandComponent.h"

ULeeExoBeaconComponent::ULeeExoBeaconComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void ULeeExoBeaconComponent::BeginPlay()
{
	Super::BeginPlay();

	const AClimbCharacter* Character = Cast<AClimbCharacter>(GetOwner());
	USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	if (!Mesh || GetNetMode() == NM_DedicatedServer)
	{
		SetComponentTickEnabled(false);
		return;
	}

	const auto BindSlot = [Mesh](FName Slot) -> UMaterialInstanceDynamic*
	{
		const int32 Index = Mesh->GetMaterialIndex(Slot);
		if (Index == INDEX_NONE)
		{
			UE_LOG(LogTemp, Warning, TEXT("ExoBeacon: missing slot %s on %s"), *Slot.ToString(), *GetNameSafe(Mesh));
			return nullptr;
		}
		return Mesh->CreateDynamicMaterialInstance(Index);
	};

	LeftMaterial = BindSlot(TEXT("M_ExoBeacon_L"));
	RightMaterial = BindSlot(TEXT("M_ExoBeacon_R"));
	SetComponentTickEnabled(LeftMaterial || RightMaterial);
	UpdateSignal(Character->GetLeftHand(), LeftMaterial, LeftSignal);
	UpdateSignal(Character->GetRightHand(), RightMaterial, RightSignal);
}

void ULeeExoBeaconComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (const AClimbCharacter* Character = Cast<AClimbCharacter>(GetOwner()))
	{
		UpdateSignal(Character->GetLeftHand(), LeftMaterial, LeftSignal);
		UpdateSignal(Character->GetRightHand(), RightMaterial, RightSignal);
	}
}

void ULeeExoBeaconComponent::UpdateSignal(const UHandComponent* Hand, UMaterialInstanceDynamic* Material, ESignal& Previous)
{
	if (!IsValid(Hand) || !IsValid(Material))
	{
		return;
	}

	const ESignal Signal = Hand->IsGrabbing() ? ESignal::Grabbed : (Hand->IsGrabHeld() ? ESignal::Missed : ESignal::Idle);
	if (Signal == Previous)
	{
		return;
	}

	const FColor Color = Signal == ESignal::Grabbed ? FColor(0, 255, 102)
		: (Signal == ESignal::Missed ? FColor(255, 30, 30) : FColor(255, 208, 0));
	Material->SetVectorParameterValue(TEXT("EmissiveColor"), FLinearColor::FromSRGBColor(Color));
	Material->SetScalarParameterValue(TEXT("PulseSpeed"), Signal == ESignal::Missed ? 4.0f : 0.0f);
	Previous = Signal;
}

void ULeeExoBeaconComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	LeftMaterial = nullptr;
	RightMaterial = nullptr;
	LeftSignal = RightSignal = ESignal::Unset;
	Super::EndPlay(EndPlayReason);
}
