// 2026.12.18 李奕勋 start
#include "Lee/Actor/LeeTowerStage.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
// 2026.12.15 李奕勋 start
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

/** @brief 足場の子から折り戸を集め、収納先と並び順を決める。 */
FLeeLedgeShutters::FLeeLedgeShutters(AActor* InDeck) : Deck(InDeck)
{
	TArray<AActor*> Children;
	InDeck->GetAttachedActors(Children);
	bool bLeftOnly = false;
	bool bRightOnly = false;
	for (AActor* Child : Children)
	{
		if (Child->ActorHasTag(TEXT("ReleaseShutter"))) Panels.Add(Child);
		bLeftOnly |= Child->ActorHasTag(TEXT("ReleaseStackLeft"));
		bRightOnly |= Child->ActorHasTag(TEXT("ReleaseStackRight"));
	}
	if (Panels.Num() % 4 != 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("Incomplete shutter pairs on %s"), *GetNameSafe(InDeck));
		Panels.Reset();
	}
	/** @brief 進入側のホールドに重なる足場のみ、反対側の支柱にまとめる。 */
	LeftPanelCount = bLeftOnly ? Panels.Num() : (bRightOnly ? 0 : Panels.Num() / 2);
	Panels.Sort([](const TWeakObjectPtr<AActor>& A, const TWeakObjectPtr<AActor>& B)
	{
		return A->GetActorLocation().Y < B->GetActorLocation().Y;
	});
}

/** @brief 足元が床面を越えたら閉じ、下に戻れば途中からでも開き直す。 */
void FLeeLedgeShutters::Update(bool bOpen, bool bLanded, float DeltaSeconds, USoundBase* Sound, const FVector& FootPosition)
{
	if (Panels.IsEmpty() || !Deck.IsValid()) return;
	const float Target = bOpen ? 1.f : 0.f;
	const bool bInitial = Progress < 0.f;
	if (Progress == Target && !bLanded && ImpactTime <= 0.f) return;

	const float Previous = Progress;
	Progress = bInitial || bLanded ? Target :
		FMath::FInterpConstantTo(Progress, Target, DeltaSeconds, bOpen ? 5.f : 6.25f);
	const bool bLatched = Previous > 0.f && Progress == 0.f;
	const FBox Bounds = Deck->GetComponentsBoundingBox();
	const FVector Center = Bounds.GetCenter();
	const double HalfWidth = Bounds.GetExtent().Y;
	if (bOpen) ImpactTime = 0.f;
	else if (!bInitial && (bLanded || bLatched))
	{
		const bool bNearby = FMath::Abs(FootPosition.Y - Center.Y) <= HalfWidth + 60. &&
			FMath::Abs(FootPosition.Z - Bounds.Max.Z) < 120.;
		if (Sound && bNearby && ImpactTime <= 0.f)
		{
			UGameplayStatics::PlaySoundAtLocation(Deck.Get(), Sound, FootPosition, bLanded ? .6f : .36f, bLanded ? .88f : 1.05f);
		}
		ImpactTime = .18f;
	}

	/** @brief 隣接する板の回転を反転させ、共通の蝶番の位置を一致させる。 */
	const double Angle = FMath::DegreesToRadians(80.) * FMath::SmoothStep(0.f, 1.f, Progress);
	const double Span = Bounds.GetSize().Y / Panels.Num();
	const double Fold = FMath::Cos(Angle);
	const double Rise = Span * .5 * FMath::Sin(Angle);
	const double Rebound = 1.6 * FMath::Square(ImpactTime / .18f) * FMath::Sin(ImpactTime * 4. * UE_PI / .18);
	ImpactTime = FMath::Max(0.f, ImpactTime - DeltaSeconds);
	for (int32 Index = 0; Index < Panels.Num(); ++Index)
	{
		AActor* Panel = Panels[Index].Get();
		if (!Panel) continue;
		const bool bLeft = Index < LeftPanelCount;
		const int32 FromEdge = bLeft ? Index : Panels.Num() - 1 - Index;
		const double Side = bLeft ? -1. : 1.;
		const double Offset = HalfWidth - (FromEdge + .5) * Span * Fold;
		const FVector Position(Panel->GetActorLocation().X, Center.Y + Side * Offset, Bounds.Max.Z - 4. + Rise + Rebound);
		Panel->SetActorLocationAndRotation(Position, FQuat(FVector::ForwardVector, Index % 2 ? -Angle : Angle));
	}
}
// 2026.12.15 李奕勋 end

/** @brief 縦スクロール用カメラと毎フレームの追従処理を用意する。 */
ALeeTowerStage::ALeeTowerStage()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	GetCameraComponent()->SetFieldOfView(67.f);
	GetCameraComponent()->SetConstraintAspectRatio(false);
}

/** @brief ステージ上の足場を登録し、吊り橋の表示設定を適用する。 */
void ALeeTowerStage::BeginPlay()
{
	Super::BeginPlay();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		// 2026.12.15 李奕勋 start
		// if (It->ActorHasTag(TEXT("ReleaseLedge"))) Ledges.Add(*It);
		if (It->ActorHasTag(TEXT("ReleaseLedge"))) Ledges.Emplace(*It);
		// 2026.12.15 李奕勋 end
		if (!bShowSwingBridge && It->ActorHasTag(TEXT("ReleaseBridge")))
		{
			It->SetActorHiddenInGame(true);
			It->SetActorEnableCollision(false);
		}
	}
}

/** @brief 足元と接地先から折り戸を動かし、カメラの横移動を範囲内に収める。 */
void ALeeTowerStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ACharacter* Pawn = PC ? PC->GetCharacter() : nullptr;
	if (!Pawn) return;
	const FVector P = Pawn->GetActorLocation();
	UCapsuleComponent* Capsule = Pawn->GetCapsuleComponent();
	const double Foot = P.Z - Capsule->GetScaledCapsuleHalfHeight();
	// 2026.12.15 李奕勋 start
	// for (const auto& Weak : Ledges)
	UPrimitiveComponent* Base = Cast<UPrimitiveComponent>(Pawn->GetMovementBaseObject());
	AActor* Floor = Base ? Base->GetOwner() : nullptr;
	for (FLeeLedgeShutters& Shutters : Ledges)
	{
		// if (AActor* Deck = Weak.Get())
		if (AActor* Deck = Shutters.Deck.Get())
		{
			const double Surface = Deck->GetComponentsBoundingBox().Max.Z;
			// Capsule->IgnoreActorWhenMoving(Deck, Foot < Surface - 1.);
			const bool bOpen = Foot < Surface - 1.;
			Capsule->IgnoreActorWhenMoving(Deck, bOpen);
			Shutters.Update(bOpen, !bOpen && Floor == Deck && PreviousFloor.Get() != Deck,
				DeltaSeconds, ShutterSound, FVector(P.X, P.Y, Foot));
		}
	}
	PreviousFloor = Floor;
	// 2026.12.15 李奕勋 end
	const FVector Target(-CameraDistance,FMath::Clamp(P.Y,270.,1330.),P.Z + 122.);
	const bool bAcquire = PC->GetViewTarget() != this;
	SetActorLocationAndRotation(bAcquire ? Target : FMath::VInterpTo(GetActorLocation(),Target,DeltaSeconds,10.f),
		FRotator(-5,0,0));
	if (bAcquire) PC->SetViewTarget(this);
}
// 2026.12.18 李奕勋 end
