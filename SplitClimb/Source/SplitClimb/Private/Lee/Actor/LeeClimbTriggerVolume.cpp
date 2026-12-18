// 2026.12.18 李奕勋 start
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
	/** @brief PIE での判定領域と復帰位置の表示を切り替えるコンソール変数。 */
	TAutoConsoleVariable<int32> DebugCheckpoints(
		TEXT("splitclimb.DebugCheckpoints"), 1,
		// 2026.12.11 李奕勋 start
		// TEXT("Draw checkpoint and fall zone volumes in Play In Editor."));
		TEXT("Draw checkpoint, fall, narrative and goal volumes in Play In Editor."));
		// 2026.12.11 李奕勋 end
}
#endif

/** @brief 既定名の判定箱で領域を初期化する。 */
ALeeClimbTriggerVolume::ALeeClimbTriggerVolume()
	: ALeeClimbTriggerVolume(TEXT("TriggerBox"))
{
}

/** @brief ポーンとの重なりだけを検出する判定箱を作成する。 */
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

/** @brief 操作開始時点で既に重なっている領域を再評価する。 */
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

/** @brief カプセルと判定箱の衝突設定と実際の重なりを照合する。 */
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

/** @brief 権限を持つ側で領域内のキャラクターを監視し始める。 */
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

/** @brief 滞在中のキャラクターから移動状態の監視を解除する。 */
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

/** @brief 滞在中の再判定とデバッグ描画を必要に応じて行う。 */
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

/** @brief 派生クラスが追加の発動条件を指定するための判定口。 */
bool ALeeClimbTriggerVolume::MeetsActivationCondition(const ACharacter&) const
{
	return true;
}

/** @brief 移動モードが変わらない間も再判定するか調べる。 */
bool ALeeClimbTriggerVolume::PollsMovementWhileOccupied() const
{
	return false;
}

/** @brief 派生クラスで領域ごとの発動処理を定義する。 */
void ALeeClimbTriggerVolume::Activate(ACharacter&, ALeeClimbGameMode&)
{
}

/** @brief 判定箱以外の補助表示を派生クラスで追加する。 */
void ALeeClimbTriggerVolume::DrawExtraDebug() const
{
}

/** @brief カプセルの進入だけを監視開始の対象にする。 */
void ALeeClimbTriggerVolume::HandleBeginOverlap(UPrimitiveComponent*, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, int32, bool, const FHitResult&)
{
	ACharacter* Character = Cast<ACharacter>(OtherActor);
	if (Character && OtherComponent == Character->GetCapsuleComponent())
	{
		ObserveCharacter(Character);
	}
}

/** @brief カプセルが退出したら発動履歴と移動監視を解除する。 */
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

/** @brief 着地などで移動モードが変わった時に発動条件を再判定する。 */
void ALeeClimbTriggerVolume::HandleMovementModeChanged(ACharacter* Character, EMovementMode, uint8)
{
	EvaluateCharacter(Character);
}

/** @brief 滞在中の発動済みフラグを維持しながら移動監視を登録する。 */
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

/** @brief 操作権と発動条件を確認し、同じ滞在中は一度だけ通知する。 */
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
		/** @brief 通知先から再評価されても二重に発動しないよう、先に滞在履歴を確定する。 */
		*bActivated = true;
		Activate(*Character, *GameMode);
	}
}

/** @brief 再判定待ちの滞在者とデバッグ描画の有無から更新の要否を決める。 */
void ALeeClimbTriggerVolume::UpdateTickEnabled()
{
	const bool bHasPendingOccupant = HasAuthority() && PollsMovementWhileOccupied()
		&& Algo::AnyOf(Occupants, [](const TPair<TWeakObjectPtr<ACharacter>, bool>& Occupant)
		{
			return Occupant.Key.IsValid() && !Occupant.Value;
		});
	SetActorTickEnabled(DrawsDebugInThisWorld() || bHasPendingOccupant);
}

/** @brief 現在のワールドで判定領域を可視化できるか調べる。 */
bool ALeeClimbTriggerVolume::DrawsDebugInThisWorld() const
{
#if WITH_EDITOR && ENABLE_DRAW_DEBUG
	return DebugColor != FColor::Transparent && GetWorld() && GetWorld()->WorldType == EWorldType::PIE;
#else
	return false;
#endif
}
// 2026.12.18 李奕勋 end
