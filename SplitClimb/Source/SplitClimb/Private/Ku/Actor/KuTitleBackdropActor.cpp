// 2026.12.18 Ku start
#include "Ku/Actor/KuTitleBackdropActor.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

/** @brief 平面メッシュを無衝突・無影で初期化し背景専用にする。 */
AKuTitleBackdropActor::AKuTitleBackdropActor()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	BackdropMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BackdropMesh"));
	BackdropMesh->SetupAttachment(SceneRoot);
	BackdropMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BackdropMesh->SetCastShadow(false);
	BackdropMesh->bCastDynamicShadow = false;
	BackdropMesh->bCastStaticShadow = false;
	BackdropMesh->bReceivesDecals = false;
	BackdropMesh->SetGenerateOverlapEvents(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMeshFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PlaneMeshFinder.Succeeded())
	{
		BackdropMesh->SetStaticMesh(PlaneMeshFinder.Object);
	}
}

/** @brief 編集中の変更を即座に背景プレートの整列へ反映する。 */
void AKuTitleBackdropActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (bAutoAlignToCamera)
	{
		AlignToTargetCamera();
	}
}

/** @brief プレイ開始時に背景プレートがカメラ視錐台を満たすよう整列する。 */
void AKuTitleBackdropActor::BeginPlay()
{
	Super::BeginPlay();
	if (bAutoAlignToCamera)
	{
		AlignToTargetCamera();
	}
}

/** @brief 直接指定またはタグ検索でタイトル用固定カメラを取得する。 */
ACameraActor* AKuTitleBackdropActor::ResolveTargetCamera() const
{
	if (IsValid(TargetCamera))
	{
		return TargetCamera;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	ACameraActor* FirstCamera = nullptr;
	for (TActorIterator<ACameraActor> It(World); It; ++It)
	{
		ACameraActor* Cam = *It;
		if (!IsValid(Cam))
		{
			continue;
		}
		if (!FirstCamera)
		{
			FirstCamera = Cam;
		}
		if (!CameraTag.IsNone() && Cam->ActorHasTag(CameraTag))
		{
			return Cam;
		}
	}
	return FirstCamera;
}

/** @brief 固定カメラの正面へ垂直配置し、水平視野角と縦横比から必要サイズを算出する。 */
void AKuTitleBackdropActor::AlignToTargetCamera()
{
	if (!BackdropMesh)
	{
		return;
	}

	ACameraActor* Cam = ResolveTargetCamera();
	if (!Cam)
	{
		return;
	}

	UCameraComponent* CamComp = Cam->GetCameraComponent();
	if (!CamComp)
	{
		return;
	}

	const FVector CamLocation = CamComp->GetComponentLocation();
	const FVector CamForward = CamComp->GetForwardVector().GetSafeNormal();
	const FVector CamRight = CamComp->GetRightVector().GetSafeNormal();
	const FVector CamUp = CamComp->GetUpVector().GetSafeNormal();

	const float Dist = FMath::Max(DistanceFromCamera, 100.0f);
	const float HalfFovRad = FMath::DegreesToRadians(FMath::Clamp(CamComp->FieldOfView, 5.0f, 170.0f) * 0.5f);
	const float UseAspect = (CamComp->bConstrainAspectRatio && CamComp->AspectRatio > 0.1f)
		? CamComp->AspectRatio
		: FMath::Max(FallbackAspectRatio, 0.5f);

	const float FullWidth = 2.0f * Dist * FMath::Tan(HalfFovRad) * FMath::Max(OverscanScale, 1.0f);
	const float FullHeight = FullWidth / UseAspect;

	// Engine Plane (+Z 法線, +X=U右方向, +Y=V下方向) をカメラ正面へ向ける直交基底を組む
	const FMatrix PlaneBasis(
		FPlane(CamRight.X, CamRight.Y, CamRight.Z, 0.0f),
		FPlane(-CamUp.X, -CamUp.Y, -CamUp.Z, 0.0f),
		FPlane(-CamForward.X, -CamForward.Y, -CamForward.Z, 0.0f),
		FPlane(0.0f, 0.0f, 0.0f, 1.0f)
	);

	SetActorLocationAndRotation(CamLocation + CamForward * Dist, PlaneBasis.Rotator());
	// Engine Plane は 100cm x 100cm 基準
	BackdropMesh->SetRelativeScale3D(FVector(FullWidth / 100.0f, FullHeight / 100.0f, 1.0f));
}
// 2026.12.18 Ku end
