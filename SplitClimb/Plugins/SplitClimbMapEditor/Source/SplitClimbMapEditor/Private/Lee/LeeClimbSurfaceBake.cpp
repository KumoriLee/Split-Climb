// 2026.12.18 李奕勋 start
#include "Lee/LeeClimbSurfaceBake.h"

#include "Components/BoxComponent.h"
// 2026.12.05 李奕勋 start
#include "Components/PrimitiveComponent.h"
// 2026.12.05 李奕勋 end
#include "Components/StaticMeshComponent.h"
// 2026.12.09 李奕勋 start
#include "CoreGlobals.h"
// 2026.12.09 李奕勋 end
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "MeshDescription.h"
#include "ProceduralMeshComponent.h"
// 2026.12.05 李奕勋 start
// 抓握平面（固定 X 平面）への投影・レベル単位の自動移行に使う
// （レベル走査は Engine/Level.h・EngineUtils.h、自動基準の出生点は GameFramework/PlayerStart.h、
//   ComponentTags に保存した平面 X の読み書きは FCString::Snprintf と LexTryParseString）
#include "Containers/UnrealString.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Misc/CString.h"
#include "UObject/Object.h"
// 2026.12.05 李奕勋 end
// 2026.12.05 李奕勋 start
// ブロック マーカー（ATargetPoint）の判定とブロック ID タグ（FGuid）の解析に使う
#include "Engine/TargetPoint.h"
#include "Misc/Guid.h"
// 2026.12.05 李奕勋 end

/** @brief 焼き込んだ面を他の生成部品と区別するタグ。 */
const FName LeeClimbSurfaceBake::SurfaceTag(TEXT("LeeClimbSurfaceBake"));
// 2026.12.05 李奕勋 start
/** @brief 固定 X 座標に投影済みの登攀面を表すタグ。 */
const FName LeeClimbSurfaceBake::PlaneTag(TEXT("LeeClimbGripPlane"));
/** @brief 平面のワールド X 座標を復元するためのタグ接頭辞。 */
const FName LeeClimbSurfaceBake::PlaneXTagPrefix(TEXT("LeeClimbGripPlaneX="));
// 2026.12.05 李奕勋 end
// 2026.12.05 李奕勋 start
/** @brief ブロックの基準点となるマーカーの識別タグ。 */
const FName LeeClimbSurfaceBake::BlockMarkerTag(TEXT("LeeClimbGripBlock"));
/** @brief ホールドの所属ブロック ID を保存するタグ接頭辞。 */
const FString LeeClimbSurfaceBake::BlockMemberTagPrefix(TEXT("LeeClimbGripBlock="));

/** @brief 所属タグを検索し、保存された識別子を GUID として読み取る。 */
TOptional<FGuid> LeeClimbSurfaceBake::ReadHoldBlockId(const AActor* Hold)
{
	if (!Hold)
	{
		return TOptional<FGuid>();
	}

	for (const FName& Tag : Hold->Tags)
	{
		const FString TagString = Tag.ToString();
		if (!TagString.StartsWith(BlockMemberTagPrefix))
		{
			continue;
		}

		FGuid Parsed;
		if (!FGuid::ParseExact(TagString.Mid(BlockMemberTagPrefix.Len()), EGuidFormats::Digits, Parsed)
			|| !Parsed.IsValid())
		{
			// タグはあるが GUID として不正：設定済みの無効 FGuid を返す
			return TOptional<FGuid>(FGuid());
		}
		return TOptional<FGuid>(Parsed);
	}

	return TOptional<FGuid>();
}

/** @brief 古い所属タグを取り除いて指定されたブロック ID に統一する。 */
void LeeClimbSurfaceBake::SetHoldBlockId(AActor* Hold, const FGuid& BlockId)
{
	if (!Hold)
	{
		return;
	}

	Hold->Modify();

	const FString Prefix = BlockMemberTagPrefix;
	Hold->Tags.RemoveAll([&Prefix](const FName& Tag)
	{
		return Tag.ToString().StartsWith(Prefix);
	});

	// 無効な BlockId は「既定（タグなし）」を表す。等値済みかの事前判定は呼び出し側で行う。
	if (BlockId.IsValid())
	{
		Hold->Tags.Add(FName(*FString(BlockMemberTagPrefix + BlockId.ToString(EGuidFormats::Digits))));
	}
}

/** @brief 同じレベルにあるマーカーから対象の識別子を持つものを探す。 */
ATargetPoint* LeeClimbSurfaceBake::FindGripBlockMarker(ULevel* Level, const FGuid& BlockId)
{
	if (!Level || !BlockId.IsValid())
	{
		return nullptr;
	}

	for (AActor* Actor : Level->Actors)
	{
		ATargetPoint* Marker = Cast<ATargetPoint>(Actor);
		if (!Marker || !Marker->bIsEditorOnlyActor || !Marker->ActorHasTag(BlockMarkerTag))
		{
			continue;
		}
		if (Marker->GetActorGuid() == BlockId)
		{
			return Marker;
		}
	}

	return nullptr;
}
// 2026.12.05 李奕勋 end

// 2026.12.09 李奕勋 start
namespace
{
	/** @brief 区块の世界 YZ 境界をマーカーに保存するタグの接頭辞。 */
	const TCHAR* const BlockBoundsTagPrefix = TEXT("LeeClimbGripBounds=");
}

/** @brief マーカーの保存値から手動で指定した YZ 範囲を復元する。 */
TOptional<FBox2D> LeeClimbSurfaceBake::ReadBlockBounds(const ATargetPoint* Marker)
{
	if (!IsValid(Marker) || !Marker->bIsEditorOnlyActor || !Marker->ActorHasTag(BlockMarkerTag))
	{
		return {};
	}

	for (const FName& Tag : Marker->Tags)
	{
		FString Value = Tag.ToString();
		if (!Value.RemoveFromStart(BlockBoundsTagPrefix))
		{
			continue;
		}

		TArray<FString> Fields;
		Value.ParseIntoArray(Fields, TEXT(","), false);
		FVector2D Min;
		FVector2D Max;
		if (Fields.Num() == 4
			&& LexTryParseString(Min.X, *Fields[0]) && LexTryParseString(Min.Y, *Fields[1])
			&& LexTryParseString(Max.X, *Fields[2]) && LexTryParseString(Max.Y, *Fields[3])
			&& FMath::IsFinite(Min.X) && FMath::IsFinite(Min.Y)
			&& FMath::IsFinite(Max.X) && FMath::IsFinite(Max.Y)
			&& FMath::IsFinite(Max.X - Min.X) && FMath::IsFinite(Max.Y - Min.Y)
			&& Max.X > Min.X && Max.Y > Min.Y)
		{
			return FBox2D(Min, Max);
		}
	}
	return {};
}

/** @brief ホールドが所属するブロックを経由して手動の切り取り範囲を調べる。 */
TOptional<FBox2D> LeeClimbSurfaceBake::ReadHoldBlockBounds(const AActor* Hold)
{
	const TOptional<FGuid> BlockId = ReadHoldBlockId(Hold);
	return BlockId.IsSet() ? ReadBlockBounds(FindGripBlockMarker(Hold->GetLevel(), *BlockId)) : TOptional<FBox2D>();
}

/** @brief 手動範囲を書き換え、指定がなければ自動計算に戻す。 */
void LeeClimbSurfaceBake::SetBlockBounds(ATargetPoint& Marker, const TOptional<FBox2D>& Bounds)
{
	Marker.Modify();
	Marker.Tags.RemoveAll([](const FName& Tag)
	{
		return Tag.ToString().StartsWith(BlockBoundsTagPrefix);
	});

	if (Bounds.IsSet())
	{
		Marker.Tags.Add(FName(*FString::Printf(TEXT("%s%.17g,%.17g,%.17g,%.17g"), BlockBoundsTagPrefix,
			Bounds->Min.X, Bounds->Min.Y, Bounds->Max.X, Bounds->Max.Y)));
	}
}
// 2026.12.09 李奕勋 end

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
	 * @param Tolerance 平面上とみなす距離の許容差。
	 */
	// 2026.12.09 李奕勋 start
	//void ClipPolygonByPlane(TArray<FVector>& InOutVerts, const FVector& PlaneNormal, const double PlaneD)
	void ClipPolygonByPlane(TArray<FVector>& InOutVerts, const FVector& PlaneNormal, const double PlaneD,
		const double Tolerance = KINDA_SMALL_NUMBER)
	// 2026.12.09 李奕勋 end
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
			// 2026.12.09 李奕勋 start
			//const bool bCurrentInside = CurrentDist <= KINDA_SMALL_NUMBER;
			//const bool bNextInside = NextDist <= KINDA_SMALL_NUMBER;
			const bool bCurrentInside = CurrentDist <= Tolerance;
			const bool bNextInside = NextDist <= Tolerance;
			// 2026.12.09 李奕勋 end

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

	// 2026.12.05 李奕勋 start
	// ---------------------------------------------------------------------------
	// 抓握平面（固定 X 平面）用の内部ヘルパー
	// ---------------------------------------------------------------------------

	/// @param InValue 入力欄の値（cm）。
	/// @return 0.01 cm 単位に丸めた比較用の値。
	/** @brief 並べ替えの比較に使う距離・座標を 0.01 cm 単位へ丸める（近似一致による順序の不整合を避ける）。 */
	double QuantizeKey(const double InValue)
	{
		return FMath::RoundToDouble(InValue * 100.0);
	}

	/// @param InPlaneX 登攀面のワールド X 座標（cm）。
	/// @return 深度を保存するタグ名。
	/** @brief 平面 X を ComponentTags 用のタグへ変換する（double が往復できるよう有効数字 17 桁で書く）。 */
	FName MakePlaneXTag(const double InPlaneX)
	{
		// CRT の書式指定を使い、解析（Atod）との間で double が桁落ちなく往復するようにする
		TCHAR NumberBuffer[64] = {};
		FCString::Snprintf(NumberBuffer, UE_ARRAY_COUNT(NumberBuffer), TEXT("%.17g"), InPlaneX);
		const FString TagString = LeeClimbSurfaceBake::PlaneXTagPrefix.ToString() + NumberBuffer;
		return FName(*TagString);
	}

	/// @param InTag 深度情報を読み取るタグ。
	/// @param OutPlaneX 取得した平面のワールド X 座標（cm）。
	/// @return タグから深度を読み取れた場合は true。
	/** @brief タグから平面 X を読む。接頭辞が違う・値を解析できない・有限でない場合は false。 */
	bool ParsePlaneXTag(const FName& InTag, double& OutPlaneX)
	{
		static const FString PlaneXTagPrefixString = LeeClimbSurfaceBake::PlaneXTagPrefix.ToString();
		const FString TagString = InTag.ToString();
		if (TagString.Len() <= PlaneXTagPrefixString.Len() || !TagString.StartsWith(PlaneXTagPrefixString))
		{
			return false;
		}
		return LexTryParseString(OutPlaneX, *TagString.RightChop(PlaneXTagPrefixString.Len())) && FMath::IsFinite(OutPlaneX);
	}

	/// @param Hold 処理対象のホールド。
	/// @param OutComponents 見つかった生成面を受け取る配列。
	/** @brief 生成面コンポーネント（SurfaceTag 付き UProceduralMeshComponent）をすべて集める。 */
	void CollectSurfaceComponents(AActor* Hold, TArray<UProceduralMeshComponent*>& OutComponents)
	{
		OutComponents.Reset();
		if (!Hold)
		{
			return;
		}
		TArray<UProceduralMeshComponent*> ProcComps;
		Hold->GetComponents<UProceduralMeshComponent>(ProcComps);
		for (UProceduralMeshComponent* ProcComp : ProcComps)
		{
			if (IsValid(ProcComp) && ProcComp->ComponentTags.Contains(LeeClimbSurfaceBake::SurfaceTag))
			{
				OutComponents.Add(ProcComp);
			}
		}
	}

	/// @param Comp 処理対象の生成面コンポーネント。
	/// @param OutWorldVertices 三頂点ずつ三角形を表すワールド座標の配列。
	/// @return 有効な三角形を取得できた場合は true。
	/** @brief 生成面コンポーネントの section 0 をワールド三角形（3 頂点ずつ）として読む。範囲外インデックスの組は捨てる。 */
	bool ReadSectionWorldTriangles(UProceduralMeshComponent* Comp, TArray<FVector>& OutWorldVertices)
	{
		OutWorldVertices.Reset();
		if (!Comp || Comp->GetNumSections() <= 0)
		{
			return false;
		}
		const FProcMeshSection* Section = Comp->GetProcMeshSection(0);
		if (!Section || Section->ProcVertexBuffer.Num() < 3 || Section->ProcIndexBuffer.Num() < 3)
		{
			return false;
		}

		const int32 NumVerts = Section->ProcVertexBuffer.Num();
		const FTransform SurfaceTransform = Comp->GetComponentTransform();
		OutWorldVertices.Reserve(Section->ProcIndexBuffer.Num());
		for (int32 Base = 0; Base + 2 < Section->ProcIndexBuffer.Num(); Base += 3)
		{
			const int32 Indices[3] =
			{
				static_cast<int32>(Section->ProcIndexBuffer[Base]),
				static_cast<int32>(Section->ProcIndexBuffer[Base + 1]),
				static_cast<int32>(Section->ProcIndexBuffer[Base + 2])
			};
			if (Indices[0] < 0 || Indices[0] >= NumVerts
				|| Indices[1] < 0 || Indices[1] >= NumVerts
				|| Indices[2] < 0 || Indices[2] >= NumVerts)
			{
				continue;
			}
			for (const int32 VertexIndex : Indices)
			{
				OutWorldVertices.Add(SurfaceTransform.TransformPosition(Section->ProcVertexBuffer[VertexIndex].Position));
			}
		}
		return OutWorldVertices.Num() > 0;
	}

	/// @param Comp 処理対象の生成面コンポーネント。
	/// @return 掴み判定のクエリに応答する面なら true。
	/** @brief 生成面が保存済みの裁切面として使えるか（登録済み・クエリ有効・Climbable を Block・section 0 が非空）。 */
	bool IsQueryableSurface(UProceduralMeshComponent* Comp)
	{
		return Comp
			&& Comp->IsRegistered()
			&& Comp->IsQueryCollisionEnabled()
			&& Comp->GetCollisionResponseToChannel(ECC_GameTraceChannel1) == ECR_Block
			&& Comp->GetNumSections() > 0;
	}

	/// @param Hold 処理対象のホールド。
	/// @param OutWorldVertices 三頂点ずつ三角形を表すワールド座標の配列。
	/// @return 保存された面から三角形を復元できれば true。
	/** @brief 抓点の保存済み裁切面（クエリ可能な旧生成面）をワールド三角形として読む。 */
	bool ReadSavedSurfaceTriangles(AActor* Hold, TArray<FVector>& OutWorldVertices)
	{
		UProceduralMeshComponent* SavedSurface = Cast<UProceduralMeshComponent>(LeeClimbSurfaceBake::FindSurface(Hold));
		return IsQueryableSurface(SavedSurface) && ReadSectionWorldTriangles(SavedSurface, OutWorldVertices);
	}

	/// @param Comp 処理対象の生成面コンポーネント。
	/// @param InPlaneX 登攀面のワールド X 座標（cm）。
	/** @brief 平面コンポーネントのタグを現在の X へ整える（PlaneTag を付け、旧い X タグを置き換える）。 */
	void UpdatePlaneTags(UProceduralMeshComponent& Comp, const double InPlaneX)
	{
		Comp.ComponentTags.RemoveAll([](const FName& InTag)
		{
			return InTag.ToString().StartsWith(LeeClimbSurfaceBake::PlaneXTagPrefix.ToString());
		});
		Comp.ComponentTags.AddUnique(LeeClimbSurfaceBake::PlaneTag);
		Comp.ComponentTags.AddUnique(MakePlaneXTag(InPlaneX));
	}

	/// @param BoxComp ホールドの判定箱。
	/** @brief 抓点盒体の Climbable 応答を Ignore へ揃える（既に Ignore なら何もしない）。 */
	void EnsureBoxIgnoresClimbable(UBoxComponent& BoxComp)
	{
		if (BoxComp.GetCollisionResponseToChannel(ECC_GameTraceChannel1) != ECR_Ignore)
		{
			BoxComp.Modify();
			BoxComp.SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Ignore);
		}
	}

	/// @param Comp 処理対象の生成面コンポーネント。
	/** @brief 生成面コンポーネントを絶対変換にする（位置・回転・スケールとも親の姿勢に依存しない）。 */
	void EnsureAbsoluteTransform(USceneComponent& Comp)
	{
		if (!Comp.IsUsingAbsoluteLocation())
		{
			Comp.SetUsingAbsoluteLocation(true);
		}
		if (!Comp.IsUsingAbsoluteRotation())
		{
			Comp.SetUsingAbsoluteRotation(true);
		}
		if (!Comp.IsUsingAbsoluteScale())
		{
			Comp.SetUsingAbsoluteScale(true);
		}
	}

	/**
	 * @brief 生成面コンポーネントを新規作成し、抓点のインスタンスコンポーネントとして登録する。
	 *        作成・登録の手順（非表示・Query Only・Climbable のみ Block・インスタンスコンポーネント化）は
	 *        従来の Bake と同じ。相対変換の代わりに絶対変換を使い、平面の世界軸を盒体や岩体から独立させる。
	 * @param Hold 抓点アクタ（AddInstanceComponent の前に Modify を呼ぶ）。
	 * @param BoxComp 抓点のルート盒体（アタッチ先・可動性の参照元）。
	 * @return 登録済みの生成面コンポーネント。
	 */
	UProceduralMeshComponent* CreateSurfaceComponent(AActor& Hold, UBoxComponent& BoxComp)
	{
		UProceduralMeshComponent* SurfaceComp = NewObject<UProceduralMeshComponent>(&Hold, NAME_None, RF_Transactional);
		SurfaceComp->ComponentTags.AddUnique(LeeClimbSurfaceBake::SurfaceTag);
		SurfaceComp->bUseComplexAsSimpleCollision = true;
		SurfaceComp->SetGenerateOverlapEvents(false);
		SurfaceComp->SetCollisionObjectType(ECC_WorldStatic);
		SurfaceComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		SurfaceComp->SetCollisionResponseToAllChannels(ECR_Ignore);
		SurfaceComp->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);
		SurfaceComp->SetVisibility(false);
		SurfaceComp->SetHiddenInGame(true);
		SurfaceComp->SetCastShadow(false);
		SurfaceComp->SetMobility(BoxComp.Mobility);
		// 絶対変換：平面の世界軸と X を、盒体（岩面選区の姿勢）や岩体から独立させる。
		// 盒体へアタッチしたまま相対変換を使うと、岩体・盒体の回転やスケールを引き継いで X や向きがずれる
		EnsureAbsoluteTransform(*SurfaceComp);
		SurfaceComp->SetupAttachment(&BoxComp);
		SurfaceComp->OnComponentCreated();
		// AddInstanceComponent の前に Hold を Modify し、undo でインスタンス配列ごと復元できるようにする
		Hold.Modify();
		Hold.AddInstanceComponent(SurfaceComp);
		SurfaceComp->RegisterComponent();
		return SurfaceComp;
	}

	/**
	 * @brief 三角形群の代表 X を返す（自動基準の平面 X の算出方法）。
	 *        盒体中心の YZ に最も近い三角形（質心距離。同距離なら収集順で最初のもの）を 1 つ選び、
	 *        その 3 頂点の世界 X の中央値を返す。頂点 1 つの外れ値に左右されず、計算順が変わらない限り同じ値になる。
	 * @param InWorldVertices 世界三角形（3 頂点ずつ）。
	 * @param InBoxCenter 盒体中心（ワールド）。近さの基準点と、三角形が無いときの代用値。
	 * @return 代表の世界 X（cm）。三角形が無ければ盒体中心の X。
	 */
	double ComputeRepresentativePlaneX(const TArray<FVector>& InWorldVertices, const FVector& InBoxCenter)
	{
		double BestDistanceSq = TNumericLimits<double>::Max();
		double ResultX = InBoxCenter.X;
		for (int32 Base = 0; Base + 2 < InWorldVertices.Num(); Base += 3)
		{
			const FVector& A = InWorldVertices[Base];
			const FVector& B = InWorldVertices[Base + 1];
			const FVector& C = InWorldVertices[Base + 2];
			const double DeltaY = (A.Y + B.Y + C.Y) / 3.0 - InBoxCenter.Y;
			const double DeltaZ = (A.Z + B.Z + C.Z) / 3.0 - InBoxCenter.Z;
			const double DistanceSq = DeltaY * DeltaY + DeltaZ * DeltaZ;
			if (DistanceSq >= BestDistanceSq)
			{
				continue;
			}
			BestDistanceSq = DistanceSq;
			// 3 頂点 X の中央値 ＝ max(min(A,B), min(max(A,B), C))
			const double SmallerAB = FMath::Min(A.X, B.X);
			const double LargerAB = FMath::Max(A.X, B.X);
			ResultX = FMath::Max(SmallerAB, FMath::Min(LargerAB, C.X));
		}
		return ResultX;
	}

	/// @param Hold 処理対象のホールド。
	/// @return 対象の静的メッシュ部品。見つからなければ nullptr。
	/** @brief ルート盒体の AttachParent（貼附先岩体）を静的メッシュコンポーネントとして返す（懸空なら nullptr）。 */
	UStaticMeshComponent* ResolveAttachRock(AActor* Hold)
	{
		USceneComponent* RootComp = Hold ? Hold->GetRootComponent() : nullptr;
		return RootComp ? Cast<UStaticMeshComponent>(RootComp->GetAttachParent()) : nullptr;
	}

	/**
	 * @brief 抓点 1 件分の投影前の世界三角形を集める（読み取りのみ）。
	 *        bPreferSavedGeometry = true は保存済み裁切面を優先し、false は貼附先岩体を優先する。
	 *        どちらも得られない場合は空にする。生成面を一度も持たずソースも無い抓点は拒否する。
	 * @param Hold 処理対象のホールド。
	 * @param bPreferSavedGeometry 保存済みの三角形を優先して使うか。
	 * @param OutPlan 取得した形状と判定結果を書き込む計画。
	 */
	void CollectPlanGeometry(AActor* Hold, const bool bPreferSavedGeometry, LeeClimbSurfaceBake::FHoldPlan& OutPlan)
	{
		OutPlan.WorldVertices.Reset();
		OutPlan.bHasGeometry = false;
		OutPlan.Source.Reset();

		TArray<UProceduralMeshComponent*> SurfaceComps;
		CollectSurfaceComponents(Hold, SurfaceComps);
		OutPlan.bHasSurfaceComponent = (SurfaceComps.Num() > 0);

		// 2026.12.09 李奕勋 start
		/** @brief 手動範囲で裁切済みの生成面は再烘焙のソースとして使わない。 */
		if (LeeClimbSurfaceBake::ReadHoldBlockBounds(Hold).IsSet())
		{
			OutPlan.bKeepExistingCollision = !LeeClimbSurfaceBake::ClipAttachedRock(Hold, OutPlan.WorldVertices, OutPlan.Source);
			OutPlan.bHasGeometry = !OutPlan.bKeepExistingCollision && !OutPlan.WorldVertices.IsEmpty();
			return;
		}
		// 2026.12.09 李奕勋 end

		// 2026.12.05 李奕勋 start
		//const auto TrySavedGeometry = [Hold, &OutPlan]() -> bool
		const auto TrySavedGeometry = [Hold, bPreferSavedGeometry, &OutPlan]() -> bool
		{
			/** @brief 岩体を再裁切する場合は、旧位置に残った平面を元の岩面として使わない。 */
			if (!bPreferSavedGeometry && LeeClimbSurfaceBake::FindPlane(Hold))
			{
				return false;
			}
			// 2026.12.05 李奕勋 end
			TArray<FVector> SavedVertices;
			if (!ReadSavedSurfaceTriangles(Hold, SavedVertices))
			{
				return false;
			}
			OutPlan.WorldVertices = MoveTemp(SavedVertices);
			OutPlan.bHasGeometry = true;
			//OutPlan.Source = TEXT("保存済み裁切面");
			OutPlan.Source = TEXT("已保存的裁切面");
			return true;
		};

		const auto TryRockGeometry = [Hold, &OutPlan]() -> bool
		{
			UStaticMeshComponent* Rock = ResolveAttachRock(Hold);
			if (!Rock)
			{
				return false;
			}
			TArray<FVector> ClippedVertices;
			FString ClipMessage;
			if (!LeeClimbSurfaceBake::ClipRockToWorld(Hold, Rock, ClippedVertices, ClipMessage))
			{
				// 岩体はあるが裁切できない（メッシュ情報の欠損など）。理由だけ残して次のソースへ
				OutPlan.Source = ClipMessage;
				return false;
			}
			OutPlan.WorldVertices = MoveTemp(ClippedVertices);
			OutPlan.bHasGeometry = (OutPlan.WorldVertices.Num() > 0);
			OutPlan.Source = FString::Printf(TEXT("岩体 %s（%s）：%s"),
				Rock->GetOwner() ? *Rock->GetOwner()->GetActorLabel() : TEXT("?"),
				*Rock->GetName(), *ClipMessage);
			return true;
		};

		const bool bResolved = bPreferSavedGeometry
			? (TrySavedGeometry() || TryRockGeometry())
			: (TryRockGeometry() || TrySavedGeometry());
		if (bResolved)
		{
			return;
		}

		// どちらのソースも無い。既に生成面を持つ抓点は空結果として確定し、
		// 生成面を一度も持たない抓点は何も変更しない（拒否）
		if (OutPlan.Source.IsEmpty())
		{
			OutPlan.Source = TEXT("无有效贴附静态网格（抓点悬空或贴附对象不是静态网格岩体）");
		}
		OutPlan.Source = FString::Printf(TEXT("%s；无可用源"), *OutPlan.Source);
		OutPlan.bRejected = !OutPlan.bHasSurfaceComponent;
	}

	/**
	 * @brief 抓点の生成面が平面 X に対して既に最新か（読み取りのみ）。
	 *        生成面は 1 つだけで、PlaneTag と保存値 X を持ち、絶対変換で平面 X 上に置かれ、
	 *        衝突設定（面あり＝クエリ有効・Climbable Block、面なし＝衝突無効）と盒体の Ignore が揃い、
	 *        全頂点の局所 X が 0 のときに最新とみなす。岩体との再裁切は行わない。
	 * @param Hold 対象抓点アクタ。
	 * @param BoxComp 抓点のルート盒体。
	 * @param InPlaneX レベルの平面 X（cm）。
	 * @return 最新なら true。
	 */
	bool IsPlaneUpToDate(AActor* Hold, UBoxComponent* BoxComp, const double InPlaneX)
	{
		const double Tolerance = LeeClimbSurfaceBake::PlaneXTolerance;
		if (!BoxComp || BoxComp->GetCollisionResponseToChannel(ECC_GameTraceChannel1) != ECR_Ignore)
		{
			return false;
		}

		TArray<UProceduralMeshComponent*> SurfaceComps;
		CollectSurfaceComponents(Hold, SurfaceComps);
		if (SurfaceComps.Num() != 1)
		{
			return false;
		}

		UProceduralMeshComponent* Plane = SurfaceComps[0];
		if (!Plane->IsRegistered() || !Plane->ComponentTags.Contains(LeeClimbSurfaceBake::PlaneTag))
		{
			return false;
		}

		double StoredPlaneX = 0.0;
		if (!LeeClimbSurfaceBake::GetStoredPlaneX(Hold, StoredPlaneX) || FMath::Abs(StoredPlaneX - InPlaneX) > Tolerance)
		{
			return false;
		}

		if (!Plane->IsUsingAbsoluteLocation() || !Plane->IsUsingAbsoluteRotation() || !Plane->IsUsingAbsoluteScale())
		{
			return false;
		}

		const FTransform PlaneTransform = Plane->GetComponentTransform();
		if (FMath::Abs(PlaneTransform.GetTranslation().X - InPlaneX) > Tolerance
			|| !PlaneTransform.GetRotation().Equals(FQuat::Identity, 1.0e-6)
			|| !PlaneTransform.GetScale3D().Equals(FVector::OneVector, 1.0e-6))
		{
			return false;
		}

		if (Plane->GetNumSections() <= 0)
		{
			// 空結果で確定済みの抓点
			return Plane->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
		}

		const FProcMeshSection* Section = Plane->GetProcMeshSection(0);
		if (!Section || Section->ProcVertexBuffer.Num() < 3 || Section->ProcIndexBuffer.Num() < 3)
		{
			return false;
		}
		if (!Plane->IsQueryCollisionEnabled()
			|| Plane->GetCollisionResponseToChannel(ECC_GameTraceChannel1) != ECR_Block)
		{
			return false;
		}
		for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
		{
			if (FMath::Abs(Vertex.Position.X) > Tolerance)
			{
				return false;
			}
		}
		return true;
	}

	/**
	 * @brief 自動基準：レベルで最初の平面 X を決めるための「起步抓点」を選ぶ。
	 *        有効（非空のソース幾何がある）な抓点のうち、出生点前方で最も近いものを選ぶ。
	 *        並びは 距離 → 高さ Z → 横 Y → オブジェクト名 の順で、同率は 0.01 cm 単位に丸めて解消する。
	 *        出生点が無い場合、または出生点の前方に有効な抓点が無い場合は、最も低い有効な抓点
	 *        （同高なら最も −Y、それも同じなら名前順）を使う。
	 * @param World 対象の編集ワールド。
	 * @param InPlans ソースを集め済みの抓点計画。
	 * @return 選んだ抓点のインデックス。有効な抓点が無ければ INDEX_NONE。
	 */
	int32 PickAutoBaseHoldIndex(UWorld* World, const TArray<LeeClimbSurfaceBake::FHoldPlan>& InPlans)
	{
		/** @brief 開始地点からの距離と座標を比較して基準ホールドを決める候補。 */
		struct FCandidate
		{
			int32 Index = INDEX_NONE;  //!< InPlans へのインデックス
			double Key0 = 0.0;         //!< 1 番目のソートキー（前方距離または高さ）
			double Key1 = 0.0;         //!< 2 番目のソートキー（高さまたは横）
			double Key2 = 0.0;         //!< 3 番目のソートキー（横）
			FString Name;              //!< オブジェクト名（最後のタイブレーク）
		};
		TArray<FCandidate> Candidates;

		const APlayerStart* PlayerStart = nullptr;
		for (TActorIterator<APlayerStart> It(World); It; ++It)
		{
			if (!It->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
			{
				PlayerStart = *It;
				break;
			}
		}

		if (PlayerStart)
		{
			const FVector StartLocation = PlayerStart->GetActorLocation();
			const FVector StartForward = PlayerStart->GetActorForwardVector();
			for (int32 Index = 0; Index < InPlans.Num(); ++Index)
			{
				const LeeClimbSurfaceBake::FHoldPlan& Plan = InPlans[Index];
				if (!Plan.bHasGeometry)
				{
					continue;
				}
				// 2026.12.05 李奕勋 start
				// ブロック ID タグ付きの抓点は既定（無タグ）の起步抓点候補から除外する
				if (Plan.Hold.IsValid() && LeeClimbSurfaceBake::ReadHoldBlockId(Plan.Hold.Get()).IsSet())
				{
					continue;
				}
				// 2026.12.05 李奕勋 end
				const FVector ToHold = Plan.BoxCenter - StartLocation;
				if (FVector::DotProduct(ToHold, StartForward) <= 0.0)
				{
					continue;
				}
				FCandidate& Candidate = Candidates.AddDefaulted_GetRef();
				Candidate.Index = Index;
				Candidate.Key0 = QuantizeKey(ToHold.Size());
				Candidate.Key1 = QuantizeKey(Plan.BoxCenter.Z);
				Candidate.Key2 = QuantizeKey(Plan.BoxCenter.Y);
				Candidate.Name = Plan.Hold.IsValid() ? Plan.Hold->GetName() : Plan.Label;
			}
		}

		if (Candidates.Num() == 0)
		{
			for (int32 Index = 0; Index < InPlans.Num(); ++Index)
			{
				const LeeClimbSurfaceBake::FHoldPlan& Plan = InPlans[Index];
				if (!Plan.bHasGeometry)
				{
					continue;
				}
				// 2026.12.05 李奕勋 start
				// こちらのフォールバック候補もタグ付き抓点を除外する
				if (Plan.Hold.IsValid() && LeeClimbSurfaceBake::ReadHoldBlockId(Plan.Hold.Get()).IsSet())
				{
					continue;
				}
				// 2026.12.05 李奕勋 end
				FCandidate& Candidate = Candidates.AddDefaulted_GetRef();
				Candidate.Index = Index;
				Candidate.Key0 = QuantizeKey(Plan.BoxCenter.Z);
				Candidate.Key1 = QuantizeKey(Plan.BoxCenter.Y);
				Candidate.Name = Plan.Hold.IsValid() ? Plan.Hold->GetName() : Plan.Label;
			}
		}

		if (Candidates.Num() == 0)
		{
			return INDEX_NONE;
		}

		Candidates.Sort([](const FCandidate& A, const FCandidate& B)
		{
			if (A.Key0 != B.Key0)
			{
				return A.Key0 < B.Key0;
			}
			if (A.Key1 != B.Key1)
			{
				return A.Key1 < B.Key1;
			}
			if (A.Key2 != B.Key2)
			{
				return A.Key2 < B.Key2;
			}
			return A.Name < B.Name;
		});
		return Candidates[0].Index;
	}

	/**
	 * @brief 抓点の生成面をすべて空にして衝突を無効化する（平面 X を決められなかった場合の空結果）。
	 *        平面 X が無いため PlaneTag は書かない。盒体の Climbable は Ignore にする。
	 * @param Hold 処理対象のホールド。
	 * @param OutMessage 処理結果や失敗理由を受け取る文字列。
	 * @param InReason 面を無効にする理由。
	 * @return 生成面と判定箱の掴み判定を無効にできれば true。
	 */
	bool ClearHoldSurfaces(AActor* Hold, FString& OutMessage, const FString& InReason)
	{
		UBoxComponent* BoxComp = LeeClimbSurfaceBake::GetHoldBox(Hold);
		if (!BoxComp)
		{
			OutMessage = TEXT("烘焙失败：抓点缺少 UBoxComponent 盒体");
			return false;
		}

		TArray<UProceduralMeshComponent*> SurfaceComps;
		CollectSurfaceComponents(Hold, SurfaceComps);
		for (UProceduralMeshComponent* SurfaceComp : SurfaceComps)
		{
			SurfaceComp->Modify();
			SurfaceComp->ClearAllMeshSections();
			SurfaceComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		EnsureBoxIgnoresClimbable(*BoxComp);

		OutMessage = FString::Printf(TEXT("烘焙完成：裁切结果为空且无法确定平面 X，已清空旧面（%s）；盒体已改为 Ignore Climbable"), *InReason);
		return true;
	}

	/// @param Hold 処理対象のホールド。
	/// @return 判定箱または生成面に掴み判定が残っていれば true。
	/** @brief 平面へ移行できない抓点が旧い Climbable 応答を残していないか確認する。 */
	bool HasGripCollision(AActor* Hold)
	{
		const UBoxComponent* BoxComp = LeeClimbSurfaceBake::GetHoldBox(Hold);
		if (BoxComp && BoxComp->GetCollisionResponseToChannel(ECC_GameTraceChannel1) != ECR_Ignore)
		{
			return true;
		}
		TArray<UProceduralMeshComponent*> SurfaceComps;
		CollectSurfaceComponents(Hold, SurfaceComps);
		return SurfaceComps.ContainsByPredicate([](UProceduralMeshComponent* SurfaceComp)
		{
			return IsQueryableSurface(SurfaceComp);
		});
	}
	// 2026.12.05 李奕勋 end
}

// 2026.12.05 李奕勋 start
// 旧 Bake は「裁切」と「コンポーネント書き込み」を 1 関数で行っていた。
// 2026.12.05 から裁切（読み取り）と投影・書き込みを分離し、この関数は裁切結果を
// ワールド三角形として返すだけにした。裁切アルゴリズム自体は従来のコードをそのまま使う。
// 書き込み部分は ProjectToPlane へ移し、旧コードは関数末尾にコメントで残す。
// 元のコードは消さない
//bool LeeClimbSurfaceBake::Bake(AActor* Hold, UStaticMeshComponent* Rock, FString& OutMessage)
/** @brief 岩の三角形を判定箱の局所空間で切り取り、外向きの面をワールド座標へ戻す。 */
bool LeeClimbSurfaceBake::ClipRockToWorld(AActor* Hold, UStaticMeshComponent* Rock, TArray<FVector>& OutWorldVertices, FString& OutMessage)
{
	OutMessage.Reset();
	OutWorldVertices.Reset();
	// 2026.12.05 李奕勋 end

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

	// 2026.12.05 李奕勋 start
	// 抓点盒体：优先根组件，退化取首个 UBoxComponent
	// 盒体の解決は GetHoldBox に集約する（烘焙・移行・検査で同じ解決を使う）。元のコードは消さない
	//UBoxComponent* BoxComp = Cast<UBoxComponent>(Hold->GetRootComponent());
	//if (!BoxComp)
	//{
	//	BoxComp = Hold->FindComponentByClass<UBoxComponent>();
	//}
	UBoxComponent* BoxComp = GetHoldBox(Hold);
	// 2026.12.05 李奕勋 end
	if (!BoxComp)
	{
		OutMessage = TEXT("烘焙失败：抓点缺少 UBoxComponent 盒体");
		return false;
	}

	// 2026.12.05 李奕勋 start
	// 装飾用モデルおよび衝突無効メッシュは抓点の貼り付け・烘焙ソースとして禁止する
	if (IsDecorationComponent(Rock))
	{
		OutMessage = TEXT("烘焙失败：目标为装饰用模型，不可布置抓点");
		return false;
	}
	if (!Rock->IsCollisionEnabled() || (Rock->GetOwner() && !Rock->GetOwner()->GetActorEnableCollision()))
	{
		OutMessage = TEXT("烘焙失败：目标静态网格未启用碰撞，不可布置抓点");
		return false;
	}
	// 2026.12.05 李奕勋 end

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

	// 2026.12.05 李奕勋 start
	// 裁切結果（盒体局所・非スケール座標）をワールド頂点へ変換して返す。
	// 3 頂点が 1 三角形で、周回方向は盒体外向き（岩面の向き）を保つ。
	// 平面への投影とコンポーネントへの書き込みは ProjectToPlane が担うため、ここではレベルを変更しない
	OutWorldVertices.Reserve(Vertices.Num());
	for (const FVector& LocalVertex : Vertices)
	{
		OutWorldVertices.Add(BoxWorld.TransformPosition(LocalVertex));
	}

	OutMessage = FString::Printf(TEXT("岩体裁切：测试三角形 %d，保留三角形 %d、顶点 %d"),
		TotalTriangleCount, KeptTriangleCount, Vertices.Num());
	return true;
}

// 旧 Bake の後半（生成面コンポーネントの作成・盒体局所頂点でのセクション書き込み）。
// 2026.12.05 から生成面は固定 X の抓握平面へ投影するため、この書き込み経路は使わない。
// 作成・登録の手順（インスタンスコンポーネント化・トランザクション対応）は ProjectToPlane へ引き継いだ。
// 元のコードは消さない
//	// 既存の焼き込み面は再利用（重生成）。無ければ新規作成
//	UProceduralMeshComponent* SurfaceComp = Cast<UProceduralMeshComponent>(FindSurface(Hold));
//	const bool bReusedSurface = (SurfaceComp != nullptr);
//
//	if (!SurfaceComp)
//	{
//		SurfaceComp = NewObject<UProceduralMeshComponent>(Hold, NAME_None, RF_Transactional);
//		SurfaceComp->ComponentTags.AddUnique(SurfaceTag);
//		SurfaceComp->bUseComplexAsSimpleCollision = true;
//		SurfaceComp->SetGenerateOverlapEvents(false);
//		SurfaceComp->SetCollisionObjectType(ECC_WorldStatic);
//		SurfaceComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
//		SurfaceComp->SetCollisionResponseToAllChannels(ECR_Ignore);
//		SurfaceComp->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);
//		SurfaceComp->SetVisibility(false);
//		SurfaceComp->SetHiddenInGame(true);
//		SurfaceComp->SetCastShadow(false);
//		SurfaceComp->SetMobility(BoxComp->Mobility);
//		// 頂点は盒体局所座標（InverseTransformPosition の結果）で保持するため、
//		// 面コンポーネントは盒体（ルート）に対して恒等の相対変換とする
//		SurfaceComp->SetupAttachment(BoxComp);
//		SurfaceComp->OnComponentCreated();
//		// AddInstanceComponent の前に Hold を Modify し、undo でインスタンス配列ごと復元できるようにする
//		Hold->Modify();
//		Hold->AddInstanceComponent(SurfaceComp);
//		SurfaceComp->RegisterComponent();
//	}
//	else
//	{
//		SurfaceComp->Modify();
//		// 再利用時も相対変換を恒等へ戻す（位置・回転・スケールをリセット）
//		SurfaceComp->SetRelativeTransform(FTransform::Identity);
//		SurfaceComp->ClearAllMeshSections();
//	}
//
//	// 空裁切：旧面を消して成功扱いで終了（盒体は常に抓握を担わない）
//	if (Triangles.Num() == 0)
//	{
//		SurfaceComp->ClearAllMeshSections();
//		// 空結果では衝突を無効化し、面の無いコンポーネントが虚のクエリ命中源（PIE 補助輪など）にならないようにする
//		SurfaceComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
//		BoxComp->Modify();
//		BoxComp->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Ignore);
//		OutMessage = FString::Printf(TEXT("烘焙完成：裁切结果为空，已清空旧面（测试三角形 %d，保留 0）；盒体已改为 Ignore Climbable"),
//			TotalTriangleCount);
//		return true;
//	}
//
//	// セクション生成（bEnableCollision = true で複雑衝突データに含まれる。保存対象は UPROPERTY セクション配列）。
//	// 面がある場合のみクエリ衝突を有効化し、空→非空への再生成時に NoCollision から復帰させる
//	SurfaceComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
//	const TArray<FVector2D> EmptyUV0;
//	const TArray<FColor> EmptyVertexColors;
//	const TArray<FProcMeshTangent> EmptyTangents;
//	SurfaceComp->CreateMeshSection(0, Vertices, Triangles, Normals, EmptyUV0, EmptyVertexColors, EmptyTangents, /*bCreateCollision*/ true);
//
//	// 盒体は抓握を担わない：Climbable のみ Ignore へ変更（他の衝突設定は変更しない）
//	BoxComp->Modify();
//	BoxComp->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Ignore);
//
//	OutMessage = FString::Printf(TEXT("烘焙完成：%s，保留三角形 %d、顶点 %d（测试三角形 %d）；盒体已改为 Ignore Climbable"),
//		bReusedSurface ? TEXT("已清空旧面并重新生成") : TEXT("新建烧入面"),
//		KeptTriangleCount, Vertices.Num(), TotalTriangleCount);
//	return true;
//}
// 2026.12.05 李奕勋 end

/** @brief 所属ブロックの深度を優先し、未所属なら岩面からの深度推定も試す。 */
bool LeeClimbSurfaceBake::Bake(AActor* Hold, UStaticMeshComponent* Rock, FString& OutMessage)
{
	// 2026.12.05 李奕勋 start
	// 正規入口（ApplyHold）もレベルの抓握平面（固定 X）へ投影する。
	// 保存済みの平面 X があればそれを使い、無ければこの抓点の裁切結果から決める（レベルの最初の抓点）。
	// 平面 X も裁切結果も無い場合は面を消して掴めなくする（旧岩面へ戻さない）
	OutMessage.Reset();

	TArray<FVector> WorldVertices;
	FString ClipMessage;
	if (!ClipRockToWorld(Hold, Rock, WorldVertices, ClipMessage))
	{
		OutMessage = ClipMessage;
		return false;
	}

	// 2026.12.05 李奕勋 start
	//int32 StoredHoldCount = 0;
	//if (!ResolveLevelPlaneX(Hold->GetWorld(), PlaneX, PlaneSource, StoredHoldCount))
	//{
	//	if (WorldVertices.Num() == 0)
	//	{
	//		return ClearHoldSurfaces(Hold, OutMessage, ClipMessage);
	//	}
	//	PlaneX = ComputeRepresentativePlaneX(WorldVertices, GetHoldBox(Hold)->GetComponentLocation());
	//}
	// ブロックタグ有りならマーカー X、無ければレベルの既定投票を使う。
	// タグ有りで解決失敗のときは即時 false（旧面は保持）。既定は従来どおり最初の抓点/クリア。
	double PlaneX = 0.0;
	FString PlaneSource;
	const bool bHasBlockTag = ReadHoldBlockId(Hold).IsSet();
	if (!ResolveHoldPlaneX(Hold, PlaneX, PlaneSource))
	{
		if (bHasBlockTag)
		{
			OutMessage = PlaneSource;
			return false;
		}
		if (WorldVertices.Num() == 0)
		{
			return ClearHoldSurfaces(Hold, OutMessage, ClipMessage);
		}
		PlaneX = ComputeRepresentativePlaneX(WorldVertices, GetHoldBox(Hold)->GetComponentLocation());
	}
	// 2026.12.05 李奕勋 end

	if (!ProjectToPlane(Hold, PlaneX, WorldVertices, OutMessage))
	{
		return false;
	}
	OutMessage = FString::Printf(TEXT("%s / %s"), *ClipMessage, *OutMessage);
	return true;
	// 2026.12.05 李奕勋 end
}

// 2026.12.05 李奕勋 start
/** @brief ホールドの生成クラスとルートの判定箱を照合する。 */
bool LeeClimbSurfaceBake::IsHoldActor(AActor* InActor)
{
	if (!InActor || InActor->IsPendingKillPending() || InActor->HasAnyFlags(RF_ArchetypeObject | RF_ClassDefaultObject))
	{
		return false;
	}

	// 1) 実際の抓点クラスであること：BP_ClimbHold の生成クラス（またはそのクラスパス）で判定する。
	//    BP アセットのロードに失敗しても、インスタンスのクラスパスで判定できる。
	const FString ClassPath = InActor->GetClass()->GetPathName();
	if (!ClassPath.StartsWith(LeeMapEditor::HoldClassPathPrefix))
	{
		return false;
	}

	// 2) 盒体コンポーネントを持つこと（TriggerBox 由来の実配置盒体）。
	return Cast<UBoxComponent>(InActor->GetRootComponent()) != nullptr;
}

// 2026.12.05 李奕勋 start
/** @brief 装飾専用のタグで貼り付け対象から除外するアクタを判定する。 */
bool LeeClimbSurfaceBake::IsDecorationActor(const AActor* InActor)
{
	return InActor != nullptr && InActor->Tags.Contains(LeeMapEditor::DecorationTag);
}

/** @brief 部品と所有アクタの両方から装飾の指定を調べる。 */
bool LeeClimbSurfaceBake::IsDecorationComponent(const UPrimitiveComponent* InComponent)
{
	if (InComponent == nullptr)
	{
		return false;
	}
	return InComponent->ComponentTags.Contains(LeeMapEditor::DecorationTag)
		|| IsDecorationActor(InComponent->GetOwner());
}
// 2026.12.05 李奕勋 end

/** @brief ルートの判定箱を優先し、見つからなければアクタの箱を検索する。 */
UBoxComponent* LeeClimbSurfaceBake::GetHoldBox(AActor* Hold)
{
	if (!IsValid(Hold))
	{
		return nullptr;
	}
	UBoxComponent* BoxComp = Cast<UBoxComponent>(Hold->GetRootComponent());
	if (!BoxComp)
	{
		BoxComp = Hold->FindComponentByClass<UBoxComponent>();
	}
	return BoxComp;
}

// 2026.12.09 李奕勋 start
/** @brief 取り付け先の岩を解決し、ブロック範囲を適用する前の面を切り出す。 */
bool LeeClimbSurfaceBake::ClipAttachedRock(AActor* Hold, TArray<FVector>& OutWorldVertices, FString& OutMessage)
{
	UStaticMeshComponent* Rock = ResolveAttachRock(Hold);
	if (!IsValid(Rock))
	{
		OutWorldVertices.Reset();
		OutMessage = TEXT("抓点未贴附到有效的静态网格岩体");
		return false;
	}
	return ClipRockToWorld(Hold, Rock, OutWorldVertices, OutMessage);
}

//bool LeeClimbSurfaceBake::ProjectToPlane(AActor* Hold, const double InPlaneX, const TArray<FVector>& InWorldVertices, FString& OutMessage)
/** @brief ワールド頂点を一定の X 座標へ投影し、生成面の形状と衝突を更新する。 */
bool LeeClimbSurfaceBake::ProjectToPlane(AActor* Hold, const double InPlaneX, const TArray<FVector>& InSourceVertices, FString& OutMessage)
// 2026.12.09 李奕勋 end
{
	OutMessage.Reset();

	if (!IsValid(Hold) || !FMath::IsFinite(InPlaneX))
	{
		OutMessage = TEXT("烘焙失败：Hold 参数为空 / 已销毁，或平面 X 无效");
		return false;
	}

	const UWorld* HoldWorld = Hold->GetWorld();
	if (!HoldWorld || HoldWorld->IsGameWorld())
	{
		OutMessage = TEXT("烘焙失败：只能在编辑器关卡中执行（PIE / 游戏世界禁止）");
		return false;
	}

	UBoxComponent* BoxComp = GetHoldBox(Hold);
	if (!BoxComp)
	{
		OutMessage = TEXT("烘焙失败：抓点缺少 UBoxComponent 盒体");
		return false;
	}

	// YZ 平面へ潰れたときの退化判定（投影後の 2 倍面積の二乗、cm^4）。裁切時の MinAreaSq と同じ閾値。
	constexpr double MinProjectedAreaSq = 1.0e-10;

	// 2026.12.09 李奕勋 start
	/** @brief 投影前に世界 YZ の四辺で各三角形を裁切し、頂点順を保って再三角形化する。 */
	const TOptional<FBox2D> Bounds = ReadHoldBlockBounds(Hold);
	TArray<FVector> ClippedVertices;
	if (Bounds.IsSet())
	{
		TArray<FVector> Polygon;
		for (int32 Base = 0; Base + 2 < InSourceVertices.Num(); Base += 3)
		{
			Polygon.Reset();
			Polygon.Append(InSourceVertices.GetData() + Base, 3);
			ClipPolygonByPlane(Polygon, FVector(0.0, 1.0, 0.0), Bounds->Max.X, 0.0);
			ClipPolygonByPlane(Polygon, FVector(0.0, -1.0, 0.0), -Bounds->Min.X, 0.0);
			ClipPolygonByPlane(Polygon, FVector(0.0, 0.0, 1.0), Bounds->Max.Y, 0.0);
			ClipPolygonByPlane(Polygon, FVector(0.0, 0.0, -1.0), -Bounds->Min.Y, 0.0);
			for (int32 Index = 1; Index + 1 < Polygon.Num(); ++Index)
			{
				ClippedVertices.Add(Polygon[0]);
				ClippedVertices.Add(Polygon[Index]);
				ClippedVertices.Add(Polygon[Index + 1]);
			}
		}
	}
	const TArray<FVector>& InWorldVertices = Bounds.IsSet() ? ClippedVertices : InSourceVertices;
	// 2026.12.09 李奕勋 end

	// 第 1 パス：退化の除外と、投影範囲の YZ 包囲箱を求める。
	// NormalX は UE 正面向き規約と同じ外積 (C-A)×(B-A) の X 成分で、負なら外向き法線が世界 -X。
	const FVector BoxCenter = BoxComp->GetComponentLocation();
	double MinY = BoxCenter.Y;
	double MaxY = BoxCenter.Y;
	double MinZ = BoxCenter.Z;
	double MaxZ = BoxCenter.Z;
	int32 SourceTriangleCount = 0;
	int32 DegenerateTriangleCount = 0;
	for (int32 Base = 0; Base + 2 < InWorldVertices.Num(); Base += 3)
	{
		++SourceTriangleCount;
		const FVector& A = InWorldVertices[Base];
		const FVector& B = InWorldVertices[Base + 1];
		const FVector& C = InWorldVertices[Base + 2];
		const double NormalX = (C.Y - A.Y) * (B.Z - A.Z) - (C.Z - A.Z) * (B.Y - A.Y);
		if (NormalX * NormalX < MinProjectedAreaSq)
		{
			++DegenerateTriangleCount;
			continue;
		}
		MinY = FMath::Min(MinY, FMath::Min(A.Y, FMath::Min(B.Y, C.Y)));
		MaxY = FMath::Max(MaxY, FMath::Max(A.Y, FMath::Max(B.Y, C.Y)));
		MinZ = FMath::Min(MinZ, FMath::Min(A.Z, FMath::Min(B.Z, C.Z)));
		MaxZ = FMath::Max(MaxZ, FMath::Max(A.Z, FMath::Max(B.Z, C.Z)));
	}

	// 投影範囲の中心（Y/Z）をコンポーネント原点にする。頂点の局所座標が小さくなり、
	// ワールドの大きな座標を頂点へ書かない（局所 X は常に 0）
	const double OriginY = (MinY + MaxY) * 0.5;
	const double OriginZ = (MinZ + MaxZ) * 0.5;

	// 第 2 パス：頂点を書き出す。Y/Z は裁切済み三角形の値をそのまま使い、X だけを平面 X へ置き換える。
	// 外向きが +X になる三角形は B と C を入れ替えて、すべての外向き法線を世界 -X へ揃える。
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	int32 KeptTriangleCount = 0;
	for (int32 Base = 0; Base + 2 < InWorldVertices.Num(); Base += 3)
	{
		const FVector& A = InWorldVertices[Base];
		const FVector& B = InWorldVertices[Base + 1];
		const FVector& C = InWorldVertices[Base + 2];
		const double NormalX = (C.Y - A.Y) * (B.Z - A.Z) - (C.Z - A.Z) * (B.Y - A.Y);
		if (NormalX * NormalX < MinProjectedAreaSq)
		{
			continue;
		}

		const FVector LocalA(0.0, A.Y - OriginY, A.Z - OriginZ);
		const FVector LocalB(0.0, B.Y - OriginY, B.Z - OriginZ);
		const FVector LocalC(0.0, C.Y - OriginY, C.Z - OriginZ);

		const int32 BaseIndex = Vertices.Num();
		if (NormalX > 0.0)
		{
			Vertices.Add(LocalA);
			Vertices.Add(LocalC);
			Vertices.Add(LocalB);
		}
		else
		{
			Vertices.Add(LocalA);
			Vertices.Add(LocalB);
			Vertices.Add(LocalC);
		}
		for (int32 CornerIdx = 0; CornerIdx < 3; ++CornerIdx)
		{
			Normals.Add(FVector(-1.0, 0.0, 0.0));
		}
		Triangles.Add(BaseIndex);
		Triangles.Add(BaseIndex + 1);
		Triangles.Add(BaseIndex + 2);
		++KeptTriangleCount;
	}

	// 生成面は 1 抓点 1 コンポーネント。既存の最初のものを再利用し、余分な生成面（通常は無い）は空にして掴めなくする。
	TArray<UProceduralMeshComponent*> SurfaceComps;
	CollectSurfaceComponents(Hold, SurfaceComps);
	UProceduralMeshComponent* TargetComp = nullptr;
	if (SurfaceComps.Num() > 0)
	{
		TargetComp = SurfaceComps[0];
		TargetComp->Modify();
		// 2026.12.09 李奕勋 start
		/** @brief Undo が参照する旧 BodySetup を保持し、現在のメッシュには別の形状を作る。 */
		if (GUndo)
		{
			TargetComp->ProcMeshBodySetup = nullptr;
		}
		// 2026.12.09 李奕勋 end
		TargetComp->ClearAllMeshSections();
		for (int32 Index = 1; Index < SurfaceComps.Num(); ++Index)
		{
			SurfaceComps[Index]->Modify();
			// 2026.12.09 李奕勋 start
			if (GUndo)
			{
				SurfaceComps[Index]->ProcMeshBodySetup = nullptr;
			}
			// 2026.12.09 李奕勋 end
			SurfaceComps[Index]->ClearAllMeshSections();
			SurfaceComps[Index]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
	else
	{
		TargetComp = CreateSurfaceComponent(*Hold, *BoxComp);
	}

	// 絶対変換で平面へ置く。盒体や岩体の姿勢（回転・スケール）を引き継がないため、
	// 平面の世界軸と X は岩面選区の向きに左右されない
	EnsureAbsoluteTransform(*TargetComp);
	UpdatePlaneTags(*TargetComp, InPlaneX);
	TargetComp->SetWorldTransform(FTransform(FQuat::Identity, FVector(InPlaneX, OriginY, OriginZ), FVector::OneVector));

	// 空結果：面を消して衝突を無効化する（旧岩面を掴める状態へ戻さない）。
	// 平面 X はタグへ保存するので、次回はソースができたとき同じ X へ投影できる
	if (Triangles.Num() == 0)
	{
		TargetComp->ClearAllMeshSections();
		TargetComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		EnsureBoxIgnoresClimbable(*BoxComp);
		OutMessage = FString::Printf(TEXT("烘焙完成：平面 X = %.2f 处源三角形 %d 均为空或退化，已清空旧面；盒体已改为 Ignore Climbable"),
			InPlaneX, SourceTriangleCount);
		return true;
	}

	// セクション生成（bCreateCollision = true で複雑衝突データに含まれる。保存対象は UPROPERTY セクション配列）。
	// 空結果から戻ったときのために Query Only へ明示的に復帰させる
	TargetComp->SetCollisionResponseToAllChannels(ECR_Ignore);
	TargetComp->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);
	TargetComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	const TArray<FVector2D> EmptyUV0;
	const TArray<FColor> EmptyVertexColors;
	const TArray<FProcMeshTangent> EmptyTangents;
	TargetComp->CreateMeshSection(0, Vertices, Triangles, Normals, EmptyUV0, EmptyVertexColors, EmptyTangents, /*bCreateCollision*/ true);

	// 盒体は抓握を担わない：Climbable のみ Ignore へ変更（他の衝突設定は変更しない）
	EnsureBoxIgnoresClimbable(*BoxComp);

	//OutMessage = FString::Printf(TEXT("烘焙完成：平面 X = %.2f，保留三角形 %d、顶点 %d（源三角形 %d，YZ 投影退化 %d）；外向き法線は世界 -X，盒体已改为 Ignore Climbable"),
	OutMessage = FString::Printf(TEXT("烘焙完成：平面 X = %.2f，保留三角形 %d、顶点 %d（源三角形 %d，YZ 投影退化 %d），外法线为世界 -X，盒体忽略 Climbable"),
		InPlaneX, KeptTriangleCount, Vertices.Num(), SourceTriangleCount, DegenerateTriangleCount);
	return true;
}

/** @brief 保存形状または岩面を使ってホールドを所属先の登攀面に合わせる。 */
bool LeeClimbSurfaceBake::BakeToLevelPlane(AActor* Hold, const bool bPreferSavedGeometry, FString& OutMessage)
{
	OutMessage.Reset();

	if (!IsValid(Hold))
	{
		OutMessage = TEXT("烘焙失败：Hold 参数为空 / 已销毁");
		return false;
	}

	const UWorld* HoldWorld = Hold->GetWorld();
	if (!HoldWorld || HoldWorld->IsGameWorld())
	{
		OutMessage = TEXT("烘焙失败：只能在编辑器关卡中执行（PIE / 游戏世界禁止）");
		return false;
	}

	UBoxComponent* BoxComp = GetHoldBox(Hold);
	if (!BoxComp)
	{
		OutMessage = TEXT("烘焙失败：抓点缺少 UBoxComponent 盒体");
		return false;
	}

	FHoldPlan Plan;
	Plan.Hold = Hold;
	Plan.Label = Hold->GetActorLabel();
	Plan.BoxCenter = BoxComp->GetComponentLocation();
	CollectPlanGeometry(Hold, bPreferSavedGeometry, Plan);
	// 2026.12.09 李奕勋 start
	if (Plan.bKeepExistingCollision)
	{
		OutMessage = Plan.Source;
		return false;
	}
	// 2026.12.09 李奕勋 end

	// 平面 X はレベル内の抓点に保存済みの値（この抓点自身を含む）を優先する。
	// 無ければこの抓点のソースから決める（レベルの最初の抓点）
	double PlaneX = 0.0;
	FString PlaneSource;
	// 2026.12.05 李奕勋 start
	//int32 StoredHoldCount = 0;
	////if (!ResolveLevelPlaneX(HoldWorld, PlaneX, PlaneSource, StoredHoldCount))
	//if (!ResolveLevelPlaneX(Hold->GetWorld(), PlaneX, PlaneSource, StoredHoldCount))
	// ブロックタグ有りならマーカー X、無ければレベルの既定投票を使う。
	// タグ有りで解決失敗のときは即時 false（旧面は保持）。既定は従来どおり最初の抓点/クリア。
	const bool bHasBlockTag = ReadHoldBlockId(Hold).IsSet();
	if (!ResolveHoldPlaneX(Hold, PlaneX, PlaneSource))
	// 2026.12.05 李奕勋 end
	{
		// 2026.12.05 李奕勋 start
		// タグ有りで解決失敗：旧面を保持したまま即時失敗する
		if (bHasBlockTag)
		{
			OutMessage = PlaneSource;
			return false;
		}
		// 2026.12.05 李奕勋 end
		if (!Plan.bHasGeometry)
		{
			// 平面 X もソースも無い：面を消して掴めなくする
			return ClearHoldSurfaces(Hold, OutMessage, Plan.Source);
		}
		PlaneX = ComputeRepresentativePlaneX(Plan.WorldVertices, Plan.BoxCenter);
	}

	if (!ProjectToPlane(Hold, PlaneX, Plan.WorldVertices, OutMessage))
	{
		return false;
	}
	OutMessage = FString::Printf(TEXT("%s / %s"), *Plan.Source, *OutMessage);
	return true;
}
// 2026.12.05 李奕勋 end

/** @brief 焼き込み済みの面を識別タグで検索する。 */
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

// 2026.12.05 李奕勋 start
/** @brief 現状維持の項目を除き、実際の書き込みが必要か確認する。 */
bool LeeClimbSurfaceBake::FMigrationPlan::NeedsChanges() const
{
	//if (!bValid || !bPlaneXResolved)
	if (!bValid)
	{
		return false;
	}
	for (const FHoldPlan& Plan : Holds)
	{
		//if ((bPlaneXResolved && !Plan.bRejected) || HasGripCollision(Plan.Hold.Get()))
		// 2026.12.05 李奕勋 start
		// タグ解決失敗の保持項は書き込み対象外。全局 bPlaneXResolved の代わりに
		// 各点の TargetPlaneX（既定段の自動値も配布済み）で判断する。空点の診断は従来どおり。
		if (Plan.bKeepExistingCollision)
		{
			continue;
		}
		if ((Plan.TargetPlaneX.IsSet() && !Plan.bRejected) || HasGripCollision(Plan.Hold.Get()))
		// 2026.12.05 李奕勋 end
		{
			return true;
		}
	}
	return false;
}

/** @brief レベルを変更せずに各ホールドの投影元と目標深度を整理する。 */
bool LeeClimbSurfaceBake::BuildLevelPlan(UWorld* World, const bool bForceRebakeAll, const bool bPreferSavedGeometry, FMigrationPlan& OutPlan)
{
	OutPlan = FMigrationPlan();
	if (!World || !World->IsEditorWorld())
	{
		return false;
	}
	OutPlan.bValid = true;

	ULevel* Level = World->GetCurrentLevel();
	if (!Level)
	{
		return true;
	}

	// 1) 抓点に保存済みの平面 X から、レベルの平面 X の候補を探す
	double StoredPlaneX = 0.0;
	FString StoredSource;
	int32 StoredHoldCount = 0;
	// 2026.12.10 Lee start
	// ResolveLevelPlaneX の冗長ラッパーを通さず、取得済みの Level で直接投票する。元のコードは消さない
	//const bool bStoredResolved = ResolveLevelPlaneX(World, StoredPlaneX, StoredSource, StoredHoldCount);
	const bool bStoredResolved = ResolveDefaultBlockPlaneX(Level, StoredPlaneX, StoredSource, StoredHoldCount);
	// 2026.12.10 Lee end

	// 2) 抓点ごとに、平面が最新でないものだけソースを集める（読み取りのみ）
	for (AActor* Actor : Level->Actors)
	{
		if (!IsHoldActor(Actor))
		{
			continue;
		}
		UBoxComponent* BoxComp = GetHoldBox(Actor);
		if (!BoxComp)
		{
			continue;
		}

		// 2026.12.05 李奕勋 start
		//if (!bForceRebakeAll && bStoredResolved && IsPlaneUpToDate(Actor, BoxComp, StoredPlaneX))
		//{
		//	++OutPlan.UpToDateCount;
		//	continue;
		//}
		//
		//FHoldPlan Plan;
		//Plan.Hold = Actor;
		//Plan.Label = Actor->GetActorLabel();
		//Plan.BoxCenter = BoxComp->GetComponentLocation();
		//CollectPlanGeometry(Actor, bPreferSavedGeometry, Plan);
		//OutPlan.Holds.Add(MoveTemp(Plan));
		// 各点の目標 X を先に決める:タグ付きは ResolveHoldPlaneX（マーカー X、失敗は保持項）、
		// 無タグは既定投票 StoredPlaneX（未解決なら空のまま自動基準へ委ねる）。
		FHoldPlan Plan;
		Plan.Hold = Actor;
		Plan.Label = Actor->GetActorLabel();
		Plan.BoxCenter = BoxComp->GetComponentLocation();

		const TOptional<FGuid> BlockId = ReadHoldBlockId(Actor);
		if (BlockId.IsSet())
		{
			double TargetX = 0.0;
			FString TargetSource;
			if (!ResolveHoldPlaneX(Actor, TargetX, TargetSource))
			{
				// マーカー無し／位置不正:既存の衝突面を一切触らない保持項として登録する
				Plan.bKeepExistingCollision = true;
				Plan.Source = TargetSource;
				OutPlan.Holds.Add(MoveTemp(Plan));
				continue;
			}
			Plan.TargetPlaneX = TargetX;
		}
		else if (bStoredResolved)
		{
			Plan.TargetPlaneX = StoredPlaneX;
		}

		// IsPlaneUpToDate は各点の目標 X（既定段は StoredPlaneX、タグ付きはマーカー X）と比較する
		if (!bForceRebakeAll && Plan.TargetPlaneX.IsSet() && IsPlaneUpToDate(Actor, BoxComp, *Plan.TargetPlaneX))
		{
			++OutPlan.UpToDateCount;
			continue;
		}
		// 2026.12.05 李奕勋 end

		CollectPlanGeometry(Actor, bPreferSavedGeometry, Plan);
		OutPlan.Holds.Add(MoveTemp(Plan));
	}

	// 3) 保存済みの値が無ければ自動基準で決める
	if (bStoredResolved)
	{
		OutPlan.bPlaneXResolved = true;
		OutPlan.PlaneX = StoredPlaneX;
		OutPlan.PlaneSource = StoredSource;
	}
	else
	{
		const int32 StartIndex = PickAutoBaseHoldIndex(World, OutPlan.Holds);
		if (StartIndex != INDEX_NONE)
		{
			const FHoldPlan& StartPlan = OutPlan.Holds[StartIndex];
			OutPlan.bPlaneXResolved = true;
			OutPlan.PlaneX = ComputeRepresentativePlaneX(StartPlan.WorldVertices, StartPlan.BoxCenter);
			OutPlan.PlaneSource = FString::Printf(TEXT("自动基准：%s（起步抓点中心最近的岩面）"), *StartPlan.Label);
		}

		// 2026.12.05 李奕勋 start
		// 自動既定値を「未解決（TargetPlaneX 空）かつ保持項でない」計画項だけへ配る。
		// タグ付きは各自のマーカー X を持ち、失敗保持項は触らないため対象外。
		if (OutPlan.bPlaneXResolved)
		{
			for (FHoldPlan& Plan : OutPlan.Holds)
			{
				if (!Plan.TargetPlaneX.IsSet() && !Plan.bKeepExistingCollision)
				{
					Plan.TargetPlaneX = OutPlan.PlaneX;
				}
			}
		}
		// 2026.12.05 李奕勋 end
	}
	return true;
}

/** @brief 計画に従って必要な面だけを書き換え、結果をホールドごとに集計する。 */
bool LeeClimbSurfaceBake::CommitLevelPlan(const FMigrationPlan& InPlan, LeeMapEditor::FLeeGripPlaneMigrateResult& OutResult)
{
	OutResult = LeeMapEditor::FLeeGripPlaneMigrateResult();
	OutResult.bPlaneXResolved = InPlan.bPlaneXResolved;
	OutResult.PlaneX = InPlan.PlaneX;
	OutResult.PlaneSource = InPlan.PlaneSource;
	OutResult.SkippedCount = InPlan.UpToDateCount;
	//if (!InPlan.bValid || !InPlan.bPlaneXResolved)
	if (!InPlan.bValid)
	{
		return false;
	}

	for (const FHoldPlan& Plan : InPlan.Holds)
	{
		LeeMapEditor::FLeeGripPlaneMigrateItem& Item = OutResult.Items.AddDefaulted_GetRef();
		Item.Hold = Plan.Hold;
		Item.Label = Plan.Label;

		// 2026.12.05 李奕勋 start
		// タグ解決失敗の保持項を最初に処理する:既存の衝突面には一切触れず、失敗として記録するだけ。
		if (Plan.bKeepExistingCollision)
		{
			++OutResult.FailedCount;
			Item.Message = Plan.Source;
			continue;
		}
		// 2026.12.05 李奕勋 end

		AActor* Hold = Plan.Hold.Get();
		//if (Plan.bRejected || !IsValid(Hold))
		if (!IsValid(Hold))
		{
			++OutResult.FailedCount;
			Item.Message = Plan.Source;
			continue;
		}
		//if (Plan.bRejected || !InPlan.bPlaneXResolved)
		// 2026.12.05 李奕勋 start
		// 書き込み可能判定は各点の TargetPlaneX で行う（既定段の自動配布値を含む）
		if (Plan.bRejected || !Plan.TargetPlaneX.IsSet())
		// 2026.12.05 李奕勋 end
		{
			++OutResult.FailedCount;
			Item.Message = Plan.Source;
			if (HasGripCollision(Hold) && ClearHoldSurfaces(Hold, Item.Message, Plan.Source))
			{
				Item.bChanged = true;
				++OutResult.ChangedCount;
			}
			continue;
		}

		FString Message;
		//if (ProjectToPlane(Hold, InPlan.PlaneX, Plan.WorldVertices, Message))
		// 2026.12.05 李奕勋 start
		if (ProjectToPlane(Hold, *Plan.TargetPlaneX, Plan.WorldVertices, Message))
		// 2026.12.05 李奕勋 end
		{
			Item.bOk = true;
			Item.bChanged = true;
			++OutResult.ChangedCount;
			Item.Message = FString::Printf(TEXT("%s / %s"), *Plan.Source, *Message);
		}
		else
		{
			++OutResult.FailedCount;
			Item.Message = Message;
		}
	}
	return true;
}

// 2026.12.05 李奕勋 start
// 2026.12.10 Lee start
// 転送ラッパー ResolveLevelPlaneX を廃止。元のコードは消さない
//bool LeeClimbSurfaceBake::ResolveLevelPlaneX(UWorld* World, double& OutPlaneX, FString& OutSource, int32& OutHoldCount)
//{
//	// 既定（ブロックタグ無し抓点のみ）の投票 ResolveDefaultBlockPlaneX への窓口。
//	// ワールドからレベルへ詰め替えるだけ。タグ付き抓点は既定投票から除外される。
//	ULevel* Level = World ? World->GetCurrentLevel() : nullptr;
//	return ResolveDefaultBlockPlaneX(Level, OutPlaneX, OutSource, OutHoldCount);
//}
// 2026.12.10 Lee end

// 旧実装（投票本体）。ULevel* 版の ResolveDefaultBlockPlaneX へ移したため退避（元コードは消さない）。
//bool LeeClimbSurfaceBake::ResolveLevelPlaneX(UWorld* World, double& OutPlaneX, FString& OutSource, int32& OutHoldCount)
//{
//	OutPlaneX = 0.0;
//	OutSource.Reset();
//	OutHoldCount = 0;
//
//	ULevel* Level = World ? World->GetCurrentLevel() : nullptr;
//	if (!Level)
//	{
//		return false;
//	}
//
//	struct FPlaneXEntry
//	{
//		double PlaneX = 0.0; //!< 平面 X（cm）
//		int32 Count = 0;     //!< この値を保存している抓点数
//	};
//	TArray<FPlaneXEntry> Entries;
//	int32 StoredHoldCount = 0;
//	for (AActor* Actor : Level->Actors)
//	{
//		if (!IsHoldActor(Actor))
//		{
//			continue;
//		}
//		double StoredPlaneX = 0.0;
//		if (!GetStoredPlaneX(Actor, StoredPlaneX))
//		{
//			continue;
//		}
//		++StoredHoldCount;
//
//		bool bMerged = false;
//		for (FPlaneXEntry& Entry : Entries)
//		{
//			if (FMath::Abs(Entry.PlaneX - StoredPlaneX) <= PlaneXTolerance)
//			{
//				++Entry.Count;
//				bMerged = true;
//				break;
//			}
//		}
//		if (!bMerged)
//		{
//			FPlaneXEntry& NewEntry = Entries.AddDefaulted_GetRef();
//			NewEntry.PlaneX = StoredPlaneX;
//			NewEntry.Count = 1;
//		}
//	}
//
//	if (Entries.Num() == 0)
//	{
//		return false;
//	}
//
//	// 最も多くの抓点が共有する値。同数なら値が小さい方（結果が決定的に定まる）
//	const FPlaneXEntry* BestEntry = &Entries[0];
//	for (const FPlaneXEntry& Entry : Entries)
//	{
//		if (Entry.Count > BestEntry->Count
//			|| (Entry.Count == BestEntry->Count && Entry.PlaneX < BestEntry->PlaneX))
//		{
//			BestEntry = &Entry;
//		}
//	}
//
//	OutPlaneX = BestEntry->PlaneX;
//	OutHoldCount = StoredHoldCount;
//	OutSource = FString::Printf(TEXT("已保存抓点（%d / %d 个抓点共用，X = %.2f cm）"), BestEntry->Count, StoredHoldCount, OutPlaneX);
//	return true;
//}

/** @brief 明示的な所属のないホールドだけで保存済みの深度を集計する。 */
bool LeeClimbSurfaceBake::ResolveDefaultBlockPlaneX(ULevel* Level, double& OutPlaneX, FString& OutSource, int32& OutHoldCount)
{
	OutPlaneX = 0.0;
	OutSource.Reset();
	OutHoldCount = 0;

	if (!Level)
	{
		return false;
	}

	/** @brief 近い深度ごとに既定ブロックのホールドを集計する投票項目。 */
	struct FPlaneXEntry
	{
		double PlaneX = 0.0; //!< 平面 X（cm）
		int32 Count = 0;     //!< この値を保存している抓点数
	};
	TArray<FPlaneXEntry> Entries;
	int32 StoredHoldCount = 0;
	for (AActor* Actor : Level->Actors)
	{
		if (!IsHoldActor(Actor))
		{
			continue;
		}
		// ブロック ID タグ付きの抓点（無効 GUID の設定済み値を含む）は既定投票から除外する
		if (ReadHoldBlockId(Actor).IsSet())
		{
			continue;
		}
		double StoredPlaneX = 0.0;
		if (!GetStoredPlaneX(Actor, StoredPlaneX))
		{
			continue;
		}
		++StoredHoldCount;

		bool bMerged = false;
		for (FPlaneXEntry& Entry : Entries)
		{
			if (FMath::Abs(Entry.PlaneX - StoredPlaneX) <= PlaneXTolerance)
			{
				++Entry.Count;
				bMerged = true;
				break;
			}
		}
		if (!bMerged)
		{
			FPlaneXEntry& NewEntry = Entries.AddDefaulted_GetRef();
			NewEntry.PlaneX = StoredPlaneX;
			NewEntry.Count = 1;
		}
	}

	if (Entries.Num() == 0)
	{
		return false;
	}

	// 最も多くの抓点が共有する値。同数なら値が小さい方（結果が決定的に定まる）
	const FPlaneXEntry* BestEntry = &Entries[0];
	for (const FPlaneXEntry& Entry : Entries)
	{
		if (Entry.Count > BestEntry->Count
			|| (Entry.Count == BestEntry->Count && Entry.PlaneX < BestEntry->PlaneX))
		{
			BestEntry = &Entry;
		}
	}

	OutPlaneX = BestEntry->PlaneX;
	OutHoldCount = StoredHoldCount;
	OutSource = FString::Printf(TEXT("已保存抓点（%d / %d 个抓点共用，X = %.2f cm）"), BestEntry->Count, StoredHoldCount, OutPlaneX);
	return true;
}
// 2026.12.05 李奕勋 end

// 2026.12.05 李奕勋 start
/** @brief 所属指定の有無でマーカーの深度と既定ブロックの深度を使い分ける。 */
bool LeeClimbSurfaceBake::ResolveHoldPlaneX(AActor* Hold, double& OutPlaneX, FString& OutSource)
{
	OutPlaneX = 0.0;
	OutSource.Reset();

	const TOptional<FGuid> BlockId = ReadHoldBlockId(Hold);
	if (!BlockId.IsSet())
	{
		// タグ無し：レベルの既定投票に従う（旧入口 ResolveLevelPlaneX と同じ結果になる）
		int32 DefaultHoldCount = 0;
		return ResolveDefaultBlockPlaneX(Hold ? Hold->GetLevel() : nullptr, OutPlaneX, OutSource, DefaultHoldCount);
	}

	// タグ有り：同じレベルのブロック マーカーから平面 X を取る
	ATargetPoint* Marker = FindGripBlockMarker(Hold ? Hold->GetLevel() : nullptr, *BlockId);
	if (!Marker)
	{
		OutSource = FString::Printf(TEXT("烘焙失败：抓点属于区块 %s，但所在关卡中没有对应的目标点标记"), *BlockId->ToString());
		return false;
	}

	const double MarkerX = Marker->GetActorLocation().X;
	if (!FMath::IsFinite(MarkerX))
	{
		OutSource = FString::Printf(TEXT("烘焙失败：区块 %s 的目标点标记位置 X 无效"), *BlockId->ToString());
		return false;
	}

	OutPlaneX = MarkerX;
	OutSource = FString::Printf(TEXT("区块标记（BlockId=%s，X = %.2f cm）"), *BlockId->ToString(), MarkerX);
	return true;
}

/** @brief 切り出した岩面の頂点から代表となる X 座標を推定する。 */
bool LeeClimbSurfaceBake::TryReadRepresentativeRockX(AActor* Hold, double& OutPlaneX, FString& OutSource)
{
	OutPlaneX = 0.0;
	OutSource.Reset();

	UBoxComponent* BoxComp = GetHoldBox(Hold);
	if (!BoxComp)
	{
		OutSource = TEXT("读取失败：抓点缺少 UBoxComponent 盒体");
		return false;
	}

	UStaticMeshComponent* Rock = ResolveAttachRock(Hold);
	if (!Rock)
	{
		OutSource = TEXT("读取失败：抓点未贴附到岩体（AttachParent 不是静态网格组件）");
		return false;
	}

	TArray<FVector> WorldVertices;
	FString ClipMessage;
	if (!ClipRockToWorld(Hold, Rock, WorldVertices, ClipMessage))
	{
		OutSource = ClipMessage;
		return false;
	}
	if (WorldVertices.Num() == 0)
	{
		// 非空の裁切結果が無い場合は失敗扱い（代表 X を決められない）
		OutSource = TEXT("读取失败：岩体裁切结果为空，没有可用的代表 X");
		return false;
	}

	OutPlaneX = ComputeRepresentativePlaneX(WorldVertices, BoxComp->GetComponentLocation());
	OutSource = FString::Printf(TEXT("岩体裁切代表 X（%d 个三角形，X = %.2f cm）"), WorldVertices.Num() / 3, OutPlaneX);
	return true;
}
// 2026.12.05 李奕勋 end

/** @brief 保存された平面からワールド X 座標を取り出す。 */
bool LeeClimbSurfaceBake::GetStoredPlaneX(AActor* Hold, double& OutPlaneX)
{
	OutPlaneX = 0.0;
	UProceduralMeshComponent* Plane = FindPlane(Hold);
	if (!Plane)
	{
		return false;
	}
	for (const FName& Tag : Plane->ComponentTags)
	{
		if (ParsePlaneXTag(Tag, OutPlaneX))
		{
			return true;
		}
	}
	return false;
}

/** @brief 焼き込み面の中から固定深度を示すタグの付いた部品を選ぶ。 */
UProceduralMeshComponent* LeeClimbSurfaceBake::FindPlane(AActor* Hold)
{
	TArray<UProceduralMeshComponent*> SurfaceComps;
	CollectSurfaceComponents(Hold, SurfaceComps);
	for (UProceduralMeshComponent* SurfaceComp : SurfaceComps)
	{
		if (SurfaceComp->ComponentTags.Contains(PlaneTag))
		{
			return SurfaceComp;
		}
	}
	return nullptr;
}

/** @brief 登攀面の三角形をワールド座標の頂点列として読み戻す。 */
bool LeeClimbSurfaceBake::ReadPlaneWorldTriangles(AActor* Hold, TArray<FVector>& OutWorldVertices)
{
	OutWorldVertices.Reset();
	UProceduralMeshComponent* Plane = FindPlane(Hold);
	return IsQueryableSurface(Plane) && ReadSectionWorldTriangles(Plane, OutWorldVertices);
}
// 2026.12.05 李奕勋 end
// 2026.12.18 李奕勋 end
