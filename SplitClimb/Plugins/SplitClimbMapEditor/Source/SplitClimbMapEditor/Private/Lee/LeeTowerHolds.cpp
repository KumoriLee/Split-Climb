// 2026.12.18 李奕勋 start
#include "Lee/LeeTowerHolds.h"

#include "Lee/LeeClimbSurfaceBake.h"
#include "Lee/LeeMapEditorTypes.h"
#include "Lee/LeeMeshKind.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "LevelUtils.h"
#include "Materials/MaterialInterface.h"
#include "ScopedTransaction.h"
#include "UObject/UnrealType.h"

// 2026.12.17 Lee start
namespace LeeTowerHolds
{
/** @brief 対象の種類に対応する標準設定を選ぶ。 */
TConstArrayView<FPreset> Presets(EKind Kind)
{
	static const FPreset Fixed[] = {
		{TEXT("普通岩点"), {}, TEXT("Block_WestEast_Main"), TEXT("Ash")},
		// 2026.12.17 Lee start
		{TEXT("低位防卡死点"), {EKind::Fixed, {50, 45}}, TEXT("Block_WestEast_Main"), TEXT("Ash")},
		// 2026.12.17 Lee end
		{TEXT("雪面岩点"), {EKind::Fixed, {60, 45}}, TEXT("Block_Summit_Snow"), TEXT("Pale")},
		{TEXT("过渡桥"), {EKind::Fixed, {90, 36}}, TEXT("Block_TempSwingBridge"), TEXT("Oak"), true},
		{TEXT("外探救命点"), {EKind::Fixed, {50, 48}}, TEXT("Block_Overhang_Rescue"), TEXT("Cyan"), false, false, -35},
		{TEXT("挂环锚点"), {EKind::Fixed, {60, 50}}, TEXT("Block_WestEast_Main"), TEXT("Ash"), false, true}
	};
	// 2026.12.17 Lee start
	// static const FPreset Timed[] = {
	// {TEXT("接力"), {EKind::Timed}},
	// {TEXT("教学"), {EKind::Timed, {65, 45}, 3.5f, 1.f}},
	// {TEXT("双手宽面"), {EKind::Timed, {70, 45}}},
	// {TEXT("东壁"), {EKind::Timed, {55, 45}, 2.8f}},
	// {TEXT("限时挂环"), {EKind::Timed, {65, 50}, 4.5f}, nullptr, nullptr, false, true},
	// {TEXT("冲顶"), {EKind::Timed, {55, 45}, 2.2f}}
	// };
	// static const auto Wheel = [](float Radius, float Speed)
	// {
	// FSettings S{EKind::Wheel};
	// S.Radius = Radius;
	// S.Speed = FMath::Abs(Speed);
	// S.bClockwise = Speed > 0;
	// return S;
	// };
	// static const FPreset Wheels[] = {
	// {TEXT("教学轮"), Wheel(140, 25)}, {TEXT("双轮左"), Wheel(145, 30)},
	// {TEXT("双轮右"), Wheel(145, -34)}, {TEXT("终极轮"), Wheel(135, -38)}
	// };
	// 2026.12.17 Lee start
	// static const FPreset Timed[] = {
	// 	{TEXT("教学"), {EKind::Timed, {75, 50}, 5.5f, 1.f}},
	// 	{TEXT("进阶"), {EKind::Timed, {65, 48}, 4.8f, 1.2f}},
	// 	{TEXT("烟囱"), {EKind::Timed, {60, 45}, 4.2f, 1.3f}},
	// 	{TEXT("深井核心"), {EKind::Timed, {70, 48}, 4.f, 1.3f}},
	// 	{TEXT("防双抓快切"), {EKind::Timed, {58, 44}, 3.2f, 2.4f}},
	// 	{TEXT("冲顶"), {EKind::Timed, {60, 45}, 3.4f, 1.4f}}
	// };
	/** @brief 新規配置時の耐久時間を従来の三分の二にする。 */
	static const FPreset Timed[] = {
		{TEXT("教学"), {EKind::Timed, {75, 50}, 5.5f * 2.f / 3.f, 1.f}},
		{TEXT("进阶"), {EKind::Timed, {65, 48}, 4.8f * 2.f / 3.f, 1.2f}},
		{TEXT("烟囱"), {EKind::Timed, {60, 45}, 4.2f * 2.f / 3.f, 1.3f}},
		{TEXT("深井核心"), {EKind::Timed, {70, 48}, 4.f * 2.f / 3.f, 1.3f}},
		{TEXT("防双抓快切"), {EKind::Timed, {58, 44}, 3.2f * 2.f / 3.f, 2.4f}},
		{TEXT("冲顶"), {EKind::Timed, {60, 45}, 3.4f * 2.f / 3.f, 1.4f}}
	};
	// 2026.12.17 Lee end
	static const auto Wheel = [](float Radius, float Speed, int32 HoldCount = 4)
	{
		FSettings S{EKind::Wheel};
		S.Radius = Radius;
		S.Speed = FMath::Abs(Speed);
		S.bClockwise = Speed > 0;
		S.Count = HoldCount;
		return S;
	};
	static const FPreset Wheels[] = {
		{TEXT("教学轮"), Wheel(115, 16)}, {TEXT("双轮左"), Wheel(140, 20)},
		{TEXT("双轮右"), Wheel(140, -22)}, {TEXT("迷你快轮"), Wheel(85, -36, 2)},
		{TEXT("终极轮"), Wheel(135, -26)}
	};
	// 2026.12.17 Lee end
	if (Kind == EKind::Timed) return Timed;
	if (Kind == EKind::Wheel) return Wheels;
	return Fixed;
}

/** @brief 種類に応じて寸法、時間、回転速度と個数の範囲を検証する。 */
bool FSettings::IsValidInput() const
{
	if (Kind == EKind::Wheel)
	{
		return FMath::IsFinite(Radius) && Radius >= 40 && FMath::IsFinite(Speed) && Speed >= 0
			&& FMath::IsFinite(Angle) && Count >= 1 && Count <= 24;
	}
	return !Size.ContainsNaN() && Size.X >= 1 && Size.Y >= 1 && (Kind == EKind::Fixed ||
		(FMath::IsFinite(Lifetime) && Lifetime >= .1f && FMath::IsFinite(DualMultiplier) && DualMultiplier >= 1
			&& FMath::IsFinite(RespawnDelay) && RespawnDelay >= .1f));
}

/**
 * @brief ゲームモジュールに直接依存せず動的ホールドのクラスを検索する。
 * @param Kind 操作対象のホールド種別。
 * @return 読込済みの該当クラス。未解決なら nullptr。
 */
static UClass* NativeClass(EKind Kind)
{
	return FindObject<UClass>(nullptr, Kind == EKind::Timed
		? TEXT("/Script/SplitClimb.LeeTimedClimbHold") : TEXT("/Script/SplitClimb.LeeFerrisWheelHold"));
}

/** @brief 固定型はホールド判定、動的な型はクラスで照合する。 */
bool Matches(AActor* Actor, EKind Kind)
{
	if (!IsValid(Actor) || Actor->IsActorBeingDestroyed()) return false;
	if (Kind == EKind::Fixed) return LeeClimbSurfaceBake::IsHoldActor(Actor);
	UClass* Class = NativeClass(Kind);
	return Class && Actor->IsA(Class);
}

/** @brief プラグインからゲームモジュールへ直接依存せず、全プロパティの型を変更前に確認する。 */
struct FFields
{
	/** @brief 崩落時間、両手倍率、復元待ち時間と回転輪の速度、角度、半径に対応する数値プロパティ。 */
	FFloatProperty *Lifetime, *Dual, *Delay, *Speed, *Angle, *Radius;
	/** @brief 崩落岩の正面寸法を格納する二次元ベクトルのプロパティ。 */
	FStructProperty* Size;
	/** @brief 回転輪に取り付けるグリップ数のプロパティ。 */
	FIntProperty* Count;
	/** @brief グリップを直立させる設定のプロパティ。 */
	FBoolProperty* Upright;

	/**
	 * @brief 編集対象の種類に応じて必要なプロパティの名前と型を検証する。
	 * @param Actor 編集対象のアクタ。
	 * @param Kind 操作対象のホールド種別。
	 * @return 全項目を安全に参照できれば true。
	 */
	bool Bind(AActor& Actor, EKind Kind)
	{
		if (Kind == EKind::Fixed || !Matches(&Actor, Kind)) return false;
		UClass* Class = Actor.GetClass();
		if (Kind == EKind::Timed)
		{
			Lifetime = FindFProperty<FFloatProperty>(Class, TEXT("Lifetime"));
			Dual = FindFProperty<FFloatProperty>(Class, TEXT("DualMultiplier"));
			Delay = FindFProperty<FFloatProperty>(Class, TEXT("RespawnDelay"));
			Size = FindFProperty<FStructProperty>(Class, TEXT("FaceSize"));
			return Lifetime && Dual && Delay && Size && Size->Struct == TBaseStructure<FVector2D>::Get();
		}
		Speed = FindFProperty<FFloatProperty>(Class, TEXT("AngularSpeedDegPerSec"));
		Angle = FindFProperty<FFloatProperty>(Class, TEXT("InitialAngleDeg"));
		Radius = FindFProperty<FFloatProperty>(Class, TEXT("WheelRadius"));
		Count = FindFProperty<FIntProperty>(Class, TEXT("HoldCount"));
		Upright = FindFProperty<FBoolProperty>(Class, TEXT("bKeepHoldsUpright"));
		return Speed && Angle && Radius && Count && Upright;
	}
};

/** @brief 指定種類の動的ホールドから編集可能な値を読み出す。 */
bool Read(AActor* Actor, FSettings& Out)
{
	FFields P{};
	if (!IsValid(Actor) || !P.Bind(*Actor, Out.Kind)) return false;
	if (Out.Kind == EKind::Timed)
	{
		Out.Lifetime = P.Lifetime->GetPropertyValue_InContainer(Actor);
		Out.DualMultiplier = P.Dual->GetPropertyValue_InContainer(Actor);
		Out.RespawnDelay = P.Delay->GetPropertyValue_InContainer(Actor);
		Out.Size = *P.Size->ContainerPtrToValuePtr<FVector2D>(Actor);
	}
	else
	{
		const float Speed = P.Speed->GetPropertyValue_InContainer(Actor);
		Out.bClockwise = Speed >= 0;
		Out.Speed = FMath::Abs(Speed);
		Out.Angle = P.Angle->GetPropertyValue_InContainer(Actor);
		Out.Radius = P.Radius->GetPropertyValue_InContainer(Actor);
		Out.Count = P.Count->GetPropertyValue_InContainer(Actor);
		Out.bUpright = P.Upright->GetPropertyValue_InContainer(Actor);
	}
	return true;
}

/**
 * @brief 現在の編集ワールドとレベルのロック状態を調べる。
 * @param Level 操作対象のレベル。
 * @return レベルに書き込める場合は true。
 */
static bool Writable(ULevel* Level)
{
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext(false).World() : nullptr;
	return World && World->WorldType == EWorldType::Editor && !GEditor->PlayWorld && IsValid(Level)
		&& World->GetCurrentLevel() == Level && !FLevelUtils::IsLevelLocked(Level) && Level->bIsVisible;
}

/**
 * @brief 照合済みの設定をプロパティに反映して編集通知を送る。
 * @param Actor 編集対象のアクタ。
 * @param S アクタに書き込む設定。
 * @param Error 失敗時に呼び出し元へ返す理由。
 * @return 書き込みに成功した場合は true。
 */
static bool Write(AActor& Actor, const FSettings& S, FString& Error)
{
	FFields P{};
	if (!P.Bind(Actor, S.Kind))
	{
		Error = TEXT("运行时类或属性不匹配，请核对工程版本。");
		return false;
	}
	Actor.Modify();
	Actor.PreEditChange(nullptr);
	if (S.Kind == EKind::Timed)
	{
		P.Lifetime->SetPropertyValue_InContainer(&Actor, S.Lifetime);
		P.Dual->SetPropertyValue_InContainer(&Actor, S.DualMultiplier);
		P.Delay->SetPropertyValue_InContainer(&Actor, S.RespawnDelay);
		*P.Size->ContainerPtrToValuePtr<FVector2D>(&Actor) = S.Size;
	}
	else
	{
		P.Speed->SetPropertyValue_InContainer(&Actor, S.SignedSpeed());
		P.Radius->SetPropertyValue_InContainer(&Actor, S.Radius);
		P.Angle->SetPropertyValue_InContainer(&Actor, S.Angle);
		P.Count->SetPropertyValue_InContainer(&Actor, S.Count);
		P.Upright->SetPropertyValue_InContainer(&Actor, S.bUpright);
	}
	Actor.PostEditChange();
	Actor.MarkPackageDirty();
	return true;
}

/** @brief 編集権と入力値を検証して既存の動的ホールドを更新する。 */
bool Update(AActor& Actor, const FSettings& S, FString& Error)
{
	if (!Writable(Actor.GetLevel()) || !S.IsValidInput() || !Actor.IsEditable())
	{
		Error = TEXT("请检查参数范围、当前层锁定状态与 PIE 状态。");
		return false;
	}
	const FScopedTransaction Transaction(NSLOCTEXT("LeeTower", "Edit", "调整垂直岩点参数"));
	return Write(Actor, S, Error);
}

/**
 * @brief 塔の素材名から参照パスを組み立てて指定型で読み込む。
 * @param Name 素材のオブジェクト名。
 * @return 読み込んだ素材。失敗時は nullptr。
 */
template<class T>
static T* Asset(const FString& Name)
{
	return LoadObject<T>(nullptr, *FString::Printf(TEXT("/Game/Art/ReleaseMechanics/%s.%s"), *Name, *Name));
}

/** @brief 今回生成したアクタだけを失敗時に逆順に取り消す。 */
struct FPlacement
{
	/** @brief 一括配置の生成先となるレベル。 */
	ULevel& Level;
	/** @brief 途中失敗時に巻き戻すため生成順に記録したアクタ。 */
	TArray<AActor*> Created;
	/** @brief 必要な部品の生成と設定がすべて完了したか。 */
	bool bDone = false;

	/**
	 * @brief 生成したアクタを失敗時の取り消し対象に追加する。
	 * @param Class 生成するアクタのクラス。
	 * @param Transform アクタに適用するワールド変換。
	 * @return 新しいアクタ。生成失敗時は nullptr。
	 */
	AActor* Add(UClass* Class, const FTransform& Transform)
	{
		AActor* Actor = GEditor->AddActor(&Level, Class, Transform, true, RF_Transactional, false);
		if (Actor)
		{
			Created.Add(Actor);
			Actor->Modify();
		}
		return Actor;
	}

	/** @brief 配置が完了しなかった場合だけ生成順の逆順にアクタを片付ける。 */
	~FPlacement()
	{
		if (!bDone)
		{
			for (int32 I = Created.Num() - 1; I >= 0; --I)
			{
				if (IsValid(Created[I])) Level.GetWorld()->EditorDestroyActor(Created[I], true);
			}
		}
	}
};

/**
 * @brief 指定名の部品に表示メッシュを設定する。
 * @param Actor 編集対象のアクタ。
 * @param Name メッシュを設定する部品名。
 * @param Mesh 表示に使う静的メッシュ。
 * @return 既に同じメッシュの場合も含めて設定済みなら true。
 */
static bool SetMesh(AActor& Actor, FName Name, UStaticMesh* Mesh)
{
	auto* Component = FindObjectFast<UStaticMeshComponent>(&Actor, Name);
	if (!Component) return false;
	Component->Modify();
	return Component->SetStaticMesh(Mesh) || Component->GetStaticMesh() == Mesh;
}

/**
 * @brief 参照先の型が一致するオブジェクトプロパティだけに書き込む。
 * @param Actor 編集対象のアクタ。
 * @param Name 参照を書き込むプロパティ名。
 * @param Object 設定するアセット。
 * @return 指定のプロパティを設定できれば true。
 */
static bool SetAsset(AActor& Actor, FName Name, UObject* Object)
{
	auto* Field = FindFProperty<FObjectProperty>(Actor.GetClass(), Name);
	if (!Field || !Object->IsA(Field->PropertyClass)) return false;
	Field->SetObjectPropertyValue_InContainer(&Actor, Object);
	return true;
}

/** @brief 必要な素材を先に確認し、ホールドと付属物を一つの操作として配置する。 */
AActor* Place(ULevel& Level, const FPreset& Preset, const FSettings& S, FVector Point, UClass* FixedClass, FString& Error)
{
	const bool bFixed = S.Kind == EKind::Fixed;
	const bool bWheel = S.Kind == EKind::Wheel;
	if (!Writable(&Level) || !S.IsValidInput() || Point.ContainsNaN() || S.Kind != Preset.Settings.Kind)
	{
		Error = TEXT("请检查参数、当前层可见性与锁定状态，并退出 PIE。");
		return nullptr;
	}

	UClass* Class = bFixed ? FixedClass : NativeClass(S.Kind);
	auto* Mesh = Asset<UStaticMesh>(bFixed ? TEXT("SM_Knuckle") : bWheel ? TEXT("SM_HaulWheel") : TEXT("SM_Fault"));
	auto* Material = bWheel ? nullptr : Asset<UMaterialInterface>(FString(TEXT("M_RM_")) + (bFixed ? Preset.Material : TEXT("Ghost")));
	auto* Hub = bWheel ? Asset<UStaticMesh>(TEXT("SM_Headstock")) : nullptr;
	auto* Bars = bWheel ? Asset<UStaticMesh>(TEXT("SM_MountedGondola")) : nullptr;
	auto* Ring = Preset.bRing ? Asset<UStaticMesh>(TEXT("SM_Eye")) : nullptr;
	if (!Class || !Mesh || (bWheel ? (!Hub || !Bars) : !Material) || (Preset.bRing && !Ring))
	{
		Error = TEXT("缺少运行时类、抓点蓝图或垂直塔模型与材质。");
		return nullptr;
	}

	Error = TEXT("创建失败，请核对抓点组件和区块。");
	const FScopedTransaction Transaction(NSLOCTEXT("LeeTower", "Place", "放置垂直岩点"));
	FPlacement Batch{Level, {}};
	AActor* Hold = nullptr;
	if (bFixed)
	{
		ATargetPoint* Marker = nullptr;
		for (AActor* Actor : Level.Actors)
		{
			if (IsValid(Actor) && Actor->bIsEditorOnlyActor && Actor->ActorHasTag(LeeClimbSurfaceBake::BlockMarkerTag)
				&& Actor->GetActorLabel() == Preset.Block && Actor->IsA<ATargetPoint>())
			{
				if (Marker)
				{
					Error = TEXT("有重名抓握区块，请先区分区块名称。");
					return nullptr;
				}
				Marker = CastChecked<ATargetPoint>(Actor);
			}
		}
		if (!Marker)
		{
			Point.X = Preset.PlaneX;
			Marker = Cast<ATargetPoint>(Batch.Add(ATargetPoint::StaticClass(), FTransform(Point)));
			if (!Marker) return nullptr;
			Marker->SetActorLabel(Preset.Block);
			Marker->bIsEditorOnlyActor = true;
			Marker->SetActorEnableCollision(false);
			Marker->SetLockLocation(true);
			Marker->Tags.AddUnique(LeeClimbSurfaceBake::BlockMarkerTag);
		}
		Point.X = Marker->GetActorLocation().X;
		if (!Marker->GetActorGuid().IsValid()) return nullptr;
		auto* Rock = Cast<AStaticMeshActor>(Batch.Add(AStaticMeshActor::StaticClass(), FTransform(Point)));
		if (!Rock) return nullptr;
		UStaticMeshComponent* Comp = Rock->GetStaticMeshComponent();
		Comp->Modify();
		Comp->SetStaticMesh(Mesh);
		/** @brief AddActor は配置時にスケールを初期化するため、貼り付けと焼き込みの前に明示する。 */
		Rock->SetActorScale3D(FVector(1, S.Size.X / 53., S.Size.Y / 43.));
		for (int32 Slot = 0; Slot < Comp->GetNumMaterials(); ++Slot) Comp->SetMaterial(Slot, Material);
		LeeMeshKind::SetKind(*Rock, LeeMeshKind::EKind::Hold, false);
		LeeMeshKind::ApplyPawnCollision(*Rock, LeeMeshKind::EPawnCollision::Ignore);
		Comp->SetGenerateOverlapEvents(false);

		Hold = Batch.Add(Class, FTransform(FRotator(0, 90, 0), Point));
		if (!Matches(Hold, EKind::Fixed)) return nullptr;
		UBoxComponent* Box = LeeClimbSurfaceBake::GetHoldBox(Hold);
		Box->Modify();
		Box->SetBoxExtent(FVector(S.Size.X / 2, 10, S.Size.Y / 2));
		Box->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Ignore);
		if (!Hold->AttachToComponent(Comp, FAttachmentTransformRules::KeepWorldTransform)) return nullptr;
		Hold->Tags.Remove(LeeMapEditor::HoldWeakTag);
		Hold->Tags.AddUnique(LeeMapEditor::HoldStrongTag);
		LeeClimbSurfaceBake::SetHoldBlockId(Hold, Marker->GetActorGuid());
		if (Preset.bBridge)
		{
			Rock->Tags.AddUnique(TEXT("ReleaseBridge"));
			Hold->Tags.AddUnique(TEXT("ReleaseBridge"));
		}
		TArray<FVector> Triangles;
		if (!LeeClimbSurfaceBake::Bake(Hold, Comp, Error)) return nullptr;
		if (!LeeClimbSurfaceBake::ReadPlaneWorldTriangles(Hold, Triangles) || Triangles.IsEmpty())
		{
			Error = TEXT("没有可抓取的三角形，请检查尺寸和区块裁切范围。");
			return nullptr;
		}
	}
	else
	{
	// 2026.12.17 Lee start
	// /** @brief 厚さ 2 cm のグリップ前面を指定した X に合わせる。 */
	// Hold = Batch.Add(Class, FTransform(Point + FVector(1, 0, 0)));
		/** @brief 設計図と同じワールド座標を回転軸と崩落岩の中心に使う。 */
		Hold = Batch.Add(Class, FTransform(Point));
	// 2026.12.17 Lee end
		if (!Hold) return nullptr;
		const bool bReady = bWheel
			? SetMesh(*Hold, TEXT("Rotor"), Mesh) && SetMesh(*Hold, TEXT("Hub"), Hub) && SetAsset(*Hold, TEXT("HandleMesh"), Bars)
			: SetMesh(*Hold, TEXT("Rock"), Mesh) && SetAsset(*Hold, TEXT("GhostMaterial"), Material);
		if (!bReady || !Write(*Hold, S, Error)) return nullptr;
	}
	if (Ring)
	{
		auto* Eye = Cast<AStaticMeshActor>(Batch.Add(AStaticMeshActor::StaticClass(), FTransform(Point + FVector(-7, 0, 20))));
		if (!Eye) return nullptr;
		Eye->GetStaticMeshComponent()->Modify();
		if (!bFixed) Eye->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Eye->GetStaticMeshComponent()->SetStaticMesh(Ring);
		LeeMeshKind::SetKind(*Eye, LeeMeshKind::EKind::Decoration, true);
		if (!Eye->AttachToActor(bFixed ? Hold->GetAttachParentActor() : Hold, FAttachmentTransformRules::KeepWorldTransform)) return nullptr;
	}
	/** @brief 固定岩の焼き込みや回転輪の組み立てまで成功した時だけ巻き戻しを解除する。 */
	Batch.bDone = true;
	Error.Reset();
	return Hold;
}
}
// 2026.12.17 Lee end
// 2026.12.18 李奕勋 end
