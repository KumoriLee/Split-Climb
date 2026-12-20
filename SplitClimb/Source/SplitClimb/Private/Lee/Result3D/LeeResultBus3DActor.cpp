// 2026.12.20 李奕勋 start
#include "Lee/Result3D/LeeResultBus3DActor.h"

#include "Animation/AnimSequence.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	/** @brief 車内座席のローカル配置定義（assembly.json 準拠）。 */
	struct FSeatPlacement
	{
		FVector Location;
		FRotator Rotation;
	};

	const TArray<FSeatPlacement>& GetDefaultSeatPlacements()
	{
		static const TArray<FSeatPlacement> Placements = {
			{ FVector(46.0f, -212.0f, 0.0f), FRotator::ZeroRotator },
			{ FVector(46.0f,  108.0f, 0.0f), FRotator::ZeroRotator },
			{ FVector(46.0f,  206.0f, 0.0f), FRotator::ZeroRotator },
			{ FVector(-128.0f, -225.0f, 0.0f), FRotator::ZeroRotator }
		};
		return Placements;
	}

	/** @brief 吊り革の Y 座標一覧（assembly.json 準拠、ヒーロー正面の最近吊り革は視界配慮可）。 */
	const TArray<float>& GetDefaultStrapYPositions()
	{
		static const TArray<float> StrapYs = { -215.0f, -142.0f, -68.0f, 8.0f, 84.0f, 162.0f };
		return StrapYs;
	}

	/** @brief 衝突判定を持たない演出用メッシュ設定を適用する。 */
	void ConfigureNoCollisionMesh(UStaticMeshComponent* Comp, bool bCastShadow)
	{
		if (!Comp)
		{
			return;
		}
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetCastShadow(bCastShadow);
		Comp->bCastDynamicShadow = bCastShadow;
		Comp->bCastStaticShadow = false;
		Comp->bReceivesDecals = false;
	}
}

ALeeResultBus3DActor::ALeeResultBus3DActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	BusRigRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BusRigRoot"));
	BusRigRoot->SetupAttachment(SceneRoot);

	BusCabinMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BusCabinMesh"));
	BusCabinMesh->SetupAttachment(BusRigRoot);
	ConfigureNoCollisionMesh(BusCabinMesh, true);

	WheelchairDockMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WheelchairDockMesh"));
	WheelchairDockMesh->SetupAttachment(BusRigRoot);
	ConfigureNoCollisionMesh(WheelchairDockMesh, true);

	const TArray<FSeatPlacement>& Seats = GetDefaultSeatPlacements();
	for (int32 Index = 0; Index < Seats.Num(); ++Index)
	{
		const FName CompName(*FString::Printf(TEXT("BusSeat_%d"), Index));
		UStaticMeshComponent* SeatComp = CreateDefaultSubobject<UStaticMeshComponent>(CompName);
		SeatComp->SetupAttachment(BusRigRoot);
		SeatComp->SetRelativeLocationAndRotation(Seats[Index].Location, Seats[Index].Rotation);
		ConfigureNoCollisionMesh(SeatComp, true);
		SeatMeshes.Add(SeatComp);
	}

	const TArray<float>& StrapYs = GetDefaultStrapYPositions();
	for (int32 Index = 0; Index < StrapYs.Num(); ++Index)
	{
		const FName PivotName(*FString::Printf(TEXT("StrapPivot_%d"), Index));
		USceneComponent* Pivot = CreateDefaultSubobject<USceneComponent>(PivotName);
		Pivot->SetupAttachment(BusRigRoot);
		Pivot->SetRelativeLocation(FVector(18.0f, StrapYs[Index], 192.0f));
		StrapPivots.Add(Pivot);

		const FName MeshName(*FString::Printf(TEXT("StrapMesh_%d"), Index));
		UStaticMeshComponent* StrapMesh = CreateDefaultSubobject<UStaticMeshComponent>(MeshName);
		StrapMesh->SetupAttachment(Pivot);
		ConfigureNoCollisionMesh(StrapMesh, true);
		StrapMeshes.Add(StrapMesh);
	}

	HeroMount = CreateDefaultSubobject<USceneComponent>(TEXT("HeroMount"));
	HeroMount->SetupAttachment(BusRigRoot);
	HeroMount->SetRelativeLocationAndRotation(HeroRelativeLocation, HeroRelativeRotation);

	HeroMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("HeroMesh"));
	HeroMesh->SetupAttachment(HeroMount);
	HeroMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeroMesh->SetCastShadow(true);
	HeroMesh->bCastDynamicShadow = true;
	HeroMesh->SetRelativeScale3D(FVector(HeroScale));

	SeatedHeroFallbackMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SeatedHeroFallbackMesh"));
	SeatedHeroFallbackMesh->SetupAttachment(HeroMount);
	ConfigureNoCollisionMesh(SeatedHeroFallbackMesh, true);
	SeatedHeroFallbackMesh->SetRelativeScale3D(FVector(HeroScale));
	SeatedHeroFallbackMesh->SetVisibility(false);

	BackdropRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BackdropRoot"));
	BackdropRoot->SetupAttachment(SceneRoot);
	BackdropRoot->SetRelativeLocation(FVector(1650.0f, 0.0f, 174.0f));

	MountainBackdropMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MountainBackdropMesh"));
	MountainBackdropMesh->SetupAttachment(BackdropRoot);
	ConfigureNoCollisionMesh(MountainBackdropMesh, false);

	RoadsideRoot = CreateDefaultSubobject<USceneComponent>(TEXT("RoadsideRoot"));
	RoadsideRoot->SetupAttachment(SceneRoot);
	RoadsideRoot->SetRelativeLocation(FVector(360.0f, 0.0f, 0.0f));

	for (int32 Index = 0; Index < 3; ++Index)
	{
		const FName TileName(*FString::Printf(TEXT("RoadsideTile_%d"), Index));
		UStaticMeshComponent* TileComp = CreateDefaultSubobject<UStaticMeshComponent>(TileName);
		TileComp->SetupAttachment(RoadsideRoot);
		TileComp->SetRelativeLocation(FVector(0.0f, (Index - 1) * RoadsideTileSpanCm, 0.0f));
		ConfigureNoCollisionMesh(TileComp, false);
		RoadsideTiles.Add(TileComp);
	}
}

void ALeeResultBus3DActor::ApplyDefaultAssets()
{
	auto AssignStaticMeshIfNull = [](UStaticMeshComponent* Comp, const TCHAR* AssetPath)
	{
		if (Comp && !Comp->GetStaticMesh())
		{
			if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, AssetPath))
			{
				Comp->SetStaticMesh(Mesh);
			}
		}
	};

	AssignStaticMeshIfNull(BusCabinMesh, TEXT("/Game/Art/Result3D/SM_BusCabin_FBX.SM_BusCabin_FBX"));
	AssignStaticMeshIfNull(WheelchairDockMesh, TEXT("/Game/Art/Result3D/SM_BusDock_FBX.SM_BusDock_FBX"));
	AssignStaticMeshIfNull(MountainBackdropMesh, TEXT("/Game/Art/Result3D/SM_ParallaxMountainRibbon.SM_ParallaxMountainRibbon"));
	AssignStaticMeshIfNull(SeatedHeroFallbackMesh, TEXT("/Game/Art/Result3D/SM_BusHero_FBX.SM_BusHero_FBX"));

	for (UStaticMeshComponent* SeatComp : SeatMeshes)
	{
		AssignStaticMeshIfNull(SeatComp, TEXT("/Game/Art/Result3D/SM_BusSeat_FBX.SM_BusSeat_FBX"));
	}

	for (UStaticMeshComponent* StrapMesh : StrapMeshes)
	{
		AssignStaticMeshIfNull(StrapMesh, TEXT("/Game/Art/Result3D/SM_BusStrap_FBX.SM_BusStrap_FBX"));
	}

	for (UStaticMeshComponent* TileComp : RoadsideTiles)
	{
		AssignStaticMeshIfNull(TileComp, TEXT("/Game/Art/Result3D/SM_ParallaxRoadsideProps.SM_ParallaxRoadsideProps"));
	}

	if (HeroMesh && !HeroMesh->GetSkeletalMeshAsset())
	{
		if (USkeletalMesh* ClimberMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Art/ExoWheelchair/SK_ExoWheelchairClimber.SK_ExoWheelchairClimber")))
		{
			HeroMesh->SetSkeletalMeshAsset(ClimberMesh);
		}
	}

	if (!PassengerAnim)
	{
		PassengerAnim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Art/Result3D/AS_BusPassenger.AS_BusPassenger"));
	}

	if (HeroMount)
	{
		HeroMount->SetRelativeLocationAndRotation(HeroRelativeLocation, HeroRelativeRotation);
	}
	if (HeroMesh)
	{
		HeroMesh->SetRelativeScale3D(FVector(HeroScale));
	}
	if (SeatedHeroFallbackMesh)
	{
		SeatedHeroFallbackMesh->SetRelativeScale3D(FVector(HeroScale));
	}
}

void ALeeResultBus3DActor::ConfigureHeroAnimation()
{
	bUsingSkeletalAnim = false;
	if (HeroMesh && HeroMesh->GetSkeletalMeshAsset() && PassengerAnim)
	{
		HeroMesh->SetVisibility(true);
		HeroMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		HeroMesh->SetAnimation(PassengerAnim);
		HeroMesh->Play(true);
		HeroMesh->SetPosition(0.0f, false);
		HeroMesh->TickAnimation(0.0f, false);
		HeroMesh->RefreshBoneTransforms();
		if (SeatedHeroFallbackMesh)
		{
			SeatedHeroFallbackMesh->SetVisibility(false);
		}
		bUsingSkeletalAnim = true;
		return;
	}

	// 骨格アニメが利用できない場合は静的坐姿メッシュへ安全にフォールバックする
	if (SeatedHeroFallbackMesh && SeatedHeroFallbackMesh->GetStaticMesh())
	{
		if (HeroMesh)
		{
			HeroMesh->SetVisibility(false);
		}
		SeatedHeroFallbackMesh->SetVisibility(true);
	}
	else if (HeroMesh)
	{
		HeroMesh->SetVisibility(true);
	}
}

void ALeeResultBus3DActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyDefaultAssets();
	ConfigureHeroAnimation();
	EvaluateMotion(true);
}

void ALeeResultBus3DActor::BeginPlay()
{
	Super::BeginPlay();
	ApplyDefaultAssets();
	ConfigureHeroAnimation();

	if (MountainBackdropMesh)
	{
		UMaterialInterface* BaseMat = MountainBackdropMesh->GetMaterial(0);
		if (!BaseMat)
		{
			BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/Result3D/M_ResultBus_Parallax2D.M_ResultBus_Parallax2D"));
		}
		if (BaseMat)
		{
			MountainBackdropMID = MountainBackdropMesh->CreateDynamicMaterialInstance(0, BaseMat);
			if (MountainBackdropMID)
			{
				MountainBackdropMID->SetScalarParameterValue(TEXT("Brightness"), BackdropBrightness);
			}
		}
	}

	EvaluateMotion(false);
}

void ALeeResultBus3DActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SimulationTime += FMath::Max(DeltaSeconds, 0.0f);
	EvaluateMotion(false);
}

void ALeeResultBus3DActor::SetSimulationTime(float InSeconds)
{
	SimulationTime = FMath::Max(InSeconds, 0.0f);
	EvaluateMotion(true);
}

void ALeeResultBus3DActor::EvaluateMotion(bool bForceScrubAnim)
{
	const float T = SimulationTime;
	const float OmegaPrimary = 2.0f * PI * BobFrequencyHz; // 0.75 Hz = 12 秒で 9 周期

	// 12 秒完全ループするサスペンション上下揺れ＋ジョイント沈み込み
	const float PrimaryBob = FMath::Sin(T * OmegaPrimary) * BobAmplitudeCm;
	const float SecondaryBob = FMath::Sin(T * OmegaPrimary * 2.0f + 0.85f) * SecondaryBobAmplitudeCm;
	const float JointPhase = FMath::Fmod(T, 3.0f); // 12 秒でちょうど 4 回
	const float RoadJointDip = -0.80f * FMath::Exp(-FMath::Square((JointPhase - 1.25f) / 0.14f));
	const float TotalBobZ = PrimaryBob + SecondaryBob + RoadJointDip;

	const float OmegaHalf = 2.0f * PI * 0.5f; // 12 秒で 6 周期
	const float RollDeg = FMath::Sin(T * OmegaHalf + 0.4f) * RollAmplitudeDeg
		+ FMath::Sin(T * OmegaPrimary * 2.0f) * (RollAmplitudeDeg * 0.22f);
	const float PitchDeg = FMath::Cos(T * OmegaPrimary) * PitchAmplitudeDeg
		+ RoadJointDip * 0.16f;

	if (BusRigRoot)
	{
		BusRigRoot->SetRelativeLocation(FVector(0.0f, 0.0f, TotalBobZ));
		BusRigRoot->SetRelativeRotation(FRotator(PitchDeg, 0.0f, RollDeg));
	}

	// 車椅子キャラクターに骨格アニメ＋わずかな追従バウンスを適用する
	if (HeroMount)
	{
		const float SecondaryBounce = FMath::Sin(T * OmegaPrimary - 0.45f) * (BobAmplitudeCm * 0.18f);
		HeroMount->SetRelativeLocation(HeroRelativeLocation + FVector(0.0f, 0.0f, SecondaryBounce));
		HeroMount->SetRelativeRotation(HeroRelativeRotation);
	}
	if (bForceScrubAnim && bUsingSkeletalAnim && HeroMesh && PassengerAnim)
	{
		const float SeqLen = FMath::Max(PassengerAnim->GetPlayLength(), 0.01f);
		HeroMesh->Stop();
		HeroMesh->SetPosition(FMath::Fmod(T, SeqLen), false);
		HeroMesh->TickAnimation(0.0f, false);
		HeroMesh->RefreshBoneTransforms();
	}

	// 天井吊り革を位相をずらして 12 秒完全ループの振り子運動させる
	for (int32 Index = 0; Index < StrapPivots.Num(); ++Index)
	{
		if (USceneComponent* Pivot = StrapPivots[Index])
		{
			const float PhaseOffset = Index * 0.55f;
			const float SwingLongitudinal = FMath::Sin(T * OmegaHalf + PhaseOffset) * StrapSwingAmplitudeDeg
				+ FMath::Sin(T * OmegaPrimary * 2.0f + PhaseOffset * 1.4f) * (StrapSwingAmplitudeDeg * 0.25f);
			const float SwingLateral = FMath::Cos(T * OmegaHalf + PhaseOffset) * (StrapSwingAmplitudeDeg * 0.34f);
			Pivot->SetRelativeRotation(FRotator(SwingLateral, 0.0f, SwingLongitudinal));
		}
	}

	// 窓外の 2D スタイル雪山背景（T_Title_StylizedSnowBg）を 12 秒で継ぎ目なく横スクロール＋逆上下
	if (MountainBackdropMID)
	{
		const float ScrollU = FMath::Fmod(T * MountainScrollSpeed, 2.0f);
		const float ScrollV = -TotalBobZ * 0.0012f;
		MountainBackdropMID->SetScalarParameterValue(TEXT("ScrollU"), ScrollU);
		MountainBackdropMID->SetScalarParameterValue(TEXT("ScrollV"), ScrollV);
		MountainBackdropMID->SetScalarParameterValue(TEXT("Brightness"), BackdropBrightness);
	}

	if (BackdropRoot)
	{
		BackdropRoot->SetRelativeLocation(FVector(1650.0f, 0.0f, 174.0f - TotalBobZ * BackdropCounterBobScale));
	}

	// 窓すぐ外の 2D 近景レイヤー（雪松・ガードレール・スノーポール）を高速に平行移動させる
	if (RoadsideRoot)
	{
		RoadsideRoot->SetRelativeLocation(FVector(360.0f, 0.0f, -TotalBobZ * 0.9f));
	}
	if (RoadsideTiles.Num() > 0)
	{
		const float TotalLoopSpan = RoadsideTileSpanCm * RoadsideTiles.Num();
		const float Shift = FMath::Fmod(T * RoadsideScrollSpeedCmPerSec, RoadsideTileSpanCm);
		for (int32 Index = 0; Index < RoadsideTiles.Num(); ++Index)
		{
			if (UStaticMeshComponent* Tile = RoadsideTiles[Index])
			{
				float PosY = (Index - 1) * RoadsideTileSpanCm - Shift;
				if (PosY < -TotalLoopSpan * 0.5f)
				{
					PosY += TotalLoopSpan;
				}
				Tile->SetRelativeLocation(FVector(0.0f, PosY, 0.0f));
			}
		}
	}
}
// 2026.12.20 李奕勋 end
