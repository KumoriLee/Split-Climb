// 2026.12.18 李奕勋 start
#include "Lee/LeeCheckpointEditor.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Editor.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameMapsSettings.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "Lee/Actor/LeeClimbCheckpoint.h"
#include "Lee/Actor/LeeClimbFallZone.h"
#include "Lee/Actor/LeeClimbTriggerVolume.h"
#include "Lee/GameFramework/LeeClimbGameMode.h"
#include "LevelUtils.h"
#include "ScopedTransaction.h"
#include "UObject/UnrealType.h"

namespace LeeCheckpointEditor
{
/** @brief 現在編集中のワールドをエディタから取得する。 */
UWorld* GetWorld()
{
	return GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
}

/** @brief マップの指定を優先し、未指定ならプロジェクト既定のゲームモードを解決する。 */
const AGameModeBase* GetGameMode(UWorld& World)
{
	const AWorldSettings* WorldSettings = World.GetWorldSettings();
	UClass* ModeClass = WorldSettings ? WorldSettings->DefaultGameMode.Get() : nullptr;
	if (!ModeClass)
	{
		ModeClass = FSoftClassPath(UGameMapsSettings::GetGlobalDefaultGameMode()).TryLoadClass<AGameModeBase>();
	}
	return ModeClass ? ModeClass->GetDefaultObject<AGameModeBase>() : nullptr;
}

/** @brief 編集中のマップへの所属、PIE の停止、レベルのロック状態を確認する。 */
bool CanEdit(const AActor* Actor)
{
	return IsValid(Actor) && GEditor && !GEditor->PlayWorld && Actor->GetWorld() == GetWorld()
		&& !FLevelUtils::IsLevelLocked(Actor->GetLevel());
}

/** @brief エディタ上の選択を対象アクタと指定部品に合わせる。 */
void Select(AActor& Actor, USceneComponent* Component)
{
	if (GEditor && Actor.GetWorld() == GetWorld() && !GEditor->PlayWorld)
	{
		GEditor->SelectNone(false, true);
		GEditor->SelectActor(&Actor, true, false);
		if (Component)
		{
			GEditor->SelectComponent(Component, true, true);
		}
		GEditor->NoteSelectionChange();
	}
}

/** @brief チェックポイントの復帰位置を示す部品をリフレクション経由で取得する。 */
USceneComponent* GetSpawnPoint(ALeeClimbCheckpoint& Checkpoint)
{
	const FObjectProperty* Property = FindFieldChecked<FObjectProperty>(ALeeClimbCheckpoint::StaticClass(), TEXT("SpawnPoint"));
	return Cast<USceneComponent>(Property->GetObjectPropertyValue_InContainer(&Checkpoint));
}

/** @brief 変更履歴に記録できる形でチェックポイントの通過順を書き込む。 */
void SetOrder(ALeeClimbCheckpoint& Checkpoint, int32 Order)
{
	FIntProperty* Property = FindFieldChecked<FIntProperty>(ALeeClimbCheckpoint::StaticClass(), TEXT("CheckpointOrder"));
	Checkpoint.Modify();
	Checkpoint.PreEditChange(Property);
	Property->SetPropertyValue_InContainer(&Checkpoint, Order);
	FPropertyChangedEvent Event(Property, EPropertyChangeType::ValueSet);
	Checkpoint.PostEditChangeProperty(Event);
}

/** @brief 落下領域が優先する復帰先を読み取る。 */
ALeeClimbCheckpoint* GetFallTarget(ALeeClimbFallZone& Zone)
{
	const FObjectProperty* Property = FindFieldChecked<FObjectProperty>(ALeeClimbFallZone::StaticClass(), TEXT("OverrideTargetCheckpoint"));
	return Cast<ALeeClimbCheckpoint>(Property->GetObjectPropertyValue_InContainer(&Zone));
}

/** @brief 落下領域の復帰先を変更し、エディタに通知する。 */
void SetFallTarget(ALeeClimbFallZone& Zone, ALeeClimbCheckpoint* Target)
{
	FObjectProperty* Property = FindFieldChecked<FObjectProperty>(ALeeClimbFallZone::StaticClass(), TEXT("OverrideTargetCheckpoint"));
	Zone.Modify();
	Zone.PreEditChange(Property);
	Property->SetObjectPropertyValue_InContainer(&Zone, Target);
	FPropertyChangedEvent Event(Property, EPropertyChangeType::ValueSet);
	Zone.PostEditChangeProperty(Event);
}

/** @brief 歩行可能な面でカプセルの収まりを確認し、一意の識別子と次の順番で配置する。 */
ALeeClimbCheckpoint* Place(UWorld& World, const FVector& Origin, const FVector& Direction, FText& Result)
{
	ULevel* Level = World.GetCurrentLevel();
	if (&World != GetWorld() || !Level || !GEditor || GEditor->PlayWorld || FLevelUtils::IsLevelLocked(Level))
	{
		Result = INVTEXT("当前关卡无法编辑。");
		return nullptr;
	}

	const ALeeClimbGameMode* GameMode = Cast<ALeeClimbGameMode>(GetGameMode(World));
	const ACharacter* Character = GameMode && GameMode->DefaultPawnClass
		? Cast<ACharacter>(GameMode->DefaultPawnClass->GetDefaultObject()) : nullptr;
	const UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
	if (!Capsule || !Character->GetCharacterMovement())
	{
		Result = INVTEXT("请为当前关卡使用主游戏模式并配置带胶囊的默认角色。");
		return nullptr;
	}

	FHitResult Surface;
	const FCollisionQueryParams PickParams(SCENE_QUERY_STAT(LeeCheckpointPick), true);
	if (!World.LineTraceSingleByChannel(Surface, Origin, Origin + Direction * HALF_WORLD_MAX, ECC_Visibility, PickParams)
		|| !Character->GetCharacterMovement()->IsWalkable(Surface))
	{
		Result = INVTEXT("请点击角色可以站立的平台顶面。");
		return nullptr;
	}

	/** @brief プレイヤーと同じカプセルおよび応答設定で足場と頭上の空間を確認する。 */
	/** @brief 表示用メッシュへの命中だけでは立てるとは限らないため、実際のキャラクターと同じカプセルで床を探す。 */
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight());
	const ECollisionChannel Channel = Capsule->GetCollisionObjectType();
	const FCollisionResponseParams Response(Capsule->GetCollisionResponseToChannels());
	const FCollisionQueryParams FloorParams(SCENE_QUERY_STAT(LeeCheckpointFloor), false);
	const FVector Up = FVector::UpVector;
	const FVector Above = Surface.ImpactPoint + Up * (Shape.GetCapsuleHalfHeight() + Shape.GetCapsuleRadius() + 4.0);
	FHitResult Floor;
	if (!World.SweepSingleByChannel(Floor, Above, Surface.ImpactPoint, FQuat::Identity, Channel, Shape, FloorParams, Response)
		|| Floor.bStartPenetrating || !Character->GetCharacterMovement()->IsWalkable(Floor)
		|| Floor.GetComponent() != Surface.GetComponent())
	{
		Result = INVTEXT("这里无法容纳角色胶囊，请点击平台内侧或更开阔的位置。");
		return nullptr;
	}
	const FVector SpawnLocation = Floor.Location + Up * 2.0;
	if (World.OverlapBlockingTestByChannel(SpawnLocation, FQuat::Identity, Channel, Shape, FloorParams, Response))
	{
		Result = INVTEXT("归位位置受到阻挡，请换一个位置。");
		return nullptr;
	}

	UClass* Type = LoadClass<ALeeClimbCheckpoint>(nullptr, TEXT("/Game/Blueprints/GameFlow/BP_MainCheckpoint.BP_MainCheckpoint_C"));
	if (!Type || !GetSpawnPoint(*Type->GetDefaultObject<ALeeClimbCheckpoint>()))
	{
		Result = INVTEXT("找不到检查点蓝图或它的归位组件。");
		return nullptr;
	}
	int32 LastOrder = INDEX_NONE;
	TSet<FName> UsedIds;
	for (TActorIterator<ALeeClimbCheckpoint> It(&World); It; ++It)
	{
		LastOrder = FMath::Max(LastOrder, It->GetCheckpointOrder());
		UsedIds.Add(It->GetCheckpointId());
	}
	if (LastOrder == MAX_int32)
	{
		Result = INVTEXT("当前最大序号已达上限，请先调整已有检查点序号。");
		return nullptr;
	}
	const int32 Order = LastOrder + 1;
	int64 Suffix = Order;
	FName Id;
	do
	{
		Id = FName(FString::Printf(TEXT("CP_%lld"), static_cast<long long>(Suffix++)));
	} while (UsedIds.Contains(Id));

	FScopedTransaction Transaction(INVTEXT("放置检查点"));
	ALeeClimbCheckpoint* Point = Cast<ALeeClimbCheckpoint>(GEditor->AddActor(Level, Type, FTransform(SpawnLocation), true));
	if (!Point)
	{
		Transaction.Cancel();
		Result = INVTEXT("添加检查点失败。");
		return nullptr;
	}
	Point->Modify();
	const FNameProperty* IdProperty = FindFieldChecked<FNameProperty>(ALeeClimbCheckpoint::StaticClass(), TEXT("CheckpointId"));
	IdProperty->SetPropertyValue_InContainer(Point, Id);
	SetOrder(*Point, Order);
	if (USceneComponent* Spawn = GetSpawnPoint(*Point))
	{
		Spawn->Modify();
		Spawn->SetWorldLocation(SpawnLocation);
	}
	Point->SetActorLabel(Id.ToString());
	Point->MarkPackageDirty();
	GEditor->RedrawLevelEditingViewports();
	Result = FText::Format(INVTEXT("已放置 {0}，序号 {1}。"), FText::FromName(Id), FText::AsNumber(Order));
	return Point;
}

/** @brief 会話領域は表面の手前、ゴール領域は足場の上に初期配置する。 */
AActor* PlaceZone(UWorld& World, EPlacementKind Kind, const FVector& Origin, const FVector& Direction, FText& Result)
{
	ULevel* Level = World.GetCurrentLevel();
	if (&World != GetWorld() || !Level || !GEditor || GEditor->PlayWorld || FLevelUtils::IsLevelLocked(Level))
	{
		Result = INVTEXT("当前关卡无法编辑。");
		return nullptr;
	}

	const auto* GameMode = Cast<ALeeClimbGameMode>(GetGameMode(World));
	if (!GameMode)
	{
		Result = INVTEXT("请先在世界设置中为当前关卡选用主游戏模式。");
		return nullptr;
	}

	const bool bGoal = Kind == EPlacementKind::Goal;
	FHitResult Surface;
	const FCollisionQueryParams PickParams(SCENE_QUERY_STAT(LeeFlowZonePick), true);
	if (!World.LineTraceSingleByChannel(Surface, Origin, Origin + Direction * HALF_WORLD_MAX, ECC_Visibility, PickParams))
	{
		Result = INVTEXT("请点击视口中可选取的表面。");
		return nullptr;
	}
	if (bGoal)
	{
		const ACharacter* Character = GameMode->DefaultPawnClass
			? Cast<ACharacter>(GameMode->DefaultPawnClass->GetDefaultObject()) : nullptr;
		const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
		if (!Movement || !Movement->IsWalkable(Surface))
		{
			Result = INVTEXT("请把终点区放在默认角色可以站立的平台顶面。");
			return nullptr;
		}
	}

	const TCHAR* ClassPath = bGoal
		? TEXT("/Game/Blueprints/GameFlow/BP_MainGoalZone.BP_MainGoalZone_C")
		: TEXT("/Game/Blueprints/GameFlow/BP_MainNarrativeTrigger.BP_MainNarrativeTrigger_C");
	UClass* Class = LoadClass<ALeeClimbTriggerVolume>(nullptr, ClassPath);
	const ALeeClimbTriggerVolume* Defaults = Class ? Class->GetDefaultObject<ALeeClimbTriggerVolume>() : nullptr;
	const UBoxComponent* Box = Defaults ? Cast<UBoxComponent>(Defaults->GetRootComponent()) : nullptr;
	if (!Box)
	{
		Result = INVTEXT("找不到对应触发区蓝图的盒组件。");
		return nullptr;
	}

	const FVector Normal = bGoal ? FVector::UpVector : Surface.ImpactNormal.GetSafeNormal();
	const double BoxOffset = FVector::DotProduct(Normal.GetAbs(), Box->GetScaledBoxExtent());
	const FVector Location = Surface.ImpactPoint + Normal * (BoxOffset + 1.0);
	FScopedTransaction Transaction(bGoal ? INVTEXT("放置终点区") : INVTEXT("放置提示区"));
	AActor* Zone = GEditor->AddActor(Level, Class, FTransform(Location), true);
	if (!Zone)
	{
		Transaction.Cancel();
		Result = INVTEXT("添加触发区失败。");
		return nullptr;
	}
	GEditor->RedrawLevelEditingViewports();
	Result = bGoal ? INVTEXT("已放置终点区。") : INVTEXT("已放置提示区，请在详情中填写提示标签。");
	return Zone;
}
}
// 2026.12.18 李奕勋 end
