// 2026.12.18 李奕勋 start
#include "Lee/Actor/LeeFerrisWheelHold.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "Tanimura/Actor/ClimbCharacter.h"
#include "Tanimura/Component/HandComponent.h"

/** @brief 回転部と中心部の表示メッシュを掴み判定から分離する。 */
ALeeFerrisWheelHold::ALeeFerrisWheelHold()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Pivot")));
	Rotor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rotor"));
	Hub = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hub"));
	for (UStaticMeshComponent* Mesh : {Rotor.Get(), Hub.Get()})
	{
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

/** @brief 指定数のグリップと表示用ハンドルを円周上に配置する。 */
void ALeeFerrisWheelHold::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Grips.Reset();
// 2026.12.20 李奕勋 start
	Bars.Reset();
// 2026.12.20 李奕勋 end
	Angle = InitialAngleDeg;
	for (int32 Index = 0; Index < FMath::Clamp(HoldCount,1,24); ++Index)
	{
		UBoxComponent* Grip = NewObject<UBoxComponent>(this);
		Grip->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Grip->SetupAttachment(RootComponent);
		Grip->SetBoxExtent(FVector(1,34,10));
		Grip->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Grip->SetCollisionResponseToAllChannels(ECR_Ignore);
		Grip->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);
		Grip->SetGenerateOverlapEvents(false);
		Grip->RegisterComponent();
		Grips.Add(Grip);
		UStaticMeshComponent* Bar = NewObject<UStaticMeshComponent>(this);
		Bar->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Bar->SetupAttachment(Grip);
		Bar->SetStaticMesh(HandleMesh);
		Bar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Bar->RegisterComponent();
// 2026.12.20 李奕勋 start
		Bars.Add(Bar);
// 2026.12.20 李奕勋 end
	}
	ApplyPose();
}

// 2026.12.20 李奕勋 start
/** @brief クック済みマップで欠落した表示用ハンドルを各グリップへ補完する。 */
void ALeeFerrisWheelHold::EnsureHandleBars()
{
	Bars.SetNum(Grips.Num());
	for (int32 Index = 0; Index < Grips.Num(); ++Index)
	{
		UBoxComponent* Grip = Grips[Index];
		if (!IsValid(Grip))
		{
			Bars[Index] = nullptr;
			continue;
		}
		UStaticMeshComponent* Bar = Bars[Index];
		if (!IsValid(Bar))
		{
			for (USceneComponent* Child : Grip->GetAttachChildren())
			{
				if (UStaticMeshComponent* Existing = Cast<UStaticMeshComponent>(Child))
				{
					Bar = Existing;
					break;
				}
			}
		}
		if (!IsValid(Bar))
		{
			Bar = NewObject<UStaticMeshComponent>(this);
			Bar->SetMobility(EComponentMobility::Movable);
			Bar->SetupAttachment(Grip);
			Bar->SetRelativeTransform(FTransform::Identity);
			Bar->SetStaticMesh(HandleMesh);
			Bar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Bar->RegisterComponent();
		}
		else
		{
			if (Bar->GetAttachParent() != Grip)
			{
				Bar->AttachToComponent(Grip, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			}
			if (HandleMesh && Bar->GetStaticMesh() != HandleMesh)
			{
				Bar->SetStaticMesh(HandleMesh);
			}
			if (!Bar->IsRegistered())
			{
				Bar->RegisterComponent();
			}
		}
		Bars[Index] = Bar;
	}
}
// 2026.12.20 李奕勋 end

/** @brief 開始角度に合わせて回転部と各グリップを同期する。 */
void ALeeFerrisWheelHold::BeginPlay()
{
	Super::BeginPlay();
// 2026.12.20 李奕勋 start
	EnsureHandleBars();
// 2026.12.20 李奕勋 end
	Angle = InitialAngleDeg;
	ApplyPose();
}

/** @brief 中心からの半径と各位相を使ってグリップの姿勢を更新する。 */
void ALeeFerrisWheelHold::ApplyPose()
{
	const FVector Center = GetActorLocation();
	const float Scale = WheelRadius / 145.f;
	Hub->SetWorldLocationAndRotation(Center + FVector(36,0,0), FRotator::ZeroRotator);
	Rotor->SetWorldScale3D(FVector(1, AngularSpeedDegPerSec < 0 ? -Scale : Scale, Scale));
	Rotor->SetWorldLocationAndRotation(Center + FVector(24,0,0), FRotator(0,0,Angle));
	for (int32 Index = 0; Index < Grips.Num(); ++Index)
	{
		const FRotator Rot(0,0,Angle + Index * 360.f / Grips.Num());
		Grips[Index]->SetWorldLocationAndRotation(Center + Rot.RotateVector(FVector(0,WheelRadius,0)),
			bKeepHoldsUpright ? FRotator::ZeroRotator : Rot);
	}
}

/** @brief 各グリップのローカル空間で接触点を探す。 */
int32 ALeeFerrisWheelHold::Locate(const FVector& Point) const
{
	for (int32 Index = 0; Index < Grips.Num(); ++Index)
	{
		const FVector Local = Grips[Index]->GetComponentTransform().InverseTransformPosition(Point);
		if (FBox::BuildAABB(FVector::ZeroVector,FVector(5,35,11)).IsInsideOrOn(Local)) return Index;
	}
	return INDEX_NONE;
}

/** @brief 手の接触位置に対応するグリップを記録する。 */
void ALeeFerrisWheelHold::OnHandGrabbed_Implementation(UHandComponent* Hand)
{
	if (!IsValid(Hand)) return;
	const int32 Index = Locate(Hand->GrabLocation);
	if (Index != INDEX_NONE) Attached.Add(Hand,Index);
}

/** @brief 離した手とグリップの対応を解除する。 */
void ALeeFerrisWheelHold::OnHandReleased_Implementation(UHandComponent* Hand)
{
	Attached.Remove(Hand);
}

/** @brief 回転軸の角速度と接触点の半径ベクトルから接線速度を求める。 */
FVector ALeeFerrisWheelHold::GetHoldLinearVelocity_Implementation(FVector WorldLocation) const
{
	const int32 Index = Locate(WorldLocation);
	const FVector Radius = bKeepHoldsUpright && Index != INDEX_NONE
		? Grips[Index]->GetComponentLocation() - GetActorLocation() : WorldLocation - GetActorLocation();
	return FVector::CrossProduct(FVector(-FMath::DegreesToRadians(AngularSpeedDegPerSec),0,0), Radius);
}

/** @brief 全輪の接触点を同じフレームで更新し、両手の移動をキャラクターに反映する。 */
void ALeeFerrisWheelHold::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	/** @brief 最初の一輪が全輪を処理するため、同じフレームの残りの呼び出しでは進めない。 */
	if (UpdatedFrame == GFrameCounter) return;

	/** @brief 同じワールドの全輪を同時に進め、両手の移動を一度だけ身体に適用する。 */
	struct FContact
	{
		/** @brief 接触を保持するグリップの判定箱。 */
		UBoxComponent* Grip;
		/** @brief 回転前に保存したグリップ基準の接触位置。 */
		FVector Local;
	};
	TMap<UHandComponent*, FContact> Contacts;
	TArray<ALeeFerrisWheelHold*, TInlineAllocator<4>> Wheels;
	for (TActorIterator<ALeeFerrisWheelHold> It(GetWorld()); It; ++It)
	{
		if (!It->HasActorBegunPlay() || !It->IsActorTickEnabled() || It->UpdatedFrame == GFrameCounter) continue;
		It->UpdatedFrame = GFrameCounter;
		Wheels.Add(*It);
	}
	TArray<AClimbCharacter*, TInlineAllocator<1>> Climbers;
	for (TActorIterator<AClimbCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsActorTickEnabled()) continue;
		Climbers.Add(*It);
		for (UHandComponent* Hand : {It->GetLeftHand(), It->GetRightHand()})
		{
			for (ALeeFerrisWheelHold* Wheel : Wheels)
			{
				if (!Wheel->bEnableNonInvasiveFollow || !Hand) continue;
				Wheel->OnHandReleased_Implementation(Hand);
				if (!Hand->IsGrabbing() || Contacts.Contains(Hand)) continue;
				Wheel->OnHandGrabbed_Implementation(Hand);
				if (const int32* Index = Wheel->Attached.Find(Hand))
				{
					UBoxComponent* Grip = Wheel->Grips[*Index];
					Contacts.Add(Hand, FContact{Grip, Grip->GetComponentTransform().InverseTransformPosition(Hand->GrabLocation)});
				}
			}
		}
	}
	for (ALeeFerrisWheelHold* Wheel : Wheels)
	{
		Wheel->Angle = FRotator::NormalizeAxis(Wheel->Angle + Wheel->AngularSpeedDegPerSec * DeltaSeconds);
		Wheel->ApplyPose();
	}
	for (AClimbCharacter* Climber : Climbers)
	{
		UHandComponent* L = Climber->GetLeftHand();
		UHandComponent* R = Climber->GetRightHand();
		if (!Contacts.Contains(L) && !Contacts.Contains(R)) continue;
		/** @brief 回転前に記録した局所座標を新しい姿勢で戻し、接触点の差分だけを取り出す。 */
		auto Advance = [&Contacts](UHandComponent* Hand) -> FVector
		{
			if (const FContact* Contact = Contacts.Find(Hand))
			{
				const FVector Prev = Hand->GrabLocation;
				Hand->GrabLocation = Contact->Grip->GetComponentTransform().TransformPosition(Contact->Local);
				return Hand->GrabLocation - Prev;
			}
			return FVector::ZeroVector;
		};
		const FVector DL = Advance(L);
		const FVector DR = Advance(R);
		if (L->IsGrabbing() && R->IsGrabbing() && FVector::DistSquared(L->GrabLocation,R->GrabLocation) > FMath::Square(125.0))
		{
			const double Left = FVector::DistSquared(Climber->GetLeftShoulderWorldLocation(),L->GrabLocation);
			const double Right = FVector::DistSquared(Climber->GetRightShoulderWorldLocation(),R->GrabLocation);
			(Left > Right ? L : R)->ReleaseGrab();
		}
		/** @brief 両手で掴む場合は変位を平均し、片手の場合はその手の変位だけを使う。 */
		const FVector Delta = L->IsGrabbing() && R->IsGrabbing() ? (DL+DR)*.5 : (L->IsGrabbing() ? DL : DR);
		Climber->AddActorWorldOffset(Delta,true);
		for (UHandComponent* Hand : {L,R})
		{
			if (Hand->IsGrabbing()) Hand->SetWorldLocation(Hand->GrabLocation);
		}
	}
}
// 2026.12.18 李奕勋 end
