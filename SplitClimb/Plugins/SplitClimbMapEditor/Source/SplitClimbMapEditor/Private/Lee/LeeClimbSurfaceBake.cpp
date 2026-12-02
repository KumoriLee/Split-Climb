#include "Lee/LeeClimbSurfaceBake.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "MeshDescription.h"
#include "ProceduralMeshComponent.h"

const FName LeeClimbSurfaceBake::SurfaceTag(TEXT("LeeClimbSurfaceBake"));

namespace
{
	/** @brief 朝外（盒体局所 +Y）とみなす法線・Up の最小ドット積（約 0.57 度以上の傾き）。 */
	constexpr double OutwardMinDot = 0.01;

	/** @brief 面とみなす三角形の最小面積の二乗（cm^4）。これ未満は退化として捨てる。 */
	constexpr double MinAreaSq = 1.0e-10;

	/**
	 * @brief ポリゴンを 1 平面で切り取る（Sutherland–Hodgman の 1 平面ステップ）。
	 *        内部（Normal·X <= D）を保持し、境界交点を補間で追加する。頂点順（周回方向）は保存される。
	 * @param InOutVerts 入出力ポリゴン頂点（盒体局所座標）。
	 * @param PlaneNormal 平面の外向き法線（単位ベクトル）。
	 * @param PlaneD 平面式 Normal·X = D。
	 */
	void ClipPolygonByPlane(TArray<FVector>& InOutVerts, const FVector& PlaneNormal, const double PlaneD)
	{
		if (InOutVerts.Num() < 3)
		{
			InOutVerts.Reset();
			return;
		}

		TArray<FVector> Kept;
		Kept.Reserve(InOutVerts.Num() + 1);

		const int32 Count = InOutVerts.Num();
		for (int32 Idx = 0; Idx < Count; ++Idx)
		{
			const FVector& Current = InOutVerts[Idx];
			const FVector& Next = InOutVerts[(Idx + 1) % Count];
			const double CurrentDist = FVector::DotProduct(PlaneNormal, Current) - PlaneD;
			const double NextDist = FVector::DotProduct(PlaneNormal, Next) - PlaneD;
			const bool bCurrentInside = CurrentDist <= KINDA_SMALL_NUMBER;
			const bool bNextInside = NextDist <= KINDA_SMALL_NUMBER;

			if (bCurrentInside)
			{
				Kept.Add(Current);
			}
			if (bCurrentInside != bNextInside)
			{
				const double Blend = CurrentDist / (CurrentDist - NextDist);
				Kept.Add(Current + (Next - Current) * Blend);
			}
		}

		InOutVerts = MoveTemp(Kept);
	}

	/**
	 * @brief 三角形の 3 頂点が盒体の 6 平面のいずれか 1 つの外側に全部あるか（高速棄却用）。
	 * @param P 三角形頂点（盒体局所座標、3 要素）。
	 * @param Half 盒体局所半寸法（GetScaledBoxExtent の絶対値）。
	 * @return 全頂点が同一平面の外側なら true（この三角形は盒体と交差しない）。
	 */
	bool AllVertsOutsideSamePlane(const FVector* P, const FVector& Half)
	{
		return (P[0].X >  Half.X && P[1].X >  Half.X && P[2].X >  Half.X)
			|| (P[0].X < -Half.X && P[1].X < -Half.X && P[2].X < -Half.X)
			|| (P[0].Y >  Half.Y && P[1].Y >  Half.Y && P[2].Y >  Half.Y)
			|| (P[0].Y < -Half.Y && P[1].Y < -Half.Y && P[2].Y < -Half.Y)
			|| (P[0].Z >  Half.Z && P[1].Z >  Half.Z && P[2].Z >  Half.Z)
			|| (P[0].Z < -Half.Z && P[1].Z < -Half.Z && P[2].Z < -Half.Z);
	}
}

bool LeeClimbSurfaceBake::Bake(AActor* Hold, UStaticMeshComponent* Rock, FString& OutMessage)
{
	OutMessage.Reset();

	if (!IsValid(Hold) || !IsValid(Rock))
	{
		OutMessage = TEXT("烘焙失败：Hold 或 Rock 参数为空 / 已销毁");
		return false;
	}

	const UWorld* HoldWorld = Hold->GetWorld();
	if (!HoldWorld || HoldWorld->IsGameWorld())
	{
		OutMessage = TEXT("烘焙失败：只能在编辑器关卡中执行（PIE / 游戏世界禁止）");
		return false;
	}

	// 抓点盒体：优先根组件，退化取首个 UBoxComponent
	UBoxComponent* BoxComp = Cast<UBoxComponent>(Hold->GetRootComponent());
	if (!BoxComp)
	{
		BoxComp = Hold->FindComponentByClass<UBoxComponent>();
	}
	if (!BoxComp)
	{
		OutMessage = TEXT("烘焙失败：抓点缺少 UBoxComponent 盒体");
		return false;
	}

	const UStaticMesh* SourceMesh = Rock->GetStaticMesh();
	if (!SourceMesh)
	{
		OutMessage = TEXT("烘焙失败：岩体组件没有静态网格");
		return false;
	}

	// LOD0 MeshDescription（const 侧内部懒加载，失败返回 null）
	FMeshDescription* MeshDesc = SourceMesh->GetMeshDescription(0);
	if (!MeshDesc)
	{
		OutMessage = TEXT("烘焙失败：岩体静态网格的 LOD0 MeshDescription 不可用");
		return false;
	}

	const FTransform BoxWorld = BoxComp->GetComponentTransform();
	const FTransform RockWorld = Rock->GetComponentTransform();

	// ミラー判定：メッシュ空間→盒体局所空間の線形部分の行列式符号。
	// 回転（単位四元数）の行列式は正のため、符号は岩体・盒体スケールの成分積だけで決まる。
	// 負（鏡像）のときは面の向き判定と出力三角形の周回方向を反転させる。
	const FMatrix MeshToBoxLinear = RockWorld.ToMatrixWithScale() * BoxWorld.ToMatrixWithScale().Inverse();
	const double MeshToBoxDet = MeshToBoxLinear.Determinant();
	const double DetSign = (MeshToBoxDet > KINDA_SMALL_NUMBER)
		? 1.0
		: ((MeshToBoxDet < -KINDA_SMALL_NUMBER) ? -1.0 : 0.0);

	// InverseTransformPosition の結果は盒体の「非スケール局所空間」座標になるため、
	// クリップ平面は GetUnscaledBoxExtent（非スケール半寸法）と対で使う
	const FVector HalfExtent = BoxComp->GetUnscaledBoxExtent().GetAbs();

	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector> Poly;
	int32 TotalTriangleCount = 0;
	int32 KeptTriangleCount = 0;

	const FTriangleArray& TriContainer = MeshDesc->Triangles();
	const auto Positions = MeshDesc->GetVertexPositions();

	for (const FTriangleID TriID : TriContainer.GetElementIDs())
	{
		++TotalTriangleCount;

		// 三角形顶点：网格空间 → 世界 → 盒体非スケール局所空間
		const TArrayView<const FVertexID> TriVerts = MeshDesc->GetTriangleVertices(TriID);
		FVector P[3];
		for (int32 CornerIdx = 0; CornerIdx < 3; ++CornerIdx)
		{
			const FVector MeshPosition = static_cast<FVector>(Positions[TriVerts[CornerIdx]]);
			const FVector WorldPosition = RockWorld.TransformPosition(MeshPosition);
			P[CornerIdx] = BoxWorld.InverseTransformPosition(WorldPosition);
		}

		// 外向き法線：UE 正面向き規約（A,B,C の外向き = (C-A)×(B-A)）を変換後位置から直接計算。
		// 鏡像（DetSign < 0）では変換後の外積が内向きに反るため、判定値に DetSign を掛けて補正する。
		const FVector TriNormal = FVector::CrossProduct(P[2] - P[0], P[1] - P[0]);
		const double AreaSq = TriNormal.SizeSquared();
		if (AreaSq < MinAreaSq)
		{
			continue;
		}
		const FVector UnitNormal = TriNormal / FMath::Sqrt(AreaSq);

		// 盒体局所 +Y（外向き）以外の面は対象外（DetSign == 0 は縮退変換として全除外）
		if (DetSign == 0.0
			|| FVector::DotProduct(UnitNormal, FVector::YAxisVector) * DetSign <= OutwardMinDot)
		{
			continue;
		}

		// 盒体と交差しない三角形の高速棄却
		if (AllVertsOutsideSamePlane(P, HalfExtent))
		{
			continue;
		}

		// 盒体局所六面で Sutherland–Hodgman クリップ（盒体内部のみ保持）
		Poly.Reset();
		Poly.Append({ P[0], P[1], P[2] });
		ClipPolygonByPlane(Poly, FVector(+1.0, 0.0, 0.0), HalfExtent.X);
		ClipPolygonByPlane(Poly, FVector(-1.0, 0.0, 0.0), HalfExtent.X);
		ClipPolygonByPlane(Poly, FVector(0.0, +1.0, 0.0), HalfExtent.Y);
		ClipPolygonByPlane(Poly, FVector(0.0, -1.0, 0.0), HalfExtent.Y);
		ClipPolygonByPlane(Poly, FVector(0.0, 0.0, +1.0), HalfExtent.Z);
		ClipPolygonByPlane(Poly, FVector(0.0, 0.0, -1.0), HalfExtent.Z);

		// 鏡像（DetSign < 0）のときは出力ポリゴンの周回方向を反転させ、正面向きを外向きへ戻す
		if (DetSign < 0.0)
		{
			const int32 NumVerts = Poly.Num();
			for (int32 Idx = 0; Idx < NumVerts / 2; ++Idx)
			{
				Swap(Poly[Idx], Poly[NumVerts - 1 - Idx]);
			}
		}

		// 扇形分割で出力（周回方向はポリゴンと同じ＝外向きを保つ）。扇形の退化三角形は捨てる
		for (int32 FanIdx = 1; FanIdx + 1 < Poly.Num(); ++FanIdx)
		{
			const FVector FanNormal = FVector::CrossProduct(Poly[FanIdx] - Poly[0], Poly[FanIdx + 1] - Poly[0]);
			if (FanNormal.SizeSquared() < MinAreaSq)
			{
				continue;
			}
			const int32 Base = Vertices.Num();
			Vertices.Add(Poly[0]);
			Vertices.Add(Poly[FanIdx]);
			Vertices.Add(Poly[FanIdx + 1]);
			Normals.Add(UnitNormal);
			Normals.Add(UnitNormal);
			Normals.Add(UnitNormal);
			Triangles.Add(Base);
			Triangles.Add(Base + 1);
			Triangles.Add(Base + 2);
			++KeptTriangleCount;
		}
	}

	// 既存の焼き込み面は再利用（重生成）。無ければ新規作成
	UProceduralMeshComponent* SurfaceComp = Cast<UProceduralMeshComponent>(FindSurface(Hold));
	const bool bReusedSurface = (SurfaceComp != nullptr);

	if (!SurfaceComp)
	{
		SurfaceComp = NewObject<UProceduralMeshComponent>(Hold, NAME_None, RF_Transactional);
		SurfaceComp->ComponentTags.AddUnique(SurfaceTag);
		SurfaceComp->bUseComplexAsSimpleCollision = true;
		SurfaceComp->SetGenerateOverlapEvents(false);
		SurfaceComp->SetCollisionObjectType(ECC_WorldStatic);
		SurfaceComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		SurfaceComp->SetCollisionResponseToAllChannels(ECR_Ignore);
		SurfaceComp->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);
		SurfaceComp->SetVisibility(false);
		SurfaceComp->SetHiddenInGame(true);
		SurfaceComp->SetCastShadow(false);
		SurfaceComp->SetMobility(BoxComp->Mobility);
		// 頂点は盒体局所座標（InverseTransformPosition の結果）で保持するため、
		// 面コンポーネントは盒体（ルート）に対して恒等の相対変換とする
		SurfaceComp->SetupAttachment(BoxComp);
		SurfaceComp->OnComponentCreated();
		// AddInstanceComponent の前に Hold を Modify し、undo でインスタンス配列ごと復元できるようにする
		Hold->Modify();
		Hold->AddInstanceComponent(SurfaceComp);
		SurfaceComp->RegisterComponent();
	}
	else
	{
		SurfaceComp->Modify();
		// 再利用時も相対変換を恒等へ戻す（位置・回転・スケールをリセット）
		SurfaceComp->SetRelativeTransform(FTransform::Identity);
		SurfaceComp->ClearAllMeshSections();
	}

	// 空裁切：旧面を消して成功扱いで終了（盒体は常に抓握を担わない）
	if (Triangles.Num() == 0)
	{
		SurfaceComp->ClearAllMeshSections();
		// 空結果では衝突を無効化し、面の無いコンポーネントが虚のクエリ命中源（PIE 補助輪など）にならないようにする
		SurfaceComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BoxComp->Modify();
		BoxComp->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Ignore);
		OutMessage = FString::Printf(TEXT("烘焙完成：裁切结果为空，已清空旧面（测试三角形 %d，保留 0）；盒体已改为 Ignore Climbable"),
			TotalTriangleCount);
		return true;
	}

	// セクション生成（bEnableCollision = true で複雑衝突データに含まれる。保存対象は UPROPERTY セクション配列）。
	// 面がある場合のみクエリ衝突を有効化し、空→非空への再生成時に NoCollision から復帰させる
	SurfaceComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	const TArray<FVector2D> EmptyUV0;
	const TArray<FColor> EmptyVertexColors;
	const TArray<FProcMeshTangent> EmptyTangents;
	SurfaceComp->CreateMeshSection(0, Vertices, Triangles, Normals, EmptyUV0, EmptyVertexColors, EmptyTangents, /*bCreateCollision*/ true);

	// 盒体は抓握を担わない：Climbable のみ Ignore へ変更（他の衝突設定は変更しない）
	BoxComp->Modify();
	BoxComp->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Ignore);

	OutMessage = FString::Printf(TEXT("烘焙完成：%s，保留三角形 %d、顶点 %d（测试三角形 %d）；盒体已改为 Ignore Climbable"),
		bReusedSurface ? TEXT("已清空旧面并重新生成") : TEXT("新建烧入面"),
		KeptTriangleCount, Vertices.Num(), TotalTriangleCount);
	return true;
}

UPrimitiveComponent* LeeClimbSurfaceBake::FindSurface(AActor* Hold)
{
	if (!IsValid(Hold))
	{
		return nullptr;
	}

	TArray<UProceduralMeshComponent*> ProcComps;
	Hold->GetComponents<UProceduralMeshComponent>(ProcComps);
	for (UProceduralMeshComponent* ProcComp : ProcComps)
	{
		if (IsValid(ProcComp) && ProcComp->ComponentTags.Contains(SurfaceTag))
		{
			return ProcComp;
		}
	}
	return nullptr;
}
