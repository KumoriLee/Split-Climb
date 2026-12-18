// 2026.12.18 李奕勋 start
#include "Lee/Component/LeeExoBeaconComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Tanimura/Actor/ClimbCharacter.h"
#include "Tanimura/Component/HandComponent.h"

/** @brief 左右の発光表示を更新できるようにする。 */
ULeeExoBeaconComponent::ULeeExoBeaconComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

/** @brief 左右の発光用スロットを探し、使用できる側だけ動的マテリアルを作る。 */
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

/** @brief 左右の手の掴み状態と表示済みの信号を比較する。 */
void ULeeExoBeaconComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (const AClimbCharacter* Character = Cast<AClimbCharacter>(GetOwner()))
	{
		UpdateSignal(Character->GetLeftHand(), LeftMaterial, LeftSignal);
		UpdateSignal(Character->GetRightHand(), RightMaterial, RightSignal);
	}
}

/** @brief 状態が変わった手だけ発光色と点滅速度を書き換える。 */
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

/** @brief 動的マテリアルへの参照と左右の信号履歴をクリアする。 */
void ULeeExoBeaconComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	LeftMaterial = nullptr;
	RightMaterial = nullptr;
	LeftSignal = RightSignal = ESignal::Unset;
	Super::EndPlay(EndPlayReason);
}
// 2026.12.18 李奕勋 end
