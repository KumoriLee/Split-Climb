#include "Lee/LeeMapEditorTool.h"
// 2026.12.18 李奕勋 start

// 2026.12.10 Lee start
// FLeeMapEditorTempWorldScope は未使用のため include を外す。元のコードは消さない
//#include "Lee/LeeMapEditorTempWorld.h"
#include "AssetRegistry/AssetData.h"
#include "ContentBrowserModule.h"
#include "GenericPlatform/ICursor.h"
#include "HitProxies.h"
#include "IContentBrowserSingleton.h"
#include "Modules/ModuleManager.h"
// 2026.12.10 Lee end

// 2026.12.01 李奕勋 start
// 盒体の Climbable Ignore 化に伴い、真实岩面の烘焙を別実装（LeeClimbSurfaceBake）に委譲する。
// 烘焙結果のログ出力のためモジュールヘッダ（LogLeeSplitClimbMapEditor 宣言）も参照する。
// 幾何拾取の距離計算で TNumericLimits を使う
#include "LeeClimbSurfaceBake.h"
#include "Lee/LeeSplitClimbMapEditorModule.h"
#include "Math/NumericLimits.h"
// 2026.12.01 李奕勋 end
// 2026.12.11 Lee start
#include "Lee/LeeMeshKind.h"
// 2026.12.11 Lee end

// 2026.12.04 李奕勋 start
// 路線平面エディタプレビューで烘焙済み生成面（section 0）の頂点を読むための完全型。
// 幾何データは読み取り専用で使い、書き換えは行わない
#include "ProceduralMeshComponent.h"
// 2026.12.04 李奕勋 end

// 2026.12.05 李奕勋 start
// 抓握平面：レベルを開いたイベント（Editor.h は既存 include）、
// 原生ツールで抓点・岩体を動かしたことを受けるプロパティ変更イベント、再入防止の TGuardValue
#include "Templates/UnrealTemplate.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectGlobals.h"
// 2026.12.05 李奕勋 end

#include "CanvasItem.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "EditorModeManager.h"
// 2026.12.05 李奕勋 start
// 抓握区块マーカー（ATargetPoint）・アクタ選択の取得に使う
//（EditorUndoClient.h は継承のためヘッダ側へ移動。エディタワールドは既存の Editor.h から取得）
//#include "EditorUndoClient.h"
#include "Engine/Selection.h"
#include "Engine/TargetPoint.h"
// UE 5.9 に Engine/WorldContext.h は存在しない（元のコードは消さない）
//#include "Engine/WorldContext.h"
// 2026.12.05 李奕勋 end
#include "EditorViewportClient.h"
#include "Engine/Blueprint.h"
#include "Engine/Canvas.h"
// 2026.12.05 李奕勋 start
#include "Engine/CollisionProfile.h"
// 2026.12.05 李奕勋 end
#include "Engine/Engine.h"
#include "Engine/EngineTypes.h"
#include "Engine/Level.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "InputCoreTypes.h"
#include "LevelEditorViewport.h"
#include "PrimitiveDrawingUtils.h"
#include "ScopedTransaction.h"
#include "SceneView.h"
#include "Styling/CoreStyle.h"
#include "WorldCollision.h"

#define LEE_TRACE_RANGE (1.0e8)
#define LEE_ORTHO_BACKOFF (1.0e8)

namespace
{
	/// @param bTraceComplex 詳細な衝突形状を使うか。
	/// @return 指定の精度を反映したレイ判定の設定。
	/** @brief ツール内部共通のトレース用クエリパラメータを生成する。 */
	FCollisionQueryParams MakeTraceParams(bool bTraceComplex)
	{
		return FCollisionQueryParams(TEXT("LeeSplitClimbMapEditorTrace"), bTraceComplex);
	}

	/// @param InType ホールドの強度区分。
	/// @return 強度に対応するホールドの表示名。
	/** @brief 強弱タグの表示名を返す。 */
	const TCHAR* HoldTagDisplayName(LeeMapEditor::ELeeHoldType InType)
	{
		return InType == LeeMapEditor::ELeeHoldType::Strong ? TEXT("GripStrong") : TEXT("GripWeak");
	}

	/// @param InResponse 表示する衝突応答。
	/// @return 衝突応答を識別する文字列。
	/** @brief 衝突応答の表示名を返す。 */
	const TCHAR* CollisionResponseName(ECollisionResponse InResponse)
	{
		switch (InResponse)
		{
			case ECR_Block: return TEXT("Block");
			case ECR_Overlap: return TEXT("Overlap");
			case ECR_Ignore: return TEXT("Ignore");
			default: return TEXT("Default");
		}
	}

	// 2026.12.10 Lee start
	/** @brief 活動中の明示抓握区块に対するビューポート 8 ハンドル（4 辺中点＋4 角点）の HitProxy。 */
	struct HLeeGripBlockResizeProxy : public HHitProxy
	{
		DECLARE_HIT_PROXY();

		FGuid BlockId;       //!< 対象の明示抓握区块 ID
		int32 EdgeMask = 0;  //!< 操作する辺のビットマスク（LeeMapEditor::GripBlockEdge）

		/**
		 * @brief クリック位置から操作対象のブロックと辺を特定できるようにする。
		 * @param InBlockId 対象ブロックの識別子。
		 * @param InEdgeMask 操作する辺または奥行きを指定するビット列。
		 */
		HLeeGripBlockResizeProxy(const FGuid& InBlockId, const int32 InEdgeMask)
			: HHitProxy(HPP_UI)
			, BlockId(InBlockId)
			, EdgeMask(InEdgeMask)
		{
		}

		/**
		 * @brief 奥行き、辺、角の操作に応じてカーソルを切り替える。
		 * @return ハンドルの操作方向に対応するカーソル。
		 */
		virtual EMouseCursor::Type GetMouseCursor() override
		{
			if (EdgeMask == LeeMapEditor::GripBlockEdge::DepthX)
			{
				return EMouseCursor::GrabHand;
			}
			const bool bHasY = (EdgeMask & (LeeMapEditor::GripBlockEdge::MinY | LeeMapEditor::GripBlockEdge::MaxY)) != 0;
			const bool bHasZ = (EdgeMask & (LeeMapEditor::GripBlockEdge::MinZ | LeeMapEditor::GripBlockEdge::MaxZ)) != 0;
			if (bHasY && bHasZ)
			{
				return EMouseCursor::CardinalCross;
			}
			if (bHasY)
			{
				return EMouseCursor::ResizeLeftRight;
			}
			if (bHasZ)
			{
				return EMouseCursor::ResizeUpDown;
			}
			return EMouseCursor::Default;
		}
	};

	IMPLEMENT_HIT_PROXY(HLeeGripBlockResizeProxy, HHitProxy);

	/// @param InRayStart ワールド空間でのレイの始点。
	/// @param InRayDir ワールド空間でのレイの方向。
	/// @param bInIsOrtho 正投影ビューからの操作か。
	/// @param InAxisY 操作軸を通るワールド Y 座標。
	/// @param InAxisZ 操作軸を通るワールド Z 座標。
	/// @param OutWorldX 投影で得たワールド X 座標（cm）。
	/// @return 操作軸上の位置を求められた場合は true。
	/** @brief ワールドレイと世界 X 軸直線 (x, InAxisY, InAxisZ) の最近接 X 座標を求める。 */
	bool ProjectRayOntoWorldXAxis(const FVector& InRayStart, const FVector& InRayDir, bool bInIsOrtho,
		double InAxisY, double InAxisZ, double& OutWorldX)
	{
		const double B = InRayDir.X;
		const double Denom = 1.0 - B * B;
		if (Denom <= 1.0e-5)
		{
			return false;
		}
		const FVector W0(-InRayStart.X, InAxisY - InRayStart.Y, InAxisZ - InRayStart.Z);
		const double D = W0.X;
		const double E = FVector::DotProduct(InRayDir, W0);
		const double RayT = (E - B * D) / Denom;
		if (!bInIsOrtho && RayT <= 0.0)
		{
			return false;
		}
		const double AxisX = (B * E - D) / Denom;
		if (!FMath::IsFinite(AxisX) || FMath::Abs(AxisX) > HALF_WORLD_MAX)
		{
			return false;
		}
		OutWorldX = AxisX;
		return true;
	}

	/// @param InLevel ブロックを検索するレベル。
	/// @param InBlockId 対象ブロックの識別子。
	/// @return 所属ブロックを識別する表示文字列。
	/** @brief 抓握区块 ID を表示名（默认 / マーカー名 / 失效）へ整形する共通ヘルパー。 */
	FString FormatGripBlockLabel(ULevel* InLevel, const TOptional<FGuid>& InBlockId)
	{
		if (!InBlockId.IsSet())
		{
			return TEXT("默认");
		}
		if (InLevel)
		{
			if (const ATargetPoint* Marker = LeeClimbSurfaceBake::FindGripBlockMarker(InLevel, InBlockId.GetValue()))
			{
				return Marker->GetActorLabel();
			}
			return FString::Printf(TEXT("区块 %s（失效）"), *InBlockId->ToString());
		}
		return FString::Printf(TEXT("区块 %s"), *InBlockId->ToString());
	}

	/// @param InPlan 読み取り済みの移行計画。
	/// @param OutResult ホールドごとの処理結果を格納する集計。
	/** @brief 書き込み不要の移行計画に失效保持項がある場合のみ、トランザクション無しで結果ログ項目を構築する。 */
	void CollectKeepOnlyMigrateResult(const LeeClimbSurfaceBake::FMigrationPlan& InPlan, LeeMapEditor::FLeeGripPlaneMigrateResult& OutResult)
	{
		for (const LeeClimbSurfaceBake::FHoldPlan& HoldPlan : InPlan.Holds)
		{
			if (HoldPlan.bKeepExistingCollision)
			{
				LeeClimbSurfaceBake::CommitLevelPlan(InPlan, OutResult);
				return;
			}
		}
	}
	// 2026.12.10 Lee end

	// 2026.11.25 Lee start
	// 2026.11.27 李奕勋 start
	/**
	 * @brief 朝向ロック（世界 ±X への吸附・30° 適用拦截・パネル表示）の撤回に伴い、
	 *        下記の主攀爬面チェックは参照元が無くなったためコメント化して保持する。
	 *        元のコードは消さない。
	 */
	/** @brief 主攀爬面の法線に許容する ±X からの最大角度（度）。境界値を含む（閾値の単一ソース）。 */
	//constexpr double MainFaceMaxAngleDeg = 30.0;

	///**
	// * @brief 主攀爬面が世界 YZ 平面に平行かを判定する（法線が ±X の許容角内）。
	// *        制約の対象は局所的な落点・盒体の朝向（アンカー法線＝盒体ローカル Y の向き）であり、
	// *        岩壁全体の設置が正しいことを保証するものではない。
	// *        非有限法線は ContainsNaN() で先に拒否し、安全な単位法線の |X| と
	// *        cos(許容角) を比較する。+X と -X の両方向を許し、ちょうど許容角の境界値も合格とする。
	// * @param InNormal 面法線（ワールド。FLeeSurfaceAnchor::Normal を想定）。
	// * @return 法線が ±X となす角が許容角以下なら true。
	// */
	//bool IsMainFaceWithinTolerance(const FVector& InNormal)
	//{
	//	if (InNormal.ContainsNaN())
	//	{
	//		return false;
	//	}
	//	const FVector SafeNormal = InNormal.GetSafeNormal();
	//	if (SafeNormal.IsNearlyZero())
	//	{
	//		// 無効な法線（ゼロ近傍）は拒否する
	//		return false;
	//	}
	//	return FMath::Abs(SafeNormal.X) >= FMath::Cos(FMath::DegreesToRadians(MainFaceMaxAngleDeg));
	//}

	///**
	// * @brief 主攀爬面チェックの統一不合格文を生成する（エディタツール文字は中国語）。
	// *        適用拒否メッセージとパネル状態表示で共用し、閾値は MainFaceMaxAngleDeg の単一ソース。
	// * @return 「抓点朝向偏离世界 ±X 超过 30°…」形式の説明文。
	// */
	//FString MainFaceCheckRejectText()
	//{
	//	return FString::Printf(TEXT("抓点朝向偏离世界 ±X 超过 %.0f°。请将主攀爬面对齐世界 YZ 平面，或重新选面。"), MainFaceMaxAngleDeg);
	//}
	// 2026.11.27 李奕勋 end
	// 2026.11.25 Lee end

	// 2026.12.04 李奕勋 start
	// 路線抓握平面エディタプレビュー（青グリッド＋投影ライン）の固定パラメータ
	/** @brief グリッドの基礎ステップ（cm）。計算した最小ステップはこの値の整数倍へ切り上げる。 */
	constexpr double RoutePlaneGridBaseStepCm = 100.0;

	/** @brief 抓点 YZ 範囲の外側へ足すグリッド余白（cm）。 */
	constexpr double RoutePlaneGridMarginCm = 100.0;

	/** @brief グリッド 1 軸あたりの最大線数。ステップは 1 軸スパン÷この値 を切り上げて決め、描画ループもこの本数を上限とする。 */
	constexpr int32 RoutePlaneGridMaxLinesPerAxis = 64;

	/** @brief 投影ラインの 1 フレームあたり最大線分数。超過分は打ち切り（グリッドは常に全体を描く）。 */
	constexpr int32 RoutePlaneProjMaxSegmentsPerFrame = 8192;

	/** @brief 投影三角形を退化とみなす YZ 投影面積の二乗しきい値（cm^4）。 */
	constexpr double RoutePlaneProjMinAreaSq = 1.0e-4;

	/**
	 * @brief 1 軸あたりの線数上限から最小ステップを求め、基礎ステップ（100cm）の
	 *        整数倍へ切り上げて返す。小さい範囲では基礎ステップの規則的な間隔を
	 *        そのまま保ち、広い範囲では線数上限に収まるようステップが段階的に増える。
	 *        線数の判定に整数変換・浮動小数比較を挟まないため、LWC の大範囲でも
	 *        桁あふれの心配がない。
	 * @param InSpanCm グリッド範囲の 1 軸長（cm・0 以下は基礎ステップ）。
	 * @return グリッドステップ（cm・基礎ステップの整数倍）。
	 */
	double ComputeRoutePlaneGridStepCm(double InSpanCm)
	{
		if (InSpanCm <= 0.0)
		{
			return RoutePlaneGridBaseStepCm;
		}
		// 上限線数で割った最小ステップを、基礎ステップの倍数へ切り上げる単純式
		const double MinStepCm = InSpanCm / static_cast<double>(RoutePlaneGridMaxLinesPerAxis);
		return FMath::CeilToDouble(MinStepCm / RoutePlaneGridBaseStepCm) * RoutePlaneGridBaseStepCm;
	}

	/**
	 * @brief すべてのレベルビューポートへ再描画を要求する。
	 *        路線平面のグリッド・投影ラインはパネル操作（ON/OFF・基準設定/解除）だけで
	 *        出現・消えるため、ビューポート操作を伴わない状態変更でも即時に描画へ反映させる。
	 */
	void InvalidateAllLevelViewports()
	{
		if (GEditor == nullptr)
		{
			return;
		}
		for (FLevelEditorViewportClient* ViewportClient : GEditor->GetLevelViewportClients())
		{
			if (ViewportClient != nullptr)
			{
				ViewportClient->Invalidate();
			}
		}
	}
	// 2026.12.04 李奕勋 end

	// 2026.12.05 李奕勋 start
	// 抓握平面（固定 X 平面）の検査用パラメータ
	/** @brief 平面のクエリに使う代表点（三角形の質心）の最大数。 */
	constexpr int32 GripPlaneCheckMaxSamples = 9;

	/** @brief 平面クエリのレイを平面から離して開始する距離（cm）。外側逆引きの既定値（ReverseProbeClearance）と同じ。 */
	constexpr double GripPlaneCheckClearanceCm = 100.0;

	/** @brief 平面クエリのレイが平面を越えて進む距離（cm）。 */
	constexpr double GripPlaneCheckPenetrationCm = 1.0;

	/** @brief 平面クエリ 1 本の最初の命中の分類。 */
	enum class ELeeGripPlaneHitKind : uint8
	{
		Miss,       //!< 無命中
		Self,       //!< 対象抓点自身の平面
		SamePlane,  //!< 同じ X の他の抓点の平面（選区の重なりは正常）
		OtherBlock, //!< 同じ X でも所属区块が異なる生成面（有效な目標区块の命中とは数えない）
		Other       //!< 平面ではないもの、または X の異なる面（未移行の旧岩面など）
	};

	// 2026.12.05 李奕勋 start
	//（区块比較と表示の追加のため旧実装を退避。元のコードは消さない）
	//ELeeGripPlaneHitKind ClassifyGripPlaneHit(const FHitResult& InHit, const UProceduralMeshComponent* InSelfPlane, const double InPlaneX)
	//{
	//	const UPrimitiveComponent* HitComp = InHit.GetComponent();
	//	if (!InHit.bBlockingHit || !HitComp)
	//	{
	//		return ELeeGripPlaneHitKind::Miss;
	//	}
	//	const UProceduralMeshComponent* HitProcMesh = Cast<UProceduralMeshComponent>(HitComp);
	//	if (!HitProcMesh || !HitProcMesh->ComponentTags.Contains(LeeClimbSurfaceBake::SurfaceTag))
	//	{
	//		return ELeeGripPlaneHitKind::Other;
	//	}
	//	if (FMath::Abs(InHit.ImpactPoint.X - InPlaneX) > LeeClimbSurfaceBake::PlaneXTolerance)
	//	{
	//		return ELeeGripPlaneHitKind::Other;
	//	}
	//	return (HitProcMesh == InSelfPlane) ? ELeeGripPlaneHitKind::Self : ELeeGripPlaneHitKind::SamePlane;
	//}
	//
	///** @brief 平面クエリの最初の命中を表示用の文字列へまとめる（分類・アクタ・コンポーネント・命中点 X）。 */
	//FString DescribeGripPlaneHit(const FHitResult& InHit, const ELeeGripPlaneHitKind InKind)
	//{
	//	switch (InKind)
	//	{
	//		case ELeeGripPlaneHitKind::Miss:
	//			return FString(TEXT("无命中"));
	//		case ELeeGripPlaneHitKind::Self:
	//			return FString(TEXT("自身平面"));
	//		case ELeeGripPlaneHitKind::SamePlane:
	//			return FString::Printf(TEXT("同平面其他抓点 %s / %s"),
	//				InHit.GetActor() ? *InHit.GetActor()->GetActorLabel() : TEXT("?"),
	//				InHit.GetComponent() ? *InHit.GetComponent()->GetName() : TEXT("?"));
	//		default:
	//			return FString::Printf(TEXT("%s / %s（命中点 X = %.2f）"),
	//				InHit.GetActor() ? *InHit.GetActor()->GetActorLabel() : TEXT("?"),
	//				InHit.GetComponent() ? *InHit.GetComponent()->GetName() : TEXT("?"),
	//				InHit.ImpactPoint.X);
	//	}
	//}
	// 2026.12.05 李奕勋 end

	/**
	 * @brief 平面クエリの最初の命中を分類する。
	 *        X 一致（bOnTargetX）を先に計算して使い回す。自身の面は X が一致するときだけ Self。
	 *        投影済み平面（PlaneTag 付き）の他抓点面は、所属区块（ReadHoldBlockId）が
	 *        目標と異なれば X の一致に関係なく OtherBlock（別区块への先当たりを誤統計しない）。
	 *        同じ区块または PlaneTag 無しの面は従来どおり X の一致で SamePlane／Other を分ける。
	 * @param InHit クエリ結果。
	 * @param InSelfPlane 対象抓点自身の平面コンポーネント（無ければ nullptr）。
	 * @param InPlaneX 対象抓点の平面 X（cm）。
	 * @param InTargetBlockId 対象抓点の所属区块（空＝既定／無タグ）。
	 * @return 命中の分類。
	 */
	ELeeGripPlaneHitKind ClassifyGripPlaneHit(const FHitResult& InHit, const UProceduralMeshComponent* InSelfPlane, const double InPlaneX, const TOptional<FGuid>& InTargetBlockId)
	{
		const UPrimitiveComponent* HitComp = InHit.GetComponent();
		if (!InHit.bBlockingHit || !HitComp)
		{
			return ELeeGripPlaneHitKind::Miss;
		}
		const UProceduralMeshComponent* HitProcMesh = Cast<UProceduralMeshComponent>(HitComp);
		if (!HitProcMesh || !HitProcMesh->ComponentTags.Contains(LeeClimbSurfaceBake::SurfaceTag))
		{
			return ELeeGripPlaneHitKind::Other;
		}

		// 2026.12.05 李奕勋 start
		// X 一致判定を先に計算する（自身・同区块・旧面の判定に共通して使う）
		const bool bOnTargetX = FMath::Abs(InHit.ImpactPoint.X - InPlaneX) <= LeeClimbSurfaceBake::PlaneXTolerance;

		// 自身の面：X が一致するときだけ Self（ズレていれば Other として統計に載せる）
		if (HitProcMesh == InSelfPlane)
		{
			return bOnTargetX ? ELeeGripPlaneHitKind::Self : ELeeGripPlaneHitKind::Other;
		}

		if (HitProcMesh->ComponentTags.Contains(LeeClimbSurfaceBake::PlaneTag))
		{
			// 投影済み面：所属区块が違えば X に関係なく OtherBlock（別区块への先当たりを見逃さない）
			const AActor* HitOwner = HitProcMesh->GetOwner();
			const TOptional<FGuid> HitBlockId = HitOwner ? LeeClimbSurfaceBake::ReadHoldBlockId(HitOwner) : TOptional<FGuid>();
			const bool bSameBlock = (HitBlockId.IsSet() == InTargetBlockId.IsSet())
				&& (!HitBlockId.IsSet() || HitBlockId.GetValue() == InTargetBlockId.GetValue());
			if (!bSameBlock)
			{
				return ELeeGripPlaneHitKind::OtherBlock;
			}
		}
		// 同じ区块（または PlaneTag 無しの旧面）：X の一致で SamePlane／Other を分ける
		return bOnTargetX ? ELeeGripPlaneHitKind::SamePlane : ELeeGripPlaneHitKind::Other;
		// 2026.12.05 李奕勋 end
	}

	/**
	 * @brief 平面クエリの最初の命中を表示用の文字列へまとめる（分類・アクタ・コンポーネント・区块・命中点 X）。
	 *        区块名は同じレベルのマーカー（FindGripBlockMarker）で検証し、
	 *        見つからなければ「失效」、タグ無しなら「默认」と表示する。
	 * @param InHit クエリ結果。
	 * @param InKind 命中の分類。
	 * @param InLevel 検証に使うレベル（無ければ nullptr）。
	 * @return 表示用の文章。
	 */
	FString DescribeGripPlaneHit(const FHitResult& InHit, const ELeeGripPlaneHitKind InKind, ULevel* InLevel)
	{
		switch (InKind)
		{
			case ELeeGripPlaneHitKind::Miss:
				return FString(TEXT("无命中"));
			case ELeeGripPlaneHitKind::Self:
				return FString(TEXT("自身平面"));
			case ELeeGripPlaneHitKind::SamePlane:
				return FString::Printf(TEXT("同平面其他抓点 %s / %s"),
					InHit.GetActor() ? *InHit.GetActor()->GetActorLabel() : TEXT("?"),
					InHit.GetComponent() ? *InHit.GetComponent()->GetName() : TEXT("?"));
			default:
			{
				// 命中した抓点の所属区块を実名で出す（別区块・失效・既定の区別が分かるように）
				const AActor* HitActor = InHit.GetActor();
				const TOptional<FGuid> HitBlockId = HitActor ? LeeClimbSurfaceBake::ReadHoldBlockId(HitActor) : TOptional<FGuid>();
				// 2026.12.10 Lee start
				// 共通ヘルパー FormatGripBlockLabel へ集約する。元のコードは消さない
				//FString BlockText;
				//if (!HitBlockId.IsSet())
				//{
				//	BlockText = TEXT("默认");
				//}
				//else if (InLevel)
				//{
				//	const ATargetPoint* Marker = LeeClimbSurfaceBake::FindGripBlockMarker(InLevel, HitBlockId.GetValue());
				//	BlockText = Marker
				//		? Marker->GetActorLabel()
				//		: FString::Printf(TEXT("区块 %s（失效）"), *HitBlockId->ToString());
				//}
				//else
				//{
				//	BlockText = FString::Printf(TEXT("区块 %s"), *HitBlockId->ToString());
				//}
				const FString BlockText = FormatGripBlockLabel(InLevel, HitBlockId);
				// 2026.12.10 Lee end
				return FString::Printf(TEXT("%s / %s（区块：%s，命中点 X = %.2f）"),
					HitActor ? *HitActor->GetActorLabel() : TEXT("?"),
					InHit.GetComponent() ? *InHit.GetComponent()->GetName() : TEXT("?"),
					*BlockText,
					InHit.ImpactPoint.X);
			}
		}
	}

	/// @param InPropertyName 変更されたプロパティ名。
	/// @return 相対位置、回転、スケールのいずれかなら true。
	/** @brief 原生ツールの移動として扱う変換プロパティ名（ルート盒体・生成面の相対変換）。 */
	bool IsTransformPropertyName(const FName InPropertyName)
	{
		return InPropertyName == USceneComponent::GetRelativeLocationPropertyName()
			|| InPropertyName == USceneComponent::GetRelativeRotationPropertyName()
			|| InPropertyName == USceneComponent::GetRelativeScale3DPropertyName();
	}

	/**
	 * @brief 抓握平面の移行・再烘焙の集計から表示用の文章を作る。
	 *        bPlaneXResolved は既定区块の深度だけを表す。既定が未確定でも明示区块の処理が
	 *        成立していれば「源几何なし」ではなく、区块単位の処理である旨を正しく出す。
	 *        逐点の結果は LogGripPlaneMigrateItems がログへ出す。
	 * @param InTitle 行の先頭に付ける見出し（抓握平面迁移 / 抓握平面重烘焙）。
	 * @param InResult CommitLevelPlan の集計。
	 * @param InUpToDateCount 変更不要と判断した抓点数。
	 * @return パネル・ログ表示用の文章。
	 */
	FString BuildGripPlaneMigrateSummary(const TCHAR* InTitle, const LeeMapEditor::FLeeGripPlaneMigrateResult& InResult, const int32 InUpToDateCount)
	{
		FString Summary;
		if (InResult.bPlaneXResolved)
		{
			// 2026.12.05 李奕勋 start
			// 平面 X は既定区块の深度であることを文言に明記する
			//Summary += FString::Printf(TEXT("%s：平面 X = %.2f cm（%s）\n"), InTitle, InResult.PlaneX, *InResult.PlaneSource);
			Summary += FString::Printf(TEXT("%s：默认区块深度 X = %.2f cm（%s）\n"), InTitle, InResult.PlaneX, *InResult.PlaneSource);
			// 2026.12.05 李奕勋 end
		}
		else
		{
			// 2026.12.05 李奕勋 start
			// 既定が未確定でも明示区块の書き込みが成立していれば、エラーではなく区块単位の処理として報告する
			//Summary += FString::Printf(TEXT("%s：无法确定平面 X（关卡内没有可用的抓点源几何）\n"), InTitle);
			Summary += (InResult.ChangedCount > 0)
				? FString::Printf(TEXT("%s：按所属区块处理，默认区块深度尚未建立\n"), InTitle)
				: FString::Printf(TEXT("%s：无法确定平面 X（关卡内没有可用的抓点源几何）\n"), InTitle);
			// 2026.12.05 李奕勋 end
		}
		Summary += FString::Printf(TEXT("变更 %d，已是最新 %d，失败 %d；关卡未自动保存，请确认后手动保存"),
			InResult.ChangedCount, InUpToDateCount, InResult.FailedCount);
		return Summary;
	}

	/// @param InResult ログに出力する移行結果。
	/** @brief 抓握平面の移行・再烘焙の逐点結果をログへ出す（成立は Log、拒否・失敗は Warning）。 */
	void LogGripPlaneMigrateItems(const LeeMapEditor::FLeeGripPlaneMigrateResult& InResult)
	{
		for (const LeeMapEditor::FLeeGripPlaneMigrateItem& Item : InResult.Items)
		{
			const FString DisplayName = Item.Label.IsEmpty() ? FString(TEXT("（已失效的抓点）")) : Item.Label;
			if (Item.bOk)
			{
				UE_LOG(LogLeeSplitClimbMapEditor, Log, TEXT("[GripPlane] %s：%s"), *DisplayName, *Item.Message);
			}
			else
			{
				UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("[GripPlane] %s（拒绝 / 失败，保持不变）：%s"), *DisplayName, *Item.Message);
			}
		}
	}
	// 2026.12.05 李奕勋 end
}

/** @brief マップ変更、試遊、プロパティ編集を監視するデリゲートを登録する。 */
FLeeMapEditorTool::FLeeMapEditorTool()
	: FGCObject()
	, TSharedFromThis<FLeeMapEditorTool>()
{
	// 切図・PIE の開始/終了で古い参照を破棄する（レベルをまたぐぶら下がりポインタ防止）
	MapChangeHandle = FEditorDelegates::MapChange.AddRaw(this, &FLeeMapEditorTool::HandleMapChanged);
	PreBeginPIEHandle = FEditorDelegates::PreBeginPIE.AddRaw(this, &FLeeMapEditorTool::HandlePreBeginPIE);
	PrePIEEndedHandle = FEditorDelegates::PrePIEEnded.AddRaw(this, &FLeeMapEditorTool::HandlePrePIEEnded);
	// 2026.12.05 李奕勋 start
	// レベルを開いたときに抓握平面へ自動移行する。また原生ツールで抓点や岩体を動かしたときは
	// 絶対変換の平面が旧位置へ残らないよう、変換プロパティの変更を受けて再烘焙する
	MapOpenedHandle = FEditorDelegates::OnMapOpened.AddRaw(this, &FLeeMapEditorTool::HandleMapOpened);
	ObjectPropertyChangedHandle = FCoreUObjectDelegates::OnObjectPropertyChanged.AddRaw(
		this, &FLeeMapEditorTool::HandleObjectPropertyChanged);
	// 2026.12.05 李奕勋 end
}

/** @brief 登録時のハンドルを使い、ツール破棄後のコールバックを防ぐ。 */
FLeeMapEditorTool::~FLeeMapEditorTool()
{
	FEditorDelegates::MapChange.Remove(MapChangeHandle);
	FEditorDelegates::PreBeginPIE.Remove(PreBeginPIEHandle);
	FEditorDelegates::PrePIEEnded.Remove(PrePIEEndedHandle);
	// 2026.12.05 李奕勋 start
	FEditorDelegates::OnMapOpened.Remove(MapOpenedHandle);
	FCoreUObjectDelegates::OnObjectPropertyChanged.Remove(ObjectPropertyChangedHandle);
	// 2026.12.05 李奕勋 end
}

/** @brief マップ変更時に以前のワールドに属する参照を無効にする。 */
void FLeeMapEditorTool::HandleMapChanged(uint32 InFlags)
{
	InvalidateWorldReferences();
}

/** @brief 再入を防ぎながら試遊前に登攀面を確認し、編集時の参照を外す。 */
void FLeeMapEditorTool::HandlePreBeginPIE(bool bInIsSimulating)
{
	// 2026.12.05 李奕勋 start
	// PIE のワールドは編集ワールドの複製なので、始まる前に編集ワールドの抓点を抓握平面へ揃えておく。
	// この時点では PIE ワールドはまだ無く、書き込み先は編集ワールドだけです
	if (!bGripPlaneUpdating)
	{
		TGuardValue<bool> UpdatingGuard(bGripPlaneUpdating, true);
		FString Summary;
		EnsureLevelGripPlaneCore(Summary);
	}
	// 2026.12.05 李奕勋 end
	InvalidateWorldReferences();
}

/** @brief 試遊終了前に一時的なワールド参照を破棄する。 */
void FLeeMapEditorTool::HandlePrePIEEnded(bool bInIsSimulating)
{
	InvalidateWorldReferences();
}

/** @brief プレビューとレベル内の対象に依存する状態をまとめて解除する。 */
void FLeeMapEditorTool::InvalidateWorldReferences()
{
	CancelPreview();
	// 2026.12.10 Lee start
	CancelGripBlockSizePreview();
	LastActionResult.Reset();
	LastGripBlockFeedback.Reset();
	// 2026.12.10 Lee end
	SpecifiedRefs.Reset();
	AttachOverride = nullptr;
	LastCheck = LeeMapEditor::FLeeCheckResult();
	// 2026.12.01 李奕勋 start
	// 2026.12.05 李奕勋 start
	// 基準設定は廃止した（平面 X は毎回レベルから解決するため、切図・PIE で解除するものが無い）。元のコードは消さない
	//ClearRoutePlaneBase();
	// 2026.12.05 李奕勋 end
	// 2026.12.01 李奕勋 end
	NotifyChanged();
}

/** @brief ホールドのブループリントと装飾メッシュが使用中に回収されないよう登録する。 */
void FLeeMapEditorTool::AddReferencedObjects(FReferenceCollector& Collector)
{
	Collector.AddReferencedObject(HoldBlueprint);
	// 2026.12.10 Lee start
	// 普通岩体配置モード廃止に伴い RockMesh を外す。元のコードは消さない
	//Collector.AddReferencedObject(RockMesh);
	// 2026.12.10 Lee end
	// 2026.12.05 李奕勋 start
	Collector.AddReferencedObject(DecorationMesh);
	// 2026.12.05 李奕勋 end
}

/** @brief モード開始を記録してパネル表示を同期する。 */
void FLeeMapEditorTool::OnModeEntered()
{
	bModeActive = true;
	// 2026.12.05 李奕勋 start
	// ツールに入った時点で、レベルの抓点がみんな抓握平面（固定 X）を持つようにする。
	// 済みのレベルでは何も変更しない
	EnsureLevelGripPlane();
	// 2026.12.05 李奕勋 end
	NotifyChanged();
}

/** @brief モードを抜ける時に未確定の操作を終了する。 */
void FLeeMapEditorTool::OnModeExited()
{
	bModeActive = false;
	bDragging = false;
	PickMode = LeeMapEditor::ELeePickMode::None;
	CancelPreview();
	NotifyChanged();
}

/** @brief エディタの配置モードを有効または無効にする。 */
void FLeeMapEditorTool::SetArmed(bool bArmed)
{
	if (bArmed)
	{
		GLevelEditorModeTools().ActivateMode(LeeMapEditor::ModeID);
	}
	else
	{
		GLevelEditorModeTools().DeactivateMode(LeeMapEditor::ModeID);
	}
}

/** @brief 配置候補、ドラッグ、対象選択のいずれかが入力を占有しているか調べる。 */
bool FLeeMapEditorTool::IsEngaged() const
{
	return bModeActive && (bPreviewActive || bDragging || PickMode != LeeMapEditor::ELeePickMode::None);
}

/** @brief 配置種別が変わったら以前の候補を取り消して通知する。 */
void FLeeMapEditorTool::SetPlacementKind(LeeMapEditor::ELeePlacementKind InKind)
{
	if (PlacementKind == InKind)
	{
		return;
	}
	PlacementKind = InKind;
	// 2026.12.05 李奕勋 start
	LastNoticeMessage.Reset();
	// 2026.12.05 李奕勋 end
	CancelPreview();
	NotifyChanged();
}

/** @brief 寸法を維持して強度だけを変更し、以前の検査結果を無効にする。 */
void FLeeMapEditorTool::SetHoldType(LeeMapEditor::ELeeHoldType InType)
{
	// 強弱切替時も現在の寸法は保持する（既定寸法への復帰は RestorePresetSize で行う）
	HoldType = InType;
	LastCheck.bRan = false;
	NotifyChanged();
}

/** @brief 強度に対応する全寸法をプリセットから復元する。 */
void FLeeMapEditorTool::RestorePresetSize()
{
	Size = (HoldType == LeeMapEditor::ELeeHoldType::Strong)
		? LeeMapEditor::StrongPresetSize
		: LeeMapEditor::WeakPresetSize;
	NotifyChanged();
}

/** @brief 接線方向に移動する時の刻み幅を更新する。 */
void FLeeMapEditorTool::SetStepCm(double InStep)
{
	StepCm = FMath::Clamp(InStep, 0.1, 100.0);
	NotifyChanged();
}

/** @brief 横方向の接線オフセットを変更し、面への投影を再確認する。 */
void FLeeMapEditorTool::SetOffsetU(double InValue)
{
	OffsetU = InValue;
	ValidatePreviewAfterParameterChange();
}

/** @brief 縦方向の接線オフセットを変更し、面への投影を再確認する。 */
void FLeeMapEditorTool::SetOffsetV(double InValue)
{
	OffsetV = InValue;
	ValidatePreviewAfterParameterChange();
}

/** @brief 接線上の仮位置から岩面を探索して実際の接触点を求める。 */
bool FLeeMapEditorTool::ProjectSurfacePoint(const FVector& InTangentPoint, FVector& OutPoint)
{
	UWorld* World = GetWorldSafe();
	if (!World || !Anchor.bValid || !Anchor.Component.IsValid())
	{
		return false;
	}

	// 接線移動後の点を少し面の外へ持ち上げ、-法線方向へ同一コンポーネントに再投影する
	UPrimitiveComponent* AnchorComp = Anchor.Component.Get();
	const FVector Lifted = InTangentPoint + Anchor.Normal * 5.0;
	const FVector LiftUp = Anchor.Normal * FMath::Max(GetFocusSize().Y * 0.5, 50.0);

	FCollisionQueryParams Params = MakeTraceParams(/*bTraceComplex*/ true);
	if (AActor* EditActor = EditTarget.Get())
	{
		Params.AddIgnoredActor(EditActor);
	}
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	FHitResult Hit;
	if (!World->LineTraceSingleByObjectType(Hit, Lifted + LiftUp, Lifted - LiftUp * 2.0, ObjectParams, Params))
	{
		return false;
	}
	if (Hit.Component != AnchorComp)
	{
		// 範囲外（同一コンポーネント外へ滑り落ちた）：保持する
		return false;
	}
	OutPoint = Hit.ImpactPoint;
	return true;
}

/** @brief 面を外れた時は最後に投影できた接線オフセットへ戻す。 */
void FLeeMapEditorTool::ValidatePreviewAfterParameterChange()
{
	LastCheck.bRan = false;

	if (!bPreviewActive)
	{
		NotifyChanged();
		return;
	}

	// 数値 UV オフセットは同一コンポーネント上への再レイ投影で検証し、範囲外なら直前の有効値へ戻す
	const double AngleRad = FMath::DegreesToRadians(AngleDeg);
	const FVector AxisU2 = Anchor.AxisU * FMath::Cos(AngleRad) - Anchor.AxisV * FMath::Sin(AngleRad);
	const FVector AxisV2 = Anchor.AxisU * FMath::Sin(AngleRad) + Anchor.AxisV * FMath::Cos(AngleRad);
	const FVector TangentPoint = Anchor.Point + AxisU2 * OffsetU + AxisV2 * OffsetV;

	FVector ProjectedPoint;
	if (ProjectSurfacePoint(TangentPoint, ProjectedPoint))
	{
		ValidatedSurfacePoint = ProjectedPoint;
		/** @brief 次の移動で面から外れた場合に戻せるよう、投影に成功した位置だけを記録する。 */
		ValidOffsetU = OffsetU;
		ValidOffsetV = OffsetV;
	}
	else
	{
		// 範囲外：プレビューを保持し、数値を最後の有効値へ戻す
		OffsetU = ValidOffsetU;
		OffsetV = ValidOffsetV;
	}
	NotifyChanged();
}

/** @brief 法線回りの角度を正規化し、以前の検査結果を無効にする。 */
void FLeeMapEditorTool::SetAngleDeg(double InValue)
{
	AngleDeg = FMath::UnwindDegrees(InValue);
	LastCheck.bRan = false;
	NotifyChanged();
}

/** @brief 面からの離れ具合を法線方向の距離で調整する。 */
void FLeeMapEditorTool::SetOffsetN(double InValue)
{
	OffsetN = InValue;
	LastCheck.bRan = false;
	NotifyChanged();
}

/** @brief ホールドの全寸法をまとめて適用する。 */
void FLeeMapEditorTool::SetSize(const FVector& InSize)
{
	Size = FVector(
		FMath::Max(InSize.X, 1.0),
		FMath::Max(InSize.Y, 1.0),
		FMath::Max(InSize.Z, 1.0));
	LastCheck.bRan = false;
	NotifyChanged();
}

/** @brief 他の寸法を維持して局所 X 方向の幅を変える。 */
void FLeeMapEditorTool::SetSizeX(double InValue)
{
	FVector S = Size;
	S.X = FMath::Max(InValue, 1.0);
	SetSize(S);
}

/** @brief 他の寸法を維持して局所 Y 方向の厚みを変える。 */
void FLeeMapEditorTool::SetSizeY(double InValue)
{
	FVector S = Size;
	S.Y = FMath::Max(InValue, 1.0);
	SetSize(S);
}

/** @brief 他の寸法を維持して局所 Z 方向の高さを変える。 */
void FLeeMapEditorTool::SetSizeZ(double InValue)
{
	FVector S = Size;
	S.Z = FMath::Max(InValue, 1.0);
	SetSize(S);
}

/** @brief 初期の岩素材を表示分類とアセットパスの組で提供する。 */
const TArray<FLeeRockAssetEntry>& FLeeMapEditorTool::GetRockEntries()
{
	// 既存 LP_RocksandCliffs メッシュを実在アセット（ディスク確認済み）に対応付ける。
	static const TArray<FLeeRockAssetEntry> Entries = {
		{ NSLOCTEXT("SplitClimbMapEditor", "RockCategoryCliffWall", "崖壁"), TEXT("/Game/LP_RocksandCliffs/Meshes/sm_cliff_11.sm_cliff_11"), TEXT("sm_cliff_11"), false },
		{ NSLOCTEXT("SplitClimbMapEditor", "RockCategoryPlatform", "平台"), TEXT("/Game/LP_RocksandCliffs/Meshes/sm_rock_flat_01.sm_rock_flat_01"), TEXT("sm_rock_flat_01"), false },
		{ NSLOCTEXT("SplitClimbMapEditor", "RockCategorySmallRock", "小岩"), TEXT("/Game/LP_RocksandCliffs/Meshes/sm_rock_small_02.sm_rock_small_02"), TEXT("sm_rock_small_02"), false },
		{ NSLOCTEXT("SplitClimbMapEditor", "RockCategoryRockSlab", "岩板"), TEXT("/Game/LP_RocksandCliffs/Meshes/sm_rock_slab.sm_rock_slab"), TEXT("sm_rock_slab"), false }
	};
	return Entries;
}

// 2026.12.10 Lee start
/** @brief コンテンツブラウザの選択から装飾に使用できるメッシュを取得する。 */
bool FLeeMapEditorTool::TryGetSelectedContentBrowserStaticMesh(FAssetData& OutAsset)
{
	OutAsset = FAssetData();
	TArray<FAssetData> Assets;
	FModuleManager::LoadModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser"))
		.Get().GetSelectedAssets(Assets);
	if (Assets.Num() == 1 && Assets[0].AssetClassPath == UStaticMesh::StaticClass()->GetClassPathName())
	{
		OutAsset = Assets[0];
		return true;
	}
	return false;
}

// 主パネルの岩体配置モードおよび未使用パス指定 API を廃止。元のコードは消さない
//void FLeeMapEditorTool::SetRockMesh(const FLeeRockAssetEntry& Entry)
//{
//	UStaticMesh* LoadedMesh = LoadObject<UStaticMesh>(nullptr, *Entry.AssetPath);
//	RockMesh = LoadedMesh;
//
//	const TArray<FLeeRockAssetEntry>& Entries = GetRockEntries();
//	for (int32 Index = 0; Index < Entries.Num(); ++Index)
//	{
//		if (Entries[Index].AssetPath == Entry.AssetPath)
//		{
//			RockEntryIndex = Index;
//			break;
//		}
//	}
//	NotifyChanged();
//}
//
//UStaticMesh* FLeeMapEditorTool::GetRockMesh() const
//{
//	return RockMesh;
//}
// 2026.12.10 Lee end

// 2026.12.05 李奕勋 start
/** @brief 装飾のプレビューと配置に使うメッシュを切り替える。 */
void FLeeMapEditorTool::SetDecorationMesh(UStaticMesh* InMesh)
{
	DecorationMesh = InMesh;
	NotifyChanged();
}

// 2026.12.10 Lee start
// 呼び出し元がないため廃止。元のコードは消さない
//void FLeeMapEditorTool::SetDecorationMeshByPath(const FString& InAssetPath)
//{
//	if (InAssetPath.IsEmpty())
//	{
//		SetDecorationMesh(nullptr);
//		return;
//	}
//	UStaticMesh* LoadedMesh = LoadObject<UStaticMesh>(nullptr, *InAssetPath);
//	if (!LoadedMesh)
//	{
//		UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("SetDecorationMeshByPath failed to load: %s"), *InAssetPath);
//	}
//	SetDecorationMesh(LoadedMesh);
//}
// 2026.12.10 Lee end

/** @brief 共通のタグ判定で装飾アクタを識別する。 */
bool FLeeMapEditorTool::IsDecorationActor(const AActor* InActor)
{
	return LeeClimbSurfaceBake::IsDecorationActor(InActor);
}

/** @brief 所有アクタを含めて装飾用の部品か確認する。 */
bool FLeeMapEditorTool::IsDecorationComponent(const UPrimitiveComponent* InComponent)
{
	return LeeClimbSurfaceBake::IsDecorationComponent(InComponent);
}
// 2026.12.05 李奕勋 end

/** @brief クリックを配置状態に応じて消費し、標準選択との競合を避ける。 */
bool FLeeMapEditorTool::HandleViewportClick(FEditorViewportClient* InViewportClient, HHitProxy* InHitProxy, const FViewportClick& InClick)
{
	// 押下/解放の両方で HandleClick が呼ばれる 5.9 の二重派发に対し、
	// 実処理はすべて Mode::InputKey → ExecuteViewportPlacementRay 経由で行うため、
	// ここではモード有効時の当該交互を遮蔽するだけ（再度のレイ検出は行わない）。
	return bModeActive;
}

/** @brief マウス位置から対象を探し、選択モードに応じて参照先または配置候補を更新する。 */
bool FLeeMapEditorTool::ExecuteViewportPlacementRay(FEditorViewportClient* InViewportClient, FViewport* InViewport, int32 InMouseX, int32 InMouseY)
{
	if (!bModeActive || InViewportClient == nullptr || InViewport == nullptr)
	{
		return false;
	}

	const bool bPicking = (PickMode != LeeMapEditor::ELeePickMode::None);

	if (bPicking)
	{
		if (PickMode == LeeMapEditor::ELeePickMode::Rock)
		{
			// 貼り付け先岩体の明示指定：面トレース（SurfaceTrace）で岩面を拾う
			FHitResult SurfHit;
			const bool bHit = TraceFromScreen(InViewportClient, InViewport, InMouseX, InMouseY, /*bPickHolds*/ false, SurfHit);
			UPrimitiveComponent* HitComp = (bHit && SurfHit.Component.IsValid()) ? SurfHit.Component.Get() : nullptr;
			if (HitComp)
			{
				// 2026.12.05 李奕勋 start
				if (IsDecorationComponent(HitComp)
					|| !HitComp->IsCollisionEnabled()
					|| (HitComp->GetOwner() && !HitComp->GetOwner()->GetActorEnableCollision()))
				{
					LastNoticeMessage = TEXT("目标为装饰用模型或无碰撞，不可作为抓点贴附岩体");
					UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("PickMode::Rock rejected: %s"), *LastNoticeMessage);
					NotifyChanged();
					return true;
				}
				LastNoticeMessage.Reset();
				// 2026.12.05 李奕勋 end
				AttachOverride = HitComp;
				if (AActor* OwnerActor = HitComp->GetOwner())
				{
					GEditor->SelectActor(OwnerActor, true, true);
				}
				PickMode = LeeMapEditor::ELeePickMode::None;
				if (bPreviewActive)
				{
					LastCheck.bRan = false;
					RefreshMeasurements();
				}
			}
			NotifyChanged();
			return true;
		}

		// 抓点・参照の拾取：Climbable チャンネルでレイキャストし、真の抓点にフィルタする
		FHitResult PickHit;
		const bool bHit = TraceFromScreen(InViewportClient, InViewport, InMouseX, InMouseY, /*bPickHolds*/ true, PickHit);
		AActor* HitActor = bHit ? PickHit.GetActor() : nullptr;
		if (HitActor && IsHoldActor(HitActor))
		{
			// 2026.12.01 李奕勋 start
			// 2026.12.05 李奕勋 start
			// 路線抓握平面の基準元抓点の拾い分岐は廃止した。元のコードは消さない
			// 路線抓握平面の基準元抓点：既存の「編集 / 参照」分岐より先に処理する。
			// ここで早期 return しないと下の else（Reference 扱い）に誤落下する
			//if (PickMode == LeeMapEditor::ELeePickMode::RouteBase)
			//{
			//	SetRoutePlaneBaseFromHold(HitActor);
			//	PickMode = LeeMapEditor::ELeePickMode::None;
			//	NotifyChanged();
			//	return true;
			//}
			// 2026.12.05 李奕勋 end
			// 2026.12.01 李奕勋 end
			if (PickMode == LeeMapEditor::ELeePickMode::Hold)
			{
				StartEditHold(HitActor);
			}
			// 2026.12.10 Lee start
			// 参照抓点の指定はリスト行の「参照」チェックへ統一したため、Reference 拾取分岐は使用しない。元のコードは消さない
			//else // Reference
			//{
			//	SpecifiedRefs.AddUnique(HitActor);
			//	RefMode = LeeMapEditor::ELeeRefMode::Specified;
			//	RefreshMeasurements();
			//}
			// 2026.12.10 Lee end
			PickMode = LeeMapEditor::ELeePickMode::None;
		}
		NotifyChanged();
		return true;
	}

	// 配置フロー：左ボタン押下でプレビュー開始（既存プレビュー時は面の張り直し）
	FHitResult Hit;
	const bool bHit = TraceFromScreen(InViewportClient, InViewport, InMouseX, InMouseY, /*bPickHolds*/ false, Hit);
	if (bHit && Hit.Component.IsValid())
	{
		// 2026.12.05 李奕勋 start
		if (PlacementKind == LeeMapEditor::ELeePlacementKind::Hold && IsDecorationComponent(Hit.Component.Get()))
		{
			LastNoticeMessage = TEXT("目标为装饰用模型，不可布置抓点");
			NotifyChanged();
			return true;
		}
		// 2026.12.05 李奕勋 end
		// 明示指定した貼り付け先がある場合は、そのコンポーネント以外の表面クリックを拒否する
		UPrimitiveComponent* AttachTarget = AttachOverride.IsValid() ? AttachOverride.Get() : nullptr;
		if (!AttachTarget || Hit.Component.Get() == AttachTarget)
		{
			BeginPreviewFromHit(Hit);
			bDragging = true;
		}
		// 2026.12.10 Lee start
		else
		{
			// 無言で無視せず、貼り付けロック中であることを状態欄へ明示する
			LastNoticeMessage = TEXT("当前已锁定贴附岩体，请点击已锁定的岩体表面，或先点「清除贴附锁定」");
		}
		// 2026.12.10 Lee end
	}
	// 空振り・拒否の場合は既存プレビューを保持する（端部で最後の有効プレビューを維持）
	NotifyChanged();
	return true;
}

/** @brief 左ボタンを離した時に配置ドラッグを終了する。 */
bool FLeeMapEditorTool::HandleMouseButtonRelease(FKey InKey)
{
	if (InKey == EKeys::LeftMouseButton && bDragging)
	{
		bDragging = false;
		return true;
	}
	return false;
}

/** @brief ブロック調整を優先し、次に通常のプレビューや選択操作を取り消す。 */
bool FLeeMapEditorTool::HandleEscape()
{
	// 2026.12.10 Lee start
	if (bDraggingGripBlockViewport || PreviewGripBlockBounds.IsSet() || PreviewGripBlockPlaneX.IsSet())
	{
		CancelGripBlockSizePreview();
		return true;
	}
	// 2026.12.10 Lee end
	if (bPreviewActive || bDragging || PickMode != LeeMapEditor::ELeePickMode::None)
	{
		CancelPreview();
		return true;
	}
	return false;
}

/** @brief ドラッグ中のマウス位置に合わせて貼り付け候補を更新する。 */
bool FLeeMapEditorTool::HandleCapturedMouseMove(FEditorViewportClient* InViewportClient, FViewport* InViewport, int32 InMouseX, int32 InMouseY)
{
	if (!bModeActive || !bDragging || !bPreviewActive)
	{
		return false;
	}

	// 2026.11.25 Lee start
	// 抓点モード時のみ：命中してアンカーを更新した後に合否を比較し、変化した時だけパネルへ通知する
	// （毎フレームのブロードキャスト回避。岩体モードでは比較も通知も行わない）
	// 2026.11.27 李奕勋 start
	/**
	 * @brief 朝向ロック撤回に伴い、ドラッグ中の主攀爬面チェック合否の比較と通知を止めた。
	 *        元のコードは消さない。
	 */
	//const bool bHoldPlacement = (PlacementKind == LeeMapEditor::ELeePlacementKind::Hold);
	//bool bFaceCheckPassedBefore = false;
	//if (bHoldPlacement)
	//{
	//	bFaceCheckPassedBefore = IsMainFaceWithinTolerance(Anchor.Normal);
	//}
	// 2026.11.27 李奕勋 end
	// 2026.11.25 Lee end
	FHitResult Hit;
	if (TraceFromScreen(InViewportClient, InViewport, InMouseX, InMouseY, /*bPickHolds*/ false, Hit)
		&& Hit.Component == Anchor.Component)
	{
		// 同一コンポーネント上のみ追従する。面法線はヒットごとに更新する
		Anchor.Point = Hit.ImpactPoint;
		Anchor.Normal = Hit.ImpactNormal.GetSafeNormal();
		// 2026.11.27 李奕勋 start
		// ドラッグ再貼り付け：現在の配置種別を渡し、抓点モードでは近水平面でも右手系の面内基底を使う
		//Anchor.RecomputeAxes();←元のコードは消さない
		Anchor.RecomputeAxes(PlacementKind == LeeMapEditor::ELeePlacementKind::Hold);
		// 2026.11.27 李奕勋 end
		LastCheck.bRan = false;
		RefreshMeasurements();
		// 2026.11.25 Lee start
		// 2026.11.27 李奕勋 start
		// ドラッグ中の合否比較による通知は撤回。元のコードは消さない
		//if (bHoldPlacement && IsMainFaceWithinTolerance(Anchor.Normal) != bFaceCheckPassedBefore)
		//{
		//	NotifyChanged();
		//}
		// 2026.11.27 李奕勋 end
		// 2026.11.25 Lee end
	}
	// 空振り・別コンポーネントの場合は最後の有効なプレビューを保持する
	return true;
}

/** @brief 現在の基準点に対する測定値を再計算する。 */
void FLeeMapEditorTool::Tick()
{
	RefreshMeasurements();
}

/** @brief 適用時と同じ姿勢で配置候補と補助図形を描く。 */
void FLeeMapEditorTool::Render(const FSceneView* InView, FPrimitiveDrawInterface* PDI)
{
	if (PDI == nullptr)
	{
		return;
	}

	// 2026.12.04 李奕勋 start
	// 2026.12.05 李奕勋 start
	// 抓握平面（レベル共通の固定 X 平面）のプレビュー（青グリッド＋外枠＋烘焙面の実頂点ライン）。
	// 基準設定は不要になった（平面 X はレベルから解決する）。描く位置は実頂点のまま。元のコードは消さない
	// 路線抓握平面エディタプレビュー（青グリッド＋外枠＋投影ライン）：
	// プレビューの有無に依らず表示するため、下記の ComputePreviewTransform 早退より先に描く。
	// アクティブなプレビュー時の既存 ΔX 偏差線は後段の従来描画にそのまま任せる
	//RenderRoutePlanePreview(PDI);
	/** @brief 平面は描画専用モードが描くため、配置モードでは重ねて描かない。 */
	// 2026.12.05 李奕勋 end
	// 2026.12.04 李奕勋 end

	FTransform PreviewTransform;
	if (!ComputePreviewTransform(PreviewTransform))
	{
		return;
	}

	const FQuat Rotation = PreviewTransform.GetRotation();
	const FVector Center = PreviewTransform.GetTranslation();
	const FVector AxisX = Rotation.GetAxisX();
	const FVector AxisY = Rotation.GetAxisY();
	const FVector AxisZ = Rotation.GetAxisZ();
	const FVector HalfExtent = GetFocusSize() * 0.5;

	// 盒体プレビュー（前面表示）
	// 2026.12.05 李奕勋 start
	// 2026.12.10 Lee start
	// 普通岩体配置モードの廃止に伴い Decoration と Hold のみ色分けする。元のコードは消さない
	//const FLinearColor BoxColor = (PlacementKind == LeeMapEditor::ELeePlacementKind::Rock)
	//	? FLinearColor(0.30f, 1.0f, 0.40f)
	//	: ((PlacementKind == LeeMapEditor::ELeePlacementKind::Decoration)
	//		? FLinearColor(0.85f, 0.35f, 1.0f)
	//		: ((HoldType == LeeMapEditor::ELeeHoldType::Strong)
	//			? FLinearColor(1.0f, 0.80f, 0.10f)
	//			: FLinearColor(0.20f, 0.65f, 1.0f)));
	const FLinearColor BoxColor = (PlacementKind == LeeMapEditor::ELeePlacementKind::Decoration)
		? FLinearColor(0.85f, 0.35f, 1.0f)
		: ((HoldType == LeeMapEditor::ELeeHoldType::Strong)
			? FLinearColor(1.0f, 0.80f, 0.10f)
			: FLinearColor(0.20f, 0.65f, 1.0f));
	// 2026.12.10 Lee end
	// 2026.12.05 李奕勋 end
	DrawOrientedWireBox(PDI, Center, AxisX, AxisY, AxisZ, HalfExtent, BoxColor, SDPG_Foreground, 2.0f);

	// 面法線矢印
	if (Anchor.bValid)
	{
		const double ArrowLength = FMath::Max(HalfExtent.Y + 40.0, 60.0);
		const FMatrix ArrowToWorld(AxisY, Anchor.AxisU, -Anchor.AxisV, Anchor.Point);
		DrawDirectionalArrow(PDI, ArrowToWorld, FLinearColor(1.0f, 0.4f, 0.1f), static_cast<float>(ArrowLength), 8.0f, SDPG_Foreground, 1.5f);
		PDI->DrawPoint(Anchor.Point, FLinearColor::White, 8.0f, SDPG_Foreground);
	}

	// 2026.12.01 李奕勋 start
	// 2026.12.05 李奕勋 start
	// 路線抓握平面モード（盒体の外正面を基準 X へ揃える）は廃止した。
	// 抓点盒体は従来どおり岩面選区へ貼り付くため、目標点と基準正面を結ぶ偏差線は使わない。元のコードは消さない
	// 路線抓握平面モード：共通計算の目標点（岩面選点・UV投影済み）と基準正面（外面中心＝基準 X）を結ぶ
	// 2 点の偏差線。白＝目標点、シアン＝基準正面点。線は世界 X 方向、単位 cm
	//LeeMapEditor::FLeeRoutePlaneBasis RouteBasis;
	//if (ComputeRoutePlaneBasis(RouteBasis))
	//{
	//	const FLinearColor RoutePlaneColor(0.15f, 1.0f, 0.90f);
	//	DrawDashedLine(PDI, RouteBasis.TargetPoint, RouteBasis.FaceCenter, RoutePlaneColor, 6.0f, SDPG_Foreground);
	//	PDI->DrawPoint(RouteBasis.TargetPoint, FLinearColor::White, 6.0f, SDPG_Foreground);
	//	PDI->DrawPoint(RouteBasis.FaceCenter, RoutePlaneColor, 6.0f, SDPG_Foreground);
	//}
	// 2026.12.05 李奕勋 end
	// 2026.12.01 李奕勋 end

	// 編集対象の元姿勢ゴースト
	if (EditTarget.IsValid())
	{
		const FTransform OriginalTransform = EditTargetOriginalTransform;
		const FQuat OrigRot = OriginalTransform.GetRotation();
		DrawOrientedWireBox(PDI, OriginalTransform.GetTranslation(),
			OrigRot.GetAxisX(), OrigRot.GetAxisY(), OrigRot.GetAxisZ(),
			GetFocusSize() * 0.5, FLinearColor(0.6f, 0.6f, 0.6f, 0.4f), SDPG_World, 1.0f, 1.0f);
	}

	// 貼り付け先コンポーネントの境界
	if (Anchor.Component.IsValid())
	{
		UPrimitiveComponent* AnchorComp = Anchor.Component.Get();
		DrawWireBox(PDI, AnchorComp->Bounds.GetBox(), FLinearColor(0.15f, 0.55f, 1.0f, 0.5f), SDPG_World, 1.0f, 0.5f);
	}

	// 測量線
	for (const LeeMapEditor::FLeeMeasureEntry& Entry : Measurements)
	{
		AActor* Target = Entry.Target.Get();
		if (!Target)
		{
			continue;
		}
		const FVector TargetCenter = Target->GetActorLocation();
		const FLinearColor LineColor = Entry.bSpecified ? FLinearColor(1.0f, 0.25f, 1.0f, 0.9f) : FLinearColor(1.0f, 0.40f, 0.40f, 0.9f);
		DrawDashedLine(PDI, Center, TargetCenter, LineColor, 10.0f, SDPG_Foreground);
		PDI->DrawPoint(TargetCenter, LineColor, 6.0f, SDPG_Foreground);
	}

	// 2026.12.05 李奕勋 start
	// 2026.12.10 Lee start
	// 装飾モデル配置では座標軸も表示する（普通岩体配置モードは廃止）。元のコードは消さない
	//if (PlacementKind == LeeMapEditor::ELeePlacementKind::Rock
	//	|| PlacementKind == LeeMapEditor::ELeePlacementKind::Decoration)
	if (PlacementKind == LeeMapEditor::ELeePlacementKind::Decoration)
	// 2026.12.10 Lee end
	// 2026.12.05 李奕勋 end
	{
		DrawCoordinateSystem(PDI, Center, PreviewTransform.Rotator(), 25.0f, SDPG_Foreground);
	}
}

/** @brief プレビューの測定情報を画面上に重ねる。 */
void FLeeMapEditorTool::DrawHUD(FEditorViewportClient* InViewportClient, FViewport* InViewport, const FSceneView* InView, FCanvas* Canvas)
{
	if (!bPreviewActive || InView == nullptr || Canvas == nullptr)
	{
		return;
	}

	FVector Center;
	if (!GetFocusCenter(Center))
	{
		return;
	}

	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9);
	const float DpiScale = FMath::Max(Canvas->GetDPIScale(), 1.0f);

	for (const LeeMapEditor::FLeeMeasureEntry& Entry : Measurements)
	{
		AActor* Target = Entry.Target.Get();
		if (!Target)
		{
			continue;
		}
		const FVector MidPoint = (Center + Target->GetActorLocation()) * 0.5;
		FVector2D Pixel;
		if (!InView->WorldToPixel(MidPoint, Pixel))
		{
			continue;
		}
		const FLinearColor TextColor = Entry.bSpecified ? FLinearColor(1.0f, 0.35f, 1.0f) : FLinearColor(1.0f, 0.45f, 0.45f);
		FCanvasTextItem TextItem(Pixel / DpiScale,
			FText::FromString(FString::Printf(TEXT("%.1f  ΔZ%+.1f"), Entry.Distance, Entry.DeltaZ)),
			Font, TextColor);
		TextItem.bCentreX = true;
		Canvas->DrawItem(TextItem);
	}

	// 2026.12.01 李奕勋 start
	// 2026.12.05 李奕勋 start
	// 路線抓握平面モードは廃止した。目標点（岩面選点・UV投影済み）の基準正面（基準 X）からの偏差 (ΔX) の表示は使わない。
	// 元のコードは消さない
	// 路線抓握平面モード：目標点（岩面選点・UV投影済み）の基準正面（基準 X）からの偏差を cm で表示する。
	// 符号は 選点 X − 基準正面 X。正＝岩面が +X 向きに深い（基準より +X 側）、負＝基準より -X 側
	//LeeMapEditor::FLeeRoutePlaneBasis RouteBasis;
	//if (ComputeRoutePlaneBasis(RouteBasis))
	//{
	//	const double DeviationX = RouteBasis.TargetPoint.X - RouteBasis.FaceCenter.X;
	//	const FVector LabelAnchor = (RouteBasis.TargetPoint + RouteBasis.FaceCenter) * 0.5;
	//	FVector2D Pixel;
	//	if (InView->WorldToPixel(LabelAnchor, Pixel))
	//	{
	//		FCanvasTextItem TextItem(Pixel / DpiScale,
	//			FText::FromString(FString::Printf(TEXT("ΔX%+.1fcm"), DeviationX)),
	//			Font, FLinearColor(0.15f, 1.0f, 0.90f));
	//		TextItem.bCentreX = true;
	//		Canvas->DrawItem(TextItem);
	//	}
	//}
	// 2026.12.05 李奕勋 end
	// 2026.12.01 李奕勋 end
}

/** @brief 次のクリックで選ぶ対象の種類を切り替える。 */
void FLeeMapEditorTool::SetPickMode(LeeMapEditor::ELeePickMode InMode)
{
	PickMode = InMode;
	NotifyChanged();
}

// 2026.12.01 李奕勋 start
// 2026.12.05 李奕勋 start
// ----------------------------------------------------------------------------
// 抓握平面（レベル共通の固定 X 平面）
// 路線抓握平面（基準を設定して盒体の外正面を揃える機能）は廃止し、以下の 4 関数は使わない。
// 旧コードはこのブロックの末尾にコメントで残す
// ----------------------------------------------------------------------------

/** @brief 登攀面の補助表示を切り替えてビューを再描画する。 */
void FLeeMapEditorTool::SetGripPlaneVisible(bool bInVisible)
{
	if (bGripPlaneVisible == bInVisible)
	{
		return;
	}
	bGripPlaneVisible = bInVisible;
	// グリッド・ラインはパネル操作だけで出現・消えるため、ビューポート操作なしでも再描画を要求する
	InvalidateAllLevelViewports();
	NotifyChanged();
}

// 2026.12.10 Lee start
// 呼び出し元がないため廃止。元のコードは消さない
//bool FLeeMapEditorTool::ResolveGripPlane(double& OutPlaneX, FString& OutSource) const
//{
//	OutPlaneX = 0.0;
//	OutSource.Reset();
//
//	UWorld* World = GetWorldSafe();
//	if (!World)
//	{
//		return false;
//	}
//
//	int32 StoredHoldCount = 0;
//	return LeeClimbSurfaceBake::ResolveLevelPlaneX(World, OutPlaneX, OutSource, StoredHoldCount);
//}
// 2026.12.10 Lee end

/** @brief テンプレート以外のマップを開いたらブロック選択を初期化して面を確認する。 */
void FLeeMapEditorTool::HandleMapOpened(const FString& InFilename, bool bInAsTemplate)
{
	// テンプレートとして開いたレベルは編集対象ではないので触らない
	if (bInAsTemplate)
	{
		return;
	}
	// この時点で GetCurrentLevel は新しく開いたレベルになっている
	// 2026.12.05 李奕勋 start
	// 切図後は選択中の区块を既定へ戻す（旧レベルのマーカー参照を引きずらない）
	ActiveGripBlockId = FGuid();
	// 2026.12.05 李奕勋 end
	EnsureLevelGripPlane();
}

/** @brief 変換操作による変更を検出し、自身の更新通知による再入を防ぐ。 */
void FLeeMapEditorTool::HandleObjectPropertyChanged(UObject* InObject, FPropertyChangedEvent& InEvent)
{
	// 自身の移行・再烘焙中に発生した変更は扱わない（再入防止）
	if (bGripPlaneUpdating || !InObject)
	{
		return;
	}

	// 編集ワールド以外（PIE ワールドなど）と、テンプレートは扱わない
	UWorld* World = GetWorldSafe();
	// 2026.12.05 李奕勋 start
	//AActor* ChangedActor = Cast<AActor>(InObject);
	AActor* ChangedActor = Cast<AActor>(InObject);
	if (USceneComponent* ChangedComponent = Cast<USceneComponent>(InObject))
	{
		AActor* ComponentOwner = ChangedComponent->GetOwner();
		if (ComponentOwner && ComponentOwner->GetRootComponent() == ChangedComponent)
		{
			ChangedActor = ComponentOwner;
		}
	}
	// 2026.12.05 李奕勋 end
	if (!World || !ChangedActor || ChangedActor->GetWorld() != World
		|| ChangedActor->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
	{
		return;
	}

	// 変換プロパティ（位置・回転・スケール）の変更だけを扱う
	const FProperty* ChangedProperty = InEvent.Property;
	if (!ChangedProperty || !IsTransformPropertyName(ChangedProperty->GetFName()))
	{
		return;
	}

	// 影響する抓点＝動かされたアクタ自身、またはそのアクタへ貼附している抓点（岩体を動かした場合）
	TArray<AActor*> TargetHolds;
	if (IsHoldActor(ChangedActor))
	{
		TargetHolds.Add(ChangedActor);
	}
	else
	{
		TArray<AActor*> AttachedActors;
		ChangedActor->GetAttachedActors(AttachedActors, /*bResetArray*/ true, /*bRecursivelyIncludeAttachedActors*/ true);
		for (AActor* AttachedActor : AttachedActors)
		{
			if (IsHoldActor(AttachedActor))
			{
				TargetHolds.AddUnique(AttachedActor);
			}
		}
	}
	if (TargetHolds.Num() == 0)
	{
		return;
	}

	TGuardValue<bool> UpdatingGuard(bGripPlaneUpdating, true);

	// まだ移行前の抓点が残っていれば、先にレベル単位で揃える（平面 X の決定と他の抓点の移行）
	FString MigrationSummary;
	EnsureLevelGripPlaneCore(MigrationSummary);

	// 絶対変換の平面は移動に追従しない。貼附先岩体を再クリップして、新しい選区の位置へ平面を作り直す。
	// 平面 X は保存済みの値を使うので、動かしても X は変わらない
	for (AActor* TargetHold : TargetHolds)
	{
		if (!IsValid(TargetHold))
		{
			continue;
		}
		FString RebakeMessage;
		if (LeeClimbSurfaceBake::BakeToLevelPlane(TargetHold, /*bPreferSavedGeometry*/ false, RebakeMessage))
		{
			UE_LOG(LogLeeSplitClimbMapEditor, Log, TEXT("[GripPlane] 原生移动后重烘焙 %s：%s"),
				*TargetHold->GetName(), *RebakeMessage);
		}
		else
		{
			UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("[GripPlane] 原生移动后重烘焙被拒绝 %s：%s"),
				*TargetHold->GetName(), *RebakeMessage);
		}
	}

	LastCheck.bRan = false;
	InvalidateAllLevelViewports();
	NotifyChanged();
}

/** @brief 読み取り専用の計画を作り、変更が必要な時だけ取り消し履歴を作成する。 */
bool FLeeMapEditorTool::EnsureLevelGripPlaneCore(FString& OutSummary)
{
	OutSummary.Reset();

	UWorld* World = GetWorldSafe();
	if (!World)
	{
		OutSummary = TEXT("没有可编辑的关卡");
		return false;
	}

	// 第 1 段階（読み取りのみ）：平面 X を決め、書き換えが必要な抓点とそのソースを集める
	LeeClimbSurfaceBake::FMigrationPlan Plan;
	if (!LeeClimbSurfaceBake::BuildLevelPlan(World, /*bForceRebakeAll*/ false, /*bPreferSavedGeometry*/ true, Plan))
	{
		OutSummary = TEXT("抓握平面迁移：编辑世界不可用");
		return false;
	}

	// 第 2 段階（書き込み）：変更が必要なときだけトランザクションを開く。
	// 済みのレベルでは何も Modify しないため、パッケージは汚れない
	LeeMapEditor::FLeeGripPlaneMigrateResult Result;
	if (Plan.NeedsChanges())
	{
		/** @brief 最新の面だけなら空の取り消し履歴を作らず、そのまま集計へ進む。 */
		FScopedTransaction Transaction(
			TEXT("SplitClimbMapEditor"),
			NSLOCTEXT("SplitClimbMapEditor", "GripPlaneMigrateTransaction", "SplitClimb 抓握平面 迁移"),
			/*InPrimaryObject*/ nullptr);
		LeeClimbSurfaceBake::CommitLevelPlan(Plan, Result);
	}
	else
	{
		// 2026.12.05 李奕勋 start
		// 2026.12.10 Lee start
		// 共通ヘルパー CollectKeepOnlyMigrateResult へ集約する。元のコードは消さない
		//bool bHasKeepItems = false;
		//for (const LeeClimbSurfaceBake::FHoldPlan& HoldPlan : Plan.Holds)
		//{
		//	if (HoldPlan.bKeepExistingCollision)
		//	{
		//		bHasKeepItems = true;
		//		break;
		//	}
		//}
		//if (bHasKeepItems)
		//{
		//	LeeClimbSurfaceBake::CommitLevelPlan(Plan, Result);
		//}
		CollectKeepOnlyMigrateResult(Plan, Result);
		// 2026.12.10 Lee end
		// 2026.12.05 李奕勋 end
	}
	LogGripPlaneMigrateItems(Result);

	OutSummary = BuildGripPlaneMigrateSummary(TEXT("抓握平面迁移"), Result, Plan.UpToDateCount);
	if (Result.ChangedCount > 0)
	{
		UE_LOG(LogLeeSplitClimbMapEditor, Log, TEXT("%s"), *OutSummary);
		LastCheck.bRan = false;
		InvalidateAllLevelViewports();
		NotifyChanged();
	}
	return Result.ChangedCount > 0;
}

/** @brief レベルの登攀面を確認し、必要な更新の結果をまとめる。 */
FString FLeeMapEditorTool::EnsureLevelGripPlane()
{
	if (bGripPlaneUpdating)
	{
		return FString();
	}
	TGuardValue<bool> UpdatingGuard(bGripPlaneUpdating, true);

	FString Summary;
	EnsureLevelGripPlaneCore(Summary);
	return Summary;
}

/** @brief 既存の面を含めて再計算を要求し、処理結果を集計する。 */
FString FLeeMapEditorTool::RebakeLevelGripPlane()
{
	UWorld* World = GetWorldSafe();
	if (!World)
	{
		return TEXT("没有可用的编辑世界，请在关卡编辑器中打开目标关卡后重试");
	}
	if (bGripPlaneUpdating)
	{
		return TEXT("抓握平面正在更新中，请稍后重试");
	}
	TGuardValue<bool> UpdatingGuard(bGripPlaneUpdating, true);

	// 全抓点を対象に、貼附先岩体の再クリップを優先して集める（読み取りのみ）
	LeeClimbSurfaceBake::FMigrationPlan Plan;
	if (!LeeClimbSurfaceBake::BuildLevelPlan(World, /*bForceRebakeAll*/ true, /*bPreferSavedGeometry*/ false, Plan))
	{
		return TEXT("抓握平面重烘焙：编辑世界不可用");
	}
	// レベルに抓点が無いときは「平面 X を決められない」と誤らないため、先に返す
	if (Plan.Holds.Num() == 0 && Plan.UpToDateCount == 0)
	{
		return TEXT("当前关卡没有抓点，无需烘焙");
	}

	LeeMapEditor::FLeeGripPlaneMigrateResult Result;
	if (Plan.NeedsChanges())
	{
		FScopedTransaction Transaction(
			TEXT("SplitClimbMapEditor"),
			NSLOCTEXT("SplitClimbMapEditor", "GripPlaneRebakeTransaction", "SplitClimb 抓握平面 重烘焙"),
			/*InPrimaryObject*/ nullptr);
		LeeClimbSurfaceBake::CommitLevelPlan(Plan, Result);
	}
	else
	{
		Result.bPlaneXResolved = Plan.bPlaneXResolved;
		Result.PlaneX = Plan.PlaneX;
		Result.PlaneSource = Plan.PlaneSource;
		// 2026.12.05 李奕勋 start
		// 2026.12.10 Lee start
		// 共通ヘルパー CollectKeepOnlyMigrateResult へ集約する。元のコードは消さない
		//bool bHasKeepItems = false;
		//for (const LeeClimbSurfaceBake::FHoldPlan& HoldPlan : Plan.Holds)
		//{
		//	if (HoldPlan.bKeepExistingCollision)
		//	{
		//		bHasKeepItems = true;
		//		break;
		//	}
		//}
		//if (bHasKeepItems)
		//{
		//	LeeClimbSurfaceBake::CommitLevelPlan(Plan, Result);
		//}
		CollectKeepOnlyMigrateResult(Plan, Result);
		// 2026.12.10 Lee end
		// 2026.12.05 李奕勋 end
	}
	LogGripPlaneMigrateItems(Result);

	const FString Summary = BuildGripPlaneMigrateSummary(TEXT("抓握平面重烘焙"), Result, Plan.UpToDateCount);
	UE_LOG(LogLeeSplitClimbMapEditor, Log, TEXT("%s"), *Summary);
	LastCheck.bRan = false;
	InvalidateAllLevelViewports();
	NotifyChanged();
	return Summary;
}
// 2026.12.05 李奕勋 end

// 2026.12.05 李奕勋 start
// 旧 SetRoutePlaneEnabled：路線抓握平面機能の ON/OFF。表示専用の SetGripPlaneVisible に置き換えた。元のコードは消さない
//void FLeeMapEditorTool::SetRoutePlaneEnabled(bool bInEnabled)
//{
//	if (bRoutePlaneEnabled == bInEnabled)
//	{
//		return;
//	}
//	bRoutePlaneEnabled = bInEnabled;
//	LastCheck.bRan = false;
//	// 2026.12.04 李奕勋 start
//	// グリッド・投影ラインはパネル操作だけで出現・消えるため、ビューポート操作なしでも再描画を要求する
//	InvalidateAllLevelViewports();
//	// 2026.12.04 李奕勋 end
//	NotifyChanged();
//}
// 2026.12.05 李奕勋 end

// 2026.12.05 李奕勋 start
// 旧 SetRoutePlaneBaseFromHold / ClearRoutePlaneBase：リストの「設基准」で抓点の外正面 X を基準にする処理。
// 廃止した（平面 X はレベル内の抓点に保存済みの値から自動で決まる）。元のコードは消さない
//void FLeeMapEditorTool::SetRoutePlaneBaseFromHold(AActor* InHoldActor)
//{
//	// 基準元は実際の抓点（BP_ClimbHold 生成クラス＋盒体ルート）に限定する
//	if (!InHoldActor || !IsHoldActor(InHoldActor))
//	{
//		return;
//	}
//	const UBoxComponent* BoxComp = Cast<UBoxComponent>(InHoldActor->GetRootComponent());
//	if (!BoxComp)
//	{
//		return;
//	}
//
//	// 基準は現在の編集ワールドに属する抓点に限る（他ワールドのアクタや失効ポインタを弾く）
//	UWorld* CurrentWorld = GetWorldSafe();
//	if (!CurrentWorld || InHoldActor->GetWorld() != CurrentWorld)
//	{
//		return;
//	}
//
//	// 外正面（局所 +Y 面）中心 ＝ 局所 (0, 未スケール半厚, 0) をコンポーネント変換で世界へ写した点。
//	// GetScaledBoxExtent は絶対値の半厚のため、負スケール（局所 +Y 反転）で反対面を誤って取る。
//	// TransformPosition ならスケールの符号込みで正しい外正面が得られる
//	const FTransform BoxTransform = BoxComp->GetComponentTransform();
//	const double UnscaledHalfThick = BoxComp->GetUnscaledBoxExtent().Y;
//	RoutePlaneBaseX = BoxTransform.TransformPosition(FVector(0.0, UnscaledHalfThick, 0.0)).X;
//	RoutePlaneSourceHold = InHoldActor;
//	bRoutePlaneHasBase = true;
//	bRoutePlaneEnabled = true;
//	LastCheck.bRan = false;
//	// 2026.12.04 李奕勋 start
//	// 基準面の出現（グリッド・投影ライン）をビューポート操作なしでも即時に反映させる
//	InvalidateAllLevelViewports();
//	// 2026.12.04 李奕勋 end
//	NotifyChanged();
//}
//
//void FLeeMapEditorTool::ClearRoutePlaneBase()
//{
//	bRoutePlaneHasBase = false;
//	RoutePlaneSourceHold = nullptr;
//	LastCheck.bRan = false;
//	// 2026.12.04 李奕勋 start
//	// グリッド・投影ラインの消灯をビューポート操作なしでも即時に反映させる
//	// （切図・PIE 経由の呼び出しでは既に再描画が走るため、ここでは追加要求だけでも無害）
//	InvalidateAllLevelViewports();
//	// 2026.12.04 李奕勋 end
//	NotifyChanged();
//}
// 2026.12.05 李奕勋 end

// 2026.12.05 李奕勋 start
// 旧 ComputeRoutePlaneBasis：プレビューの外正面を基準 X へ揃える路線抓握平面モードの共通計算。
// 盒体の位置合わせは裁切範囲を壊すため廃止した。抓点盒体は従来どおり岩面選区へ貼り付く。元のコードは消さない
//bool FLeeMapEditorTool::ComputeRoutePlaneBasis(LeeMapEditor::FLeeRoutePlaneBasis& OutBasis) const
//{
//	OutBasis.bValid = false;
//	if (!bPreviewActive || !Anchor.bValid)
//	{
//		return false;
//	}
//	// 抓点配置かつ機能 ON・基準設定済みのときだけ平面モード。
//	// 岩体（Rock）配置は従来の貼面フローをそのまま使う
//	if (PlacementKind != LeeMapEditor::ELeePlacementKind::Hold
//		|| !bRoutePlaneEnabled || !HasRoutePlaneBase())
//	{
//		return false;
//	}
//
//	// 基準元抓点の存続と現在編集ワールド所属を毎回検証する。
//	// 失効・他ワールドのときは路線モードを諦め従来の貼面フローへフォールバックする
//	const AActor* SourceHold = RoutePlaneSourceHold.Get();
//	const UWorld* CurrentWorld = GetWorldSafe();
//	if (SourceHold == nullptr || CurrentWorld == nullptr || SourceHold->GetWorld() != CurrentWorld)
//	{
//		return false;
//	}
//
//	const double AngleRad = FMath::DegreesToRadians(AngleDeg);
//	const double CosAngle = FMath::Cos(AngleRad);
//	const double SinAngle = FMath::Sin(AngleRad);
//
//	// 基準面は世界 YZ 平面：法線（盒体局所 +Y）は常に世界 -X、面内基底は U=+Y・V=+Z。
//	// U'×N = V' の右手系が保たれ、回転角を変えても外正面（局所 +Y）は -X に固定される。
//	// 対応する貼面フローの竖直面基底（RecomputeAxes の N・Up を含む面）と同じ向きになる
//	OutBasis.AxisN = FVector(-1.0, 0.0, 0.0);
//	OutBasis.AxisU2 = FVector(0.0, CosAngle, -SinAngle);
//	OutBasis.AxisV2 = FVector(0.0, SinAngle, CosAngle);
//
//	// 厚さは全寸 Y の半分。適用後はスケール 1＋SetBoxExtent(全寸/2) なので世界半厚と一致する。
//	// 縦軸 V の基準（世界 +Z）は竖直面（法線 ±X）の贴面結果と同じ向きになる
//	const double HalfThick = GetFocusSize().Y * 0.5;
//
//	// 目標点：検証済み面上点をそのまま使う。数値 UV オフセットは
//	// ValidatePreviewAfterParameterChange が ValidatedSurfacePoint へ投影済みであり、
//	// ドラッグ経路では ValidOffsetU/V が 0 のため、ここで ValidOffset を再加算すると二重になる
//	OutBasis.TargetPoint = ValidatedSurfacePoint;
//
//	// 基準 X ロック中は离面偏移（OffsetN）を適用しない。
//	// AxisN は世界 -X なので OffsetN は X 成分しか動かさず、直後の X 上書きで必ず無効になる。
//	// 無効と知りつつ式に載せる「偽装適用」を避け、離面調整は基準ロックを優先して無視する
//	OutBasis.Center = OutBasis.TargetPoint;
//	OutBasis.Center.X = RoutePlaneBaseX + HalfThick;
//	OutBasis.FaceCenter = OutBasis.Center + OutBasis.AxisN * HalfThick;
//	OutBasis.bValid = true;
//	return true;
//}
// 2026.12.05 李奕勋 end
// 2026.12.01 李奕勋 end

// 2026.12.04 李奕勋 start
// 2026.12.05 李奕勋 start
// 2026.12.05 李奕勋 start
//（抓握区块ごとの分組表示へ置き換え。元のコードは消さない）
//void FLeeMapEditorTool::RenderRoutePlanePreview(FPrimitiveDrawInterface* PDI)
//{
//	// 表示 ON のときだけ描く（既定 ON・表示専用）。プレビューの有無・配置種別には依存しない。
//	// 基準設定は不要になった：平面 X はレベル内の抓点に保存済みの値から解決する
//	if (PDI == nullptr || !bGripPlaneVisible)
//	{
//		return;
//	}
//
//	// 移行前のレベル（平面 X が未決定）では描かない
//	double PlaneX = 0.0;
//	FString PlaneSource;
//	if (!ResolveGripPlane(PlaneX, PlaneSource))
//	{
//		return;
//	}
//
//	// 烘焙済みの平面が 1 枚も無いレベルでは範囲の根拠も無いため描かない
//	FVector2D MinYz = FVector2D::ZeroVector;
//	FVector2D MaxYz = FVector2D::ZeroVector;
//	TArray<FLeeRoutePlaneProjTriangle> ProjTriangles;
//	if (!CollectRoutePlanePreviewData(MinYz, MaxYz, ProjTriangles))
//	{
//		return;
//	}
//
//	DrawRoutePlanePreview(PDI, PlaneX, MinYz, MaxYz, ProjTriangles);
//}

/**
 * @brief 抓握区块ごとに分組した烘焙済み面を、各組の実深度と自分の YZ 範囲だけで描く。
 *        既定（ResolveGripPlane）が未決定のレベルでも、実烘焙面が 1 枚あればその実 X で表示する
 *        （孤立旧面も実 X のまま表示）。表示 ON の既定・余白／最小寸法の規則は従来どおり。
 * @param PDI 描画インターフェース。
 */
void FLeeMapEditorTool::RenderRoutePlanePreview(FPrimitiveDrawInterface* PDI)
{
	// 表示 ON のときだけ描く（既定 ON・表示専用）。プレビューの有無・配置種別には依存しない
	if (PDI == nullptr || !bGripPlaneVisible)
	{
		return;
	}

	// 区块（または既定）ごとの組を収集する。レベルの既定深度が未決定でも実面があれば描く
	TArray<FLeeRoutePlanePreviewGroup> Groups;
	if (!CollectRoutePlanePreviewData(Groups))
	{
		return;
	}

	// 各組は自分の三角形の YZ 包囲範囲と実深度だけで描く。
	// 余白と最小寸法は従来の既定を組ごとに適用する
	// 2026.12.09 李奕勋 start
	const FGuid SelectedBlockId = GetActiveGripBlockId();
	// 2026.12.09 李奕勋 end
	for (const FLeeRoutePlanePreviewGroup& Group : Groups)
	{
		// 2026.12.09 李奕勋 start
		/** @brief 既定区块は無タグなので、孤立した無効なタグとは区別する。 */
		const bool bIsActiveBlock = SelectedBlockId.IsValid()
			? Group.BlockId.IsSet() && *Group.BlockId == SelectedBlockId
			: !Group.BlockId.IsSet();
		if (Group.ManualBounds.IsSet())
		{
			//DrawRoutePlanePreview(PDI, Group.PlaneX, Group.ManualBounds->Min, Group.ManualBounds->Max, Group.Triangles);
			DrawRoutePlanePreview(PDI, Group.PlaneX, Group.ManualBounds->Min, Group.ManualBounds->Max,
				Group.Triangles, bIsActiveBlock);
			continue;
		}
		// 2026.12.09 李奕勋 end
		if (!Group.bHasVertices)
		{
			continue;
		}
		const double MinY = static_cast<double>(Group.YzBounds.Min.X);
		const double MaxY = static_cast<double>(Group.YzBounds.Max.X);
		const double MinZ = static_cast<double>(Group.YzBounds.Min.Y);
		const double MaxZ = static_cast<double>(Group.YzBounds.Max.Y);
		const double CenterY = (MinY + MaxY) * 0.5;
		const double CenterZ = (MinZ + MaxZ) * 0.5;
		const double HalfY = FMath::Max(LeeMapEditor::RoutePlaneIndicatorHalfSize, (MaxY - MinY) * 0.5 + RoutePlaneGridMarginCm);
		const double HalfZ = FMath::Max(LeeMapEditor::RoutePlaneIndicatorHalfSize, (MaxZ - MinZ) * 0.5 + RoutePlaneGridMarginCm);
		const FVector2D GridMinYz(CenterY - HalfY, CenterZ - HalfZ);
		const FVector2D GridMaxYz(CenterY + HalfY, CenterZ + HalfZ);
		// 2026.12.09 李奕勋 start
		//DrawRoutePlanePreview(PDI, Group.PlaneX, GridMinYz, GridMaxYz, Group.Triangles);
		DrawRoutePlanePreview(PDI, Group.PlaneX, GridMinYz, GridMaxYz, Group.Triangles, bIsActiveBlock);
		// 2026.12.09 李奕勋 end
	}
}
// 2026.12.05 李奕勋 end

// 2026.12.05 李奕勋 start
// 旧 RenderRoutePlanePreview：機能 ON かつ基準元抓点が有効なときだけ描いていた。
// 基準設定は廃止し、平面 X はレベルから解決するようにした。元のコードは消さない
//void FLeeMapEditorTool::RenderRoutePlanePreview(FPrimitiveDrawInterface* PDI)
//{
//	// 機能 ON・基準有効のときだけ描く。プレビューの有無・配置種別には依存しない
//	// （既存プレビュー時の ΔX 偏差線は従来描画が併せて出す）
//	if (PDI == nullptr || !bRoutePlaneEnabled || !HasRoutePlaneBase())
//	{
//		return;
//	}
//
//	// 基準元抓点の存続と現在編集ワールド所属を毎回検証する
//	// （切図・PIE では基準ごと解除済みのため、ここでは念押しの二重確認）
//	const AActor* SourceHold = RoutePlaneSourceHold.Get();
//	const UWorld* CurrentWorld = GetWorldSafe();
//	if (SourceHold == nullptr || CurrentWorld == nullptr || SourceHold->GetWorld() != CurrentWorld)
//	{
//		return;
//	}
//
//	// 抓点が無いレベルでは範囲の根拠も無いため描かない
//	FVector2D MinYz = FVector2D::ZeroVector;
//	FVector2D MaxYz = FVector2D::ZeroVector;
//	TArray<FLeeRoutePlaneProjTriangle> ProjTriangles;
//	if (!CollectRoutePlanePreviewData(MinYz, MaxYz, ProjTriangles))
//	{
//		return;
//	}
//
//	DrawRoutePlanePreview(PDI, MinYz, MaxYz, ProjTriangles);
//}
// 2026.12.05 李奕勋 end

// 2026.12.05 李奕勋 start
// 旧 CollectRoutePlanePreviewData（2026.12.04 の実装）：
// 範囲は抓点ルート盒体の Bounds から作り、生成面の頂点は X を基準面 X へ置き換えてから集めていた。
// 基準設定の廃止に伴い、範囲も三角形も「烘焙済み抓握平面の実頂点」だけを使うように変更した。
// 置き換えた本体は下に残す。元のコードは消さない
//bool FLeeMapEditorTool::CollectRoutePlanePreviewData(FVector2D& OutMinYz, FVector2D& OutMaxYz, TArray<FLeeRoutePlaneProjTriangle>& OutTriangles)
//{
//	const TArray<AActor*> HoldActors = CollectHoldActors();
//	if (HoldActors.Num() == 0)
//	{
//		return false;
//	}
//
//	// 1) 抓点ルート盒体のワールド Bounds で YZ 包囲箱を作る。
//	//    中心点ではなく盒体全サイズを囲むことで、全幅 300cm の弱抓点など
//	//    端に置いた抓点の実領域がグリッドからはみ出さないようにする。
//	//    余白と最小寸法はこの直後に足す
//	double MinY = TNumericLimits<double>::Max();
//	double MaxY = TNumericLimits<double>::Lowest();
//	double MinZ = TNumericLimits<double>::Max();
//	double MaxZ = TNumericLimits<double>::Lowest();
//	for (const AActor* HoldActor : HoldActors)
//	{
//		if (!HoldActor)
//		{
//			continue;
//		}
//
//		// ルート盒体（実抓点は UBoxComponent ルート）のワールド境界。
//		// Bounds.GetBox() はワールド軸平行で、回転・スケール込みの全寸法を含む
//		const UBoxComponent* BoxComp = Cast<UBoxComponent>(HoldActor->GetRootComponent());
//		FBox HoldBounds = BoxComp ? BoxComp->Bounds.GetBox() : FBox(ForceInit);
//		if (!HoldBounds.IsValid)
//		{
//			// 盒体ルートを持たない欠損データへの保険：中心点だけを範囲に足す
//			const FVector HoldLocation = HoldActor->GetActorLocation();
//			HoldBounds = FBox(HoldLocation, HoldLocation);
//		}
//		MinY = FMath::Min(MinY, HoldBounds.Min.Y);
//		MaxY = FMath::Max(MaxY, HoldBounds.Max.Y);
//		MinZ = FMath::Min(MinZ, HoldBounds.Min.Z);
//		MaxZ = FMath::Max(MaxZ, HoldBounds.Max.Z);
//	}
//	if (MinY > MaxY || MinZ > MaxZ)
//	{
//		return false;
//	}
//
//	// 余白を足しつつ、基準インジケータ寸法（RoutePlaneIndicatorHalfSize）を下限にする。
//	// 抓点 1 個でも最小範囲を保ち、規則的なステップ間隔を維持できるようにする
//	const double CenterY = (MinY + MaxY) * 0.5;
//	const double CenterZ = (MinZ + MaxZ) * 0.5;
//	const double HalfY = FMath::Max(LeeMapEditor::RoutePlaneIndicatorHalfSize, (MaxY - MinY) * 0.5 + RoutePlaneGridMarginCm);
//	const double HalfZ = FMath::Max(LeeMapEditor::RoutePlaneIndicatorHalfSize, (MaxZ - MinZ) * 0.5 + RoutePlaneGridMarginCm);
//	OutMinYz = FVector2D(CenterY - HalfY, CenterZ - HalfZ);
//	OutMaxYz = FVector2D(CenterY + HalfY, CenterZ + HalfZ);
//
//	// 2) 烘焙済み生成面の投影三角形。線分数の固定予算を超えた分は打ち切り、
//	//    グリッド全体の表示は常に保つ。生成面の幾何データは読み取りのみで書き換えない
//	int32 RemainingSegments = RoutePlaneProjMaxSegmentsPerFrame;
//	OutTriangles.Reset();
//	for (AActor* HoldActor : HoldActors)
//	{
//		// 予算を使い切ったら以降の抓点も見ない（線分数は毎フレームここで制限される）
//		if (RemainingSegments < 3)
//		{
//			break;
//		}
//		if (!HoldActor)
//		{
//			continue;
//		}
//
//		// 生成面は「存在・登録済み・クエリ有効・Climbable を Block」のときだけ描く
//		// （PIE 補助輪と同じ条件。未烘焙・空面の抓点は描かない）
//		UProceduralMeshComponent* SurfaceComp = Cast<UProceduralMeshComponent>(LeeClimbSurfaceBake::FindSurface(HoldActor));
//		if (!SurfaceComp
//			|| !SurfaceComp->IsRegistered()
//			|| !SurfaceComp->IsQueryCollisionEnabled()
//			|| SurfaceComp->GetCollisionResponseToChannel(ECC_GameTraceChannel1) != ECR_Block
//			|| SurfaceComp->GetNumSections() <= 0)
//		{
//			continue;
//		}
//		const FProcMeshSection* Section = SurfaceComp->GetProcMeshSection(0);
//		if (!Section || Section->ProcVertexBuffer.Num() < 3 || Section->ProcIndexBuffer.Num() < 3)
//		{
//			continue;
//		}
//
//		// 頂点は盒体局所座標（面コンポーネントは盒体へ恒等アタッチ）で保持されているため、
//		// 面自身のコンポーネント変換でワールドへ出してから X 成分だけ基準面 X へ置換する
//		const FTransform SurfaceTransform = SurfaceComp->GetComponentTransform();
//		TArray<FVector> WorldVerts;
//		WorldVerts.Reset();
//		WorldVerts.Reserve(Section->ProcVertexBuffer.Num());
//		for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
//		{
//			FVector WorldPosition = SurfaceTransform.TransformPosition(Vertex.Position);
//			WorldPosition.X = RoutePlaneBaseX;
//			WorldVerts.Add(WorldPosition);
//		}
//
//		// インデックスは 3 つ組で三角形。範囲外を含む組は参照違反を避けるため捨てる
//		const TArray<uint32>& SrcIndices = Section->ProcIndexBuffer;
//		for (int32 Base = 0; Base + 2 < SrcIndices.Num() && RemainingSegments >= 3; Base += 3)
//		{
//			const int32 I0 = static_cast<int32>(SrcIndices[Base]);
//			const int32 I1 = static_cast<int32>(SrcIndices[Base + 1]);
//			const int32 I2 = static_cast<int32>(SrcIndices[Base + 2]);
//			if (I0 < 0 || I0 >= WorldVerts.Num() || I1 < 0 || I1 >= WorldVerts.Num() || I2 < 0 || I2 >= WorldVerts.Num())
//			{
//				continue;
//			}
//
//			// X 置換後は三角形が基準面上へ潰れる。YZ 投影として退化するものは描かない
//			const FVector ProjectedAB = WorldVerts[I1] - WorldVerts[I0];
//			const FVector ProjectedAC = WorldVerts[I2] - WorldVerts[I0];
//			if (FVector::CrossProduct(ProjectedAB, ProjectedAC).SizeSquared() < RoutePlaneProjMinAreaSq)
//			{
//				continue;
//			}
//
//			FLeeRoutePlaneProjTriangle& OutTri = OutTriangles.AddDefaulted_GetRef();
//			OutTri.Vertices[0] = WorldVerts[I0];
//			OutTri.Vertices[1] = WorldVerts[I1];
//			OutTri.Vertices[2] = WorldVerts[I2];
//			RemainingSegments -= 3;
//		}
//	}
//	return true;
//}
// 2026.12.05 李奕勋 end

// 2026.12.05 李奕勋 start
//（抓握区块ごとの分組収集へ置き換え。元のコードは消さない）
//bool FLeeMapEditorTool::CollectRoutePlanePreviewData(FVector2D& OutMinYz, FVector2D& OutMaxYz, TArray<FLeeRoutePlaneProjTriangle>& OutTriangles)
//{
//	// レベル走査はこの CollectHoldActors 1 回のみ（以降は返された配列を再利用する）。
//	// タグではなく実抓点クラス＋盒体で判定済みの抓点一覧を使う
//	const TArray<AActor*> HoldActors = CollectHoldActors();
//	if (HoldActors.Num() == 0)
//	{
//		return false;
//	}
//
//	// 烘焙済み抓握平面の実頂点（クエリに使われる面そのもの）で YZ 包囲箱とライン用三角形を作る。
//	// 盒体ではなく平面の頂点を使い、X は読み取った実値のまま変更しない。
//	// そのため平面の深さに誤差があれば画面にもそのまま現れる（表示で誤差を隠さない）。
//	// 線分数は固定予算で打ち切るが、包囲箱は頂点全体から求める
//	double MinY = TNumericLimits<double>::Max();
//	double MaxY = TNumericLimits<double>::Lowest();
//	double MinZ = TNumericLimits<double>::Max();
//	double MaxZ = TNumericLimits<double>::Lowest();
//	int32 RemainingSegments = RoutePlaneProjMaxSegmentsPerFrame;
//	int32 DrawableHoldCount = 0;
//	OutTriangles.Reset();
//
//	TArray<FVector> PlaneWorldVertices;
//	for (AActor* HoldActor : HoldActors)
//	{
//		if (RemainingSegments < 3)
//		{
//			break;
//		}
//		if (!HoldActor)
//		{
//			continue;
//		}
//
//		// 平面は「存在・登録済み・クエリ有効・Climbable を Block」のときだけ描く
//		// （PIE 補助表示と同じ条件。未烘焙・空面の抓点は描かない）
//		PlaneWorldVertices.Reset();
//		if (!LeeClimbSurfaceBake::ReadPlaneWorldTriangles(HoldActor, PlaneWorldVertices))
//		{
//			continue;
//		}
//		++DrawableHoldCount;
//
//		for (int32 Base = 0; Base + 2 < PlaneWorldVertices.Num(); Base += 3)
//		{
//			const FVector& Vertex0 = PlaneWorldVertices[Base];
//			const FVector& Vertex1 = PlaneWorldVertices[Base + 1];
//			const FVector& Vertex2 = PlaneWorldVertices[Base + 2];
//
//			// 包囲箱は全頂点から求める（予算の影響を受けない）
//			MinY = FMath::Min(MinY, FMath::Min(Vertex0.Y, FMath::Min(Vertex1.Y, Vertex2.Y)));
//			MaxY = FMath::Max(MaxY, FMath::Max(Vertex0.Y, FMath::Max(Vertex1.Y, Vertex2.Y)));
//			MinZ = FMath::Min(MinZ, FMath::Min(Vertex0.Z, FMath::Min(Vertex1.Z, Vertex2.Z)));
//			MaxZ = FMath::Max(MaxZ, FMath::Max(Vertex0.Z, FMath::Max(Vertex1.Z, Vertex2.Z)));
//
//			if (RemainingSegments < 3)
//			{
//				continue;
//			}
//
//			// YZ 投影として潰れて線にならない三角形は描かない（範囲だけに寄与する）
//			if (FVector::CrossProduct(Vertex1 - Vertex0, Vertex2 - Vertex0).SizeSquared() < RoutePlaneProjMinAreaSq)
//			{
//				continue;
//			}
//
//			FLeeRoutePlaneProjTriangle& OutTri = OutTriangles.AddDefaulted_GetRef();
//			OutTri.Vertices[0] = Vertex0;
//			OutTri.Vertices[1] = Vertex1;
//			OutTri.Vertices[2] = Vertex2;
//			RemainingSegments -= 3;
//		}
//	}
//
//	// 烘焙済みの平面が 1 枚も無い（全部 未烘焙・空・移行前）なら描かない
//	if (DrawableHoldCount == 0 || MinY > MaxY || MinZ > MaxZ)
//	{
//		return false;
//	}
//
//	// 余白を足しつつ、平面インジケータ寸法（RoutePlaneIndicatorHalfSize）を下限にする。
//	// 平面が小さくても最小範囲を保ち、規則的なステップ間隔を維持できるようにする
//	const double CenterY = (MinY + MaxY) * 0.5;
//	const double CenterZ = (MinZ + MaxZ) * 0.5;
//	const double HalfY = FMath::Max(LeeMapEditor::RoutePlaneIndicatorHalfSize, (MaxY - MinY) * 0.5 + RoutePlaneGridMarginCm);
//	const double HalfZ = FMath::Max(LeeMapEditor::RoutePlaneIndicatorHalfSize, (MaxZ - MinZ) * 0.5 + RoutePlaneGridMarginCm);
//	OutMinYz = FVector2D(CenterY - HalfY, CenterZ - HalfZ);
//	OutMaxYz = FVector2D(CenterY + HalfY, CenterZ + HalfZ);
//	return true;
//}

/**
 * @brief 実抓点を 1 週で走査し、烘焙済み面を「所属区块 ID ＋ 実深度（PlaneXTolerance 内）」で分組して収集する。
 *        各組の YZ 包囲箱はその組の三角形だけで作るため、同じ X の別区块も範囲を共有しない。
 *        ライン用三角形は固定予算で打ち切る（包囲箱は全頂点から求める）。キャッシュは持たない。
 * @param OutGroups 収集した組の配列。
 * @return 有効な平面頂点が 1 つでもある場合 true。
 */
bool FLeeMapEditorTool::CollectRoutePlanePreviewData(TArray<FLeeRoutePlanePreviewGroup>& OutGroups)
{
	// レベル走査はこの CollectHoldActors 1 回のみ（以降は返された配列を再利用する）。
	// タグではなく実抓点クラス＋盒体で判定済みの抓点一覧を使う
	const TArray<AActor*> HoldActors = CollectHoldActors();
	// 2026.12.09 李奕勋 start
	//if (HoldActors.Num() == 0)
	//{
	//	return false;
	//}
	// 2026.12.09 李奕勋 end
	int32 RemainingSegments = RoutePlaneProjMaxSegmentsPerFrame;
	// 2026.12.09 李奕勋 start
	//int32 DrawableHoldCount = 0;
	// 2026.12.09 李奕勋 end
	OutGroups.Reset();

	// 2026.12.09 李奕勋 start
	/** @brief 手動範囲は有効な衝突三角形がなくても表示する。 */
	const UWorld* World = GetWorldSafe();
	const ULevel* Level = World ? World->GetCurrentLevel() : nullptr;
	if (Level)
	{
		for (const AActor* Actor : Level->Actors)
		{
			const ATargetPoint* Marker = Cast<ATargetPoint>(Actor);
			const TOptional<FBox2D> Bounds = LeeClimbSurfaceBake::ReadBlockBounds(Marker);
			if (Bounds.IsSet() && FMath::IsFinite(Marker->GetActorLocation().X))
			{
				FLeeRoutePlanePreviewGroup& Group = OutGroups.AddDefaulted_GetRef();
				Group.BlockId = Marker->GetActorGuid();
				Group.PlaneX = Marker->GetActorLocation().X;
				Group.ManualBounds = Bounds;
			}
		}
	}
	// 2026.12.09 李奕勋 end

	// 2026.12.10 Lee start
	// リアルタイム伸縮・深度プレビュー中は、対象明示区块の描画範囲／深度をプレビュー値へ差し替える
	if ((PreviewGripBlockBounds.IsSet() || PreviewGripBlockPlaneX.IsSet()) && PreviewGripBlockId.IsValid() && Level)
	{
		if (const ATargetPoint* PreviewMarker = LeeClimbSurfaceBake::FindGripBlockMarker(const_cast<ULevel*>(Level), PreviewGripBlockId))
		{
			const double PreviewPlaneX = PreviewGripBlockPlaneX.IsSet()
				? PreviewGripBlockPlaneX.GetValue()
				: PreviewMarker->GetActorLocation().X;
			if (FMath::IsFinite(PreviewPlaneX))
			{
				FLeeRoutePlanePreviewGroup* ExistingPreviewGroup = nullptr;
				for (FLeeRoutePlanePreviewGroup& Group : OutGroups)
				{
					if (Group.BlockId.IsSet() && *Group.BlockId == PreviewGripBlockId)
					{
						ExistingPreviewGroup = &Group;
						break;
					}
				}
				if (!ExistingPreviewGroup)
				{
					ExistingPreviewGroup = &OutGroups.AddDefaulted_GetRef();
					ExistingPreviewGroup->BlockId = PreviewGripBlockId;
				}
				ExistingPreviewGroup->PlaneX = PreviewPlaneX;
				if (PreviewGripBlockBounds.IsSet())
				{
					ExistingPreviewGroup->ManualBounds = PreviewGripBlockBounds;
				}
			}
		}
	}
	// 2026.12.10 Lee end

	TArray<FVector> PlaneWorldVertices;
	for (AActor* HoldActor : HoldActors)
	{
		if (RemainingSegments < 3)
		{
			break;
		}
		if (!HoldActor)
		{
			continue;
		}

		// 平面は「存在・登録済み・クエリ有効・Climbable を Block」のときだけ描く
		// （PIE 補助表示と同じ条件。未烘焙・空面の抓点は X も範囲も無いため描かない）
		PlaneWorldVertices.Reset();
		if (!LeeClimbSurfaceBake::ReadPlaneWorldTriangles(HoldActor, PlaneWorldVertices)
			|| PlaneWorldVertices.Num() < 3)
		{
			continue;
		}
		// 2026.12.09 李奕勋 start
		//++DrawableHoldCount;
		// 2026.12.09 李奕勋 end

		// 所属区块（無タグは既定＝空）と実深度（面は YZ 平行なので先頭頂点の X がそのまま組の X）
		const TOptional<FGuid> HoldBlockId = LeeClimbSurfaceBake::ReadHoldBlockId(HoldActor);
		const bool bOverrideDepthForHold = PreviewGripBlockPlaneX.IsSet()
			&& PreviewGripBlockId.IsValid()
			&& HoldBlockId.IsSet()
			&& HoldBlockId.GetValue() == PreviewGripBlockId;
		const double HoldPlaneX = bOverrideDepthForHold ? PreviewGripBlockPlaneX.GetValue() : PlaneWorldVertices[0].X;

		// 既存の組から「同区块（同 ID または共に無タグ）かつ X が容差内」のものを探す
		FLeeRoutePlanePreviewGroup* TargetGroup = nullptr;
		for (FLeeRoutePlanePreviewGroup& Group : OutGroups)
		{
			const bool bSameBlock = (HoldBlockId.IsSet() == Group.BlockId.IsSet())
				&& (!HoldBlockId.IsSet() || HoldBlockId.GetValue() == Group.BlockId.GetValue());
			if (bSameBlock && FMath::Abs(Group.PlaneX - HoldPlaneX) <= LeeClimbSurfaceBake::PlaneXTolerance)
			{
				TargetGroup = &Group;
				break;
			}
		}
		if (!TargetGroup)
		{
			FLeeRoutePlanePreviewGroup& NewGroup = OutGroups.AddDefaulted_GetRef();
			NewGroup.BlockId = HoldBlockId;
			NewGroup.PlaneX = HoldPlaneX;
			// AddDefaulted で配列が再確保される場合に備え、追加しなおしてからポインタを取る
			TargetGroup = &OutGroups.Last();
		}

		for (int32 Base = 0; Base + 2 < PlaneWorldVertices.Num(); Base += 3)
		{
			const FVector& Vertex0 = PlaneWorldVertices[Base];
			const FVector& Vertex1 = PlaneWorldVertices[Base + 1];
			const FVector& Vertex2 = PlaneWorldVertices[Base + 2];

			// 包囲箱はこの組の全頂点から求める（予算の影響を受けない）
			const FVector Vertices[3] = { Vertex0, Vertex1, Vertex2 };
			for (const FVector& Vertex : Vertices)
			{
				const FVector2D VertexYz(Vertex.Y, Vertex.Z);
				if (!TargetGroup->bHasVertices)
				{
					TargetGroup->YzBounds = FBox2D(VertexYz, VertexYz);
					TargetGroup->bHasVertices = true;
				}
				else
				{
					TargetGroup->YzBounds.Min.X = FMath::Min(TargetGroup->YzBounds.Min.X, static_cast<float>(Vertex.Y));
					TargetGroup->YzBounds.Min.Y = FMath::Min(TargetGroup->YzBounds.Min.Y, static_cast<float>(Vertex.Z));
					TargetGroup->YzBounds.Max.X = FMath::Max(TargetGroup->YzBounds.Max.X, static_cast<float>(Vertex.Y));
					TargetGroup->YzBounds.Max.Y = FMath::Max(TargetGroup->YzBounds.Max.Y, static_cast<float>(Vertex.Z));
				}
			}

			if (RemainingSegments < 3)
			{
				continue;
			}

			// YZ 投影として潰れて線にならない三角形は描かない（範囲だけに寄与する）
			if (FVector::CrossProduct(Vertex1 - Vertex0, Vertex2 - Vertex0).SizeSquared() < RoutePlaneProjMinAreaSq)
			{
				continue;
			}

			FLeeRoutePlaneProjTriangle& OutTri = TargetGroup->Triangles.AddDefaulted_GetRef();
			OutTri.Vertices[0] = bOverrideDepthForHold ? FVector(HoldPlaneX, Vertex0.Y, Vertex0.Z) : Vertex0;
			OutTri.Vertices[1] = bOverrideDepthForHold ? FVector(HoldPlaneX, Vertex1.Y, Vertex1.Z) : Vertex1;
			OutTri.Vertices[2] = bOverrideDepthForHold ? FVector(HoldPlaneX, Vertex2.Y, Vertex2.Z) : Vertex2;
			RemainingSegments -= 3;
		}
	}

	// 烘焙済みの面が 1 枚も無い（全部 未烘焙・空・移行前）なら描かない
	// 2026.12.09 李奕勋 start
	//if (DrawableHoldCount == 0)
	//{
	//	return false;
	//}
	for (const FLeeRoutePlanePreviewGroup& Group : OutGroups)
	{
		//if (Group.bHasVertices)
		if (Group.bHasVertices || Group.ManualBounds.IsSet())
		// 2026.12.09 李奕勋 end
		{
			return true;
		}
	}
	return false;
}
// 2026.12.05 李奕勋 end

// 旧シグネチャ（平面 X を引数に持たず、基準値 RoutePlaneBaseX を参照していた）。元のコードは消さない
//void FLeeMapEditorTool::DrawRoutePlanePreview(FPrimitiveDrawInterface* PDI, const FVector2D& InMinYz, const FVector2D& InMaxYz, const TArray<FLeeRoutePlaneProjTriangle>& InTriangles) const
//{
//	const double PlaneX = RoutePlaneBaseX;
// 2026.12.09 李奕勋 start
//void FLeeMapEditorTool::DrawRoutePlanePreview(FPrimitiveDrawInterface* PDI, const double InPlaneX, const FVector2D& InMinYz, const FVector2D& InMaxYz, const TArray<FLeeRoutePlaneProjTriangle>& InTriangles) const
/** @brief 深度ごとの三角形とグリッドを描き、編集中のブロックを区別する。 */
void FLeeMapEditorTool::DrawRoutePlanePreview(FPrimitiveDrawInterface* PDI, double InPlaneX, const FVector2D& InMinYz,
	const FVector2D& InMaxYz, const TArray<FLeeRoutePlaneProjTriangle>& InTriangles, bool bIsActiveBlock) const
// 2026.12.09 李奕勋 end
{
	// グリッドと外枠はレベルの平面 X へ描く。烘焙面のラインは引数の実頂点（保存された X）のまま
	const double PlaneX = InPlaneX;
	// 2026.12.05 李奕勋 end

	// 2 軸で共通のステップを使い規則的なます目を保つ。線は世界ステップ倍数へ揃えるため
	// 抓点の追加・移動で範囲が広がっても既存の線位置は跳ばない
	const double SpanY = FMath::Max(InMaxYz.X - InMinYz.X, 0.0);
	const double SpanZ = FMath::Max(InMaxYz.Y - InMinYz.Y, 0.0);
	const double GridStepCm = ComputeRoutePlaneGridStepCm(FMath::Max(SpanY, SpanZ));

	// グリッドは薄い半透明シアン、外枠・投影ラインはより明るいシアン。
	// すべて SDPG_Foreground で描き、岩壁越しにも見えるようにする。
	// ヒットプロキシを設定しないため、これらの線が入力拾取へ影響することはない
	// 2026.12.09 李奕勋 start
	//const FLinearColor GridColor(0.15f, 1.0f, 0.90f, 0.30f);
	//const FLinearColor FrameColor(0.15f, 1.0f, 0.90f);
	//const FLinearColor ProjColor(0.55f, 1.0f, 1.0f);
	/** @brief 選択中の区块は橙色にし、烘焙面の線をグリッドより明るくする。 */
	const FLinearColor FrameColor = bIsActiveBlock ? FLinearColor(1.0f, 0.42f, 0.035f) : FLinearColor(0.15f, 1.0f, 0.90f);
	const FLinearColor GridColor = FrameColor.CopyWithNewOpacity(0.30f);
	const FLinearColor ProjColor = bIsActiveBlock ? FLinearColor(1.0f, 0.68f, 0.28f) : FLinearColor(0.55f, 1.0f, 1.0f);
	// 2026.12.09 李奕勋 end

	// Axis 0: Y 方向へ並ぶ縦線（Z 軸に平行）、Axis 1: Z 方向へ並ぶ横線（Y 軸に平行）。
	// 範囲内のステップ倍数ごとに引き、両端は外枠に任せる
	for (int32 Axis = 0; Axis < 2; ++Axis)
	{
		const double MinU = (Axis == 0) ? InMinYz.X : InMinYz.Y;
		const double MaxU = (Axis == 0) ? InMaxYz.X : InMaxYz.Y;
		const double MinV = (Axis == 0) ? InMinYz.Y : InMinYz.X;
		const double MaxV = (Axis == 0) ? InMaxYz.Y : InMaxYz.X;
		const double FirstLineU = FMath::CeilToDouble(MinU / GridStepCm) * GridStepCm;
		// 丸め端数で上限を超える場合を避け、描画側でも 1 軸あたりの線数上限を保証する
		int32 DrawnLineCount = 0;
		for (double LineU = FirstLineU; LineU <= MaxU && DrawnLineCount < RoutePlaneGridMaxLinesPerAxis; LineU += GridStepCm, ++DrawnLineCount)
		{
			const FVector Start = (Axis == 0)
				? FVector(PlaneX, LineU, MinV)
				: FVector(PlaneX, MinV, LineU);
			const FVector End = (Axis == 0)
				? FVector(PlaneX, LineU, MaxV)
				: FVector(PlaneX, MaxV, LineU);
			PDI->DrawTranslucentLine(Start, End, GridColor, SDPG_Foreground, 1.0f);
		}
	}

	// 外枠（範囲の四辺）
	const FVector CornerMin(PlaneX, InMinYz.X, InMinYz.Y);
	const FVector CornerMax(PlaneX, InMaxYz.X, InMaxYz.Y);
	const FVector CornerMaxYMinZ(PlaneX, InMaxYz.X, InMinYz.Y);
	const FVector CornerMinYMaxZ(PlaneX, InMinYz.X, InMaxYz.Y);
	PDI->DrawLine(CornerMin, CornerMaxYMinZ, FrameColor, SDPG_Foreground, 2.0f);
	PDI->DrawLine(CornerMaxYMinZ, CornerMax, FrameColor, SDPG_Foreground, 2.0f);
	PDI->DrawLine(CornerMax, CornerMinYMaxZ, FrameColor, SDPG_Foreground, 2.0f);
	PDI->DrawLine(CornerMinYMaxZ, CornerMin, FrameColor, SDPG_Foreground, 2.0f);

	// 烘焙面投影：各三角形の 3 辺を明るい線で描き、掴める領域をグリッドと区別する。
	// 収集側の予算で打ち切り済みのため、ここでは全三角形をそのまま描く
	for (const FLeeRoutePlaneProjTriangle& Tri : InTriangles)
	{
		for (int32 EdgeIdx = 0; EdgeIdx < 3; ++EdgeIdx)
		{
			PDI->DrawLine(Tri.Vertices[EdgeIdx], Tri.Vertices[(EdgeIdx + 1) % 3], ProjColor, SDPG_Foreground, 1.5f);
		}
	}
}
// 2026.12.04 李奕勋 end

/** @brief 手動指定の貼り付け先を解除する。 */
void FLeeMapEditorTool::ClearAttachOverride()
{
	AttachOverride = nullptr;
	if (Anchor.bValid)
	{
		// 2026.11.27 李奕勋 start
		// 貼り付け先の明示解除：現在の配置種別に応じて近水平基底を選ぶ
		//Anchor.RecomputeAxes();←元のコードは消さない
		Anchor.RecomputeAxes(PlacementKind == LeeMapEditor::ELeePlacementKind::Hold);
		// 2026.11.27 李奕勋 end
	}
	NotifyChanged();
}

/** @brief 測定用に選んだ参照先を一括解除する。 */
void FLeeMapEditorTool::ClearSpecifiedRefs()
{
	SpecifiedRefs.Reset();
	RefreshMeasurements();
	NotifyChanged();
}

/** @brief 測定先の一覧に対象ホールドを追加する。 */
void FLeeMapEditorTool::AddSpecifiedRef(AActor* InHoldActor)
{
	if (InHoldActor && IsHoldActor(InHoldActor))
	{
		SpecifiedRefs.AddUnique(InHoldActor);
		RefMode = LeeMapEditor::ELeeRefMode::Specified;
		RefreshMeasurements();
		NotifyChanged();
	}
}

/** @brief 指定したホールドを手動の測定対象から外す。 */
void FLeeMapEditorTool::RemoveSpecifiedRef(AActor* InHoldActor)
{
	SpecifiedRefs.Remove(TWeakObjectPtr<AActor>(InHoldActor));
	RefreshMeasurements();
	NotifyChanged();
}

/** @brief 弱参照が現在も有効な測定対象を取り出す。 */
TArray<AActor*> FLeeMapEditorTool::GetSpecifiedRefs() const
{
	TArray<AActor*> Result;
	for (const TWeakObjectPtr<AActor>& WeakRef : SpecifiedRefs)
	{
		if (AActor* Ref = WeakRef.Get())
		{
			Result.Add(Ref);
		}
	}
	return Result;
}

/** @brief 基準点、接線、法線、寸法から描画と実配置に共通の姿勢を組み立てる。 */
bool FLeeMapEditorTool::ComputePreviewTransform(FTransform& OutTransform) const
{
	if (!bPreviewActive || !Anchor.bValid)
	{
		return false;
	}

	// 2026.12.01 李奕勋 start
	// 2026.12.05 李奕勋 start
	// 路線抓握平面モード（盒体の外正面を基準 X へ揃える）は廃止した。
	// 抓点盒体は常に従来の貼面フローで岩面選区へ貼り付く。掴める面だけが適用時の烘焙で固定 X 平面へ投影される。
	// 元のコードは消さない
	// 路線抓握平面モード：抓点配置で機能 ON・基準設定済みのときは共通計算（ComputeRoutePlaneBasis）を使う。
	// 外正面（局所 +Y）を世界 -X に向け基準 X に揃え、岩面選点の横 Y・高さ Z と法線回り角を保持する。
	// プレビューと適用（ApplyHold）はこの関数を共用するため、ここだけで双方に反映される。
	// 岩体配置・機能 OFF・基準未設定は従来の貼面フローへフォールバックする
	//LeeMapEditor::FLeeRoutePlaneBasis RouteBasis;
	//if (ComputeRoutePlaneBasis(RouteBasis))
	//{
	//	const FMatrix BoxToWorld(RouteBasis.AxisU2, RouteBasis.AxisN, RouteBasis.AxisV2, RouteBasis.Center);
	//	OutTransform = FTransform(BoxToWorld);
	//	return true;
	//}
	// 2026.12.05 李奕勋 end
	// 2026.12.01 李奕勋 end

	const double AngleRad = FMath::DegreesToRadians(AngleDeg);
	const double CosAngle = FMath::Cos(AngleRad);
	const double SinAngle = FMath::Sin(AngleRad);

	// 法線回りの回転：U' = U cosθ − V sinθ、V' = U sinθ + V cosθ
	const FVector AxisU2 = Anchor.AxisU * CosAngle - Anchor.AxisV * SinAngle;
	const FVector AxisV2 = Anchor.AxisU * SinAngle + Anchor.AxisV * CosAngle;
	const FVector AxisN = Anchor.Normal;

	// 2026.12.01 李奕勋 start
	// 抓点（Hold）配置：盒体中心 = 検証済み面上基準点 + 法線方向 (面外オフセット)。
	// 数値 UV オフセットは ValidatePreviewAfterParameterChange が ValidatedSurfacePoint へ
	// 同一コンポーネント上へ投影済みのため、ここで ValidOffsetU/V を再加算しない（二重加算防止）。
	// 新体系では既定で盒体中心が選択した岩面に乗り（包囲盒は選区として岩面を覆う）、
	// プレビューと適用は同一式なので両者は常に一致する
	// 元のコードは消さない
	//const FVector LocalSize = GetFocusSize();
	//const FVector Center = ValidatedSurfacePoint
	//	+ AxisN * (LocalSize.Y * 0.5 + OffsetN)
	//	+ AxisU2 * ValidOffsetU
	//	+ AxisV2 * ValidOffsetV;
	FVector Center;
	if (PlacementKind == LeeMapEditor::ELeePlacementKind::Hold)
	{
		Center = ValidatedSurfacePoint + AxisN * OffsetN;
	}
	else
	{
		// 2026.12.05 李奕勋 start
		// 岩体（Rock）・装飾モデル（Decoration）配置：旧公式をそのまま維持する（中心 = 面上点 + 半厚 + 面外 + UV）
		// 元のコードは消さない
		// 岩体（Rock）配置：旧公式をそのまま維持する（中心 = 面上点 + 半厚 + 面外 + UV）
		// 2026.12.05 李奕勋 end
		const FVector LocalSize = GetFocusSize();
		Center = ValidatedSurfacePoint
			+ AxisN * (LocalSize.Y * 0.5 + OffsetN)
			+ AxisU2 * ValidOffsetU
			+ AxisV2 * ValidOffsetV;
	}
	// 2026.12.01 李奕勋 end

	// X=横接線, Y=法線, Z=縦接線 の右手系行列
	const FMatrix BoxToWorld(AxisU2, AxisN, AxisV2, Center);
	OutTransform = FTransform(BoxToWorld);
	return true;
}

/** @brief レベルへ適用せずにアンカーとドラッグ状態を初期化する。 */
void FLeeMapEditorTool::CancelPreview()
{
	bPreviewActive = false;
	bDragging = false;
	Anchor.Reset();
	ValidatedSurfacePoint = FVector::ZeroVector;
	ValidOffsetU = 0.0;
	ValidOffsetV = 0.0;
	EditTarget = nullptr;
	PickMode = LeeMapEditor::ELeePickMode::None;
	LastCheck.bRan = false;
	// 2026.12.05 李奕勋 start
	LastNoticeMessage.Reset();
	// 2026.12.05 李奕勋 end
	RefreshMeasurements();
	NotifyChanged();
}

/** @brief 配置条件を検証し、新規または編集中のホールドに姿勢と掴み判定を反映する。 */
FString FLeeMapEditorTool::ApplyHold()
{
	UWorld* World = GetWorldSafe();
	if (!World || !World->GetCurrentLevel())
	{
		return TEXT("没有可编辑的关卡");
	}
	if (!bPreviewActive)
	{
		return TEXT("预览未建立，请先在视口中点击岩面");
	}

	FTransform PreviewTransform;
	if (!ComputePreviewTransform(PreviewTransform))
	{
		return TEXT("预览变换无效");
	}

	// 2026.11.25 Lee start
	// 主攀爬面チェック：プレビュー変換の検証後・トランザクションと一切の変更前に同一規則で拒否する。
	// 拒否時もプレビューを保持するため、パラメータ調整や面の選び直しが可能（新規・既存編集の両方に適用）
	// 2026.11.27 李奕勋 start
	/**
	 * @brief 朝向ロック撤回に伴い、適用時の主攀爬面チェック（30° 拒否）を止めた。
	 *        元のコードは消さない。
	 */
	//if (!IsMainFaceWithinTolerance(Anchor.Normal))
	//{
	//	return FString::Printf(TEXT("拒绝应用：%s"), *MainFaceCheckRejectText());
	//}
	// 2026.11.27 李奕勋 end
	// 2026.11.25 Lee end

	UClass* HoldClass = ResolveHoldClass();
	if (!HoldClass)
	{
		return TEXT("BP_ClimbHold 蓝图缺失，禁止生成替代 Actor；请确认 /Game/Maps/ClimbSample/BP_ClimbHold 存在");
	}

	AActor* ExistingHold = EditTarget.Get();

	// 2026.12.05 李奕勋 start
	// 装飾用モデルや未有効衝突のメッシュは烘焙・貼附ソースとしてトランザクション前に拒否する
	UPrimitiveComponent* RawAttach = AttachOverride.IsValid() ? AttachOverride.Get() : Anchor.Component.Get();
	if (IsDecorationComponent(RawAttach))
	{
		const FString RejectMessage = TEXT("已拒绝应用：目标为装饰用模型，装饰用模型不可布置抓点");
		LastNoticeMessage = RejectMessage;
		UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("ApplyHold rejected: %s"), *RejectMessage);
		NotifyChanged();
		return RejectMessage;
	}
	// 2026.12.05 李奕勋 end

	// 2026.12.02 李奕勋 start
	// 烘焙ソースはトランザクション開始前に解決・検証する。
	// 無効ソースのまま生成・移動・脱附まで進むと、旧約定の抓点が移動したうえで
	// 旧生成面が元位置に残り、まだ掴めてしまう。そのため一切の変更前に拒否し、
	// プレビューを保持したままパネルへ理由を返す
	UStaticMeshComponent* SelectedRock = ResolveBakeRock(ExistingHold);
	if (!SelectedRock || !IsValid(SelectedRock) || SelectedRock->GetStaticMesh() == nullptr)
	{
		const FString RejectMessage = TEXT("已拒绝应用：无有效贴附静态网格（请先「拾取贴附岩体」或点击目标岩面后再应用）");
		UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("ApplyHold rejected: %s"), *RejectMessage);
		return RejectMessage;
	}
	// 2026.12.02 李奕勋 end

	// 2026.12.05 李奕勋 start
	if (!SelectedRock->IsCollisionEnabled()
		|| (SelectedRock->GetOwner() && !SelectedRock->GetOwner()->GetActorEnableCollision()))
	{
		const FString RejectMessage = TEXT("已拒绝应用：目标静态网格未启用碰撞，不可布置抓点");
		LastNoticeMessage = RejectMessage;
		UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("ApplyHold rejected: %s"), *RejectMessage);
		NotifyChanged();
		return RejectMessage;
	}
	// 2026.12.05 李奕勋 end

	// 2026.12.05 李奕勋 start
	// 適用の前に、レベルの他の抓点がみんな抓握平面（固定 X）を持つようにする（済みなら何もしない）。
	// 平面 X は保存済みの値から決まるため、この抓点の烘焙は既存の平面と同じ X へ投影される。
	// この抓点がレベルの最初の抓点なら、烘焙時にこの抓点の裁切結果から平面 X が決まる
	// 2026.12.05 李奕勋 start
	// 既存抓点が失效区块（同層にマーカー不在）を参照する場合は、一切の変更前に拒否して旧面を保持する
	if (ExistingHold)
	{
		const TOptional<FGuid> ExistingBlockId = LeeClimbSurfaceBake::ReadHoldBlockId(ExistingHold);
		if (ExistingBlockId.IsSet() && ExistingBlockId->IsValid()
			&& !LeeClimbSurfaceBake::FindGripBlockMarker(World->GetCurrentLevel(), *ExistingBlockId))
		{
			const FString RejectMessage = FString::Printf(
				TEXT("已拒绝应用：抓点引用的区块 %s 缺少标记，已保留原烘焙面；请先修复区块标记或转移抓点"),
				*ExistingBlockId->ToString());
			LastNoticeMessage = RejectMessage;
			UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("ApplyHold rejected: %s"), *RejectMessage);
			NotifyChanged();
			return RejectMessage;
		}
	}
	// 2026.12.05 李奕勋 end
	EnsureLevelGripPlane();
	// 2026.12.05 李奕勋 end

	FScopedTransaction Transaction(
		TEXT("SplitClimbMapEditor"),
		NSLOCTEXT("SplitClimbMapEditor", "ApplyHoldTransaction", "SplitClimb 抓点 应用"),
		ExistingHold);

	AActor* HoldActor = nullptr;
	if (ExistingHold)
	{
		HoldActor = ExistingHold;
		HoldActor->Modify();
		if (UPrimitiveComponent* RootComp = Cast<UPrimitiveComponent>(HoldActor->GetRootComponent()))
		{
			RootComp->Modify();
			RootComp->SetWorldTransform(PreviewTransform);
		}
		else
		{
			HoldActor->SetActorTransform(PreviewTransform);
		}
	}
	else
	{
		HoldActor = GEditor->AddActor(World->GetCurrentLevel(), HoldClass, PreviewTransform, /*bSilent*/ true, RF_Transactional, /*bSelectActor*/ false);
		if (!HoldActor)
		{
			return TEXT("抓点生成失败");
		}
	}

	// 标签更新
	HoldActor->Modify();
	HoldActor->Tags.Remove(LeeMapEditor::HoldStrongTag);
	HoldActor->Tags.Remove(LeeMapEditor::HoldWeakTag);
	HoldActor->Tags.AddUnique(GetCurrentHoldTag());

	// 2026.12.05 李奕勋 start
	// 新規抓点は生成後・烘焙前に活動区块の GUID を書き込む（既存抓点の所属は変更しない）。
	// 活動区块が失效している場合は GetActiveGripBlockId が既定へ読み替えるため、タグは付かない
	if (!ExistingHold)
	{
		LeeClimbSurfaceBake::SetHoldBlockId(HoldActor, GetActiveGripBlockId());
	}
	// 2026.12.05 李奕勋 end

	// 盒体全尺寸（SetBoxExtent 使用半尺寸）
	if (UBoxComponent* BoxComp = Cast<UBoxComponent>(HoldActor->GetRootComponent()))
	{
		BoxComp->Modify();
		BoxComp->SetBoxExtent(Size * 0.5, true);
		// 2026.12.01 李奕勋 start
		// 新体系：盒体只做圈选与标记，攀爬查询（Climbable）改由烘焙后的真实岩面负责。
		// 应用时把盒体对 Climbable 统一设为 Ignore（旧约定的 Block 不再保留）。
		// 元のコードは消さない
		//（旧コードでは SetBoxExtent のみで、応答は BP 側の既定に任せていた）
		BoxComp->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Ignore);
		// 2026.12.01 李奕勋 end
	}

	// 附着到命中的岩体组件（或悬空）
	UPrimitiveComponent* AttachTarget = AttachOverride.IsValid() ? AttachOverride.Get() : Anchor.Component.Get();
	if (AttachTarget)
	{
		HoldActor->AttachToComponent(AttachTarget, FAttachmentTransformRules::KeepWorldTransform);
	}
	else if (HoldActor->GetRootComponent() && HoldActor->GetRootComponent()->GetAttachParent())
	{
		HoldActor->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	}

	// 2026.12.01 李奕勋 start
	// 真实岩面の確定と烘焙：正規入口のソースはユーザーが明示拾取・貼面で
	// 実際に選んだ静的メッシュコンポーネントのみ（ResolveBakeRock）。
	// 無効ソース時は Bake を呼ばず変更前に拒否し、旧生成面の残留を防ぐ
	// 元のコードは消さない
	//FString BakeMessage;
	//if (UStaticMeshComponent* SelectedRock = ResolveBakeRock(HoldActor))
	//{
	//	if (LeeClimbSurfaceBake::Bake(HoldActor, SelectedRock, BakeMessage))
	//	{
	//		UE_LOG(LogLeeSplitClimbMapEditor, Log, TEXT("ApplyHold bake ok: %s"), *BakeMessage);
	//	}
	//	else
	//	{
	//		// 空結果・拒否は握り潰さず適用メッセージとログの両方へ出す
	//		UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("ApplyHold bake failed: %s"), *BakeMessage);
	//	}
	//}
	//else
	//{
	//	// 無効ソースは変更前に拒否する（旧生成面の残留を防ぐ）。適用自体は成立させる
	//	BakeMessage = TEXT("已拒绝：无有效贴附静态网格（请先「拾取贴附岩体」或点击目标岩面后再应用）");
	//	UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("ApplyHold bake rejected: %s"), *BakeMessage);
	//}
	// 2026.12.02 李奕勋 start
	// ソースはトランザクション前に検証済みの SelectedRock をそのまま再利用する（再解析しない）
	FString BakeMessage;
	if (LeeClimbSurfaceBake::Bake(HoldActor, SelectedRock, BakeMessage))
	{
		UE_LOG(LogLeeSplitClimbMapEditor, Log, TEXT("ApplyHold bake ok: %s"), *BakeMessage);
	}
	else
	{
		// Bake 側がソースを拒否した場合（例：LOD0 データ欠損）は、旧生成面の衝突を
		// 切って旧面を掴めなくする（有効な攀爬面がない状態であることを明示する）
		if (UPrimitiveComponent* OldSurface = LeeClimbSurfaceBake::FindSurface(HoldActor))
		{
			OldSurface->Modify();
			OldSurface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			UE_LOG(LogLeeSplitClimbMapEditor, Warning,
				TEXT("ApplyHold bake failed: old surface collision disabled: %s / %s"),
				*HoldActor->GetName(), *OldSurface->GetName());
		}
		BakeMessage = BakeMessage.IsEmpty()
			? TEXT("烘焙失败：已关闭旧生成面碰撞，请检查贴附岩体后重新应用")
			: FString::Printf(TEXT("%s（已关闭旧生成面碰撞，请检查贴附岩体后重新应用）"), *BakeMessage);
		UE_LOG(LogLeeSplitClimbMapEditor, Warning, TEXT("ApplyHold bake failed: %s"), *BakeMessage);
	}
	// 2026.12.02 李奕勋 end
	// 2026.12.01 李奕勋 end

	const FString ResultMessage = FString::Printf(TEXT("已%s抓点 [%s] %s  尺寸 %.0f x %.0f x %.0f"),
		ExistingHold ? TEXT("修改") : TEXT("生成"),
		*HoldActor->GetName(),
		HoldTagDisplayName(HoldType),
		Size.X, Size.Y, Size.Z);
	// 2026.12.01 李奕勋 start
	// 烘焙結果を適用メッセージへ連結する（成功・失敗の双方をパネルへ表示する）
	FString ResultMessageWithBake = ResultMessage;
	if (!BakeMessage.IsEmpty())
	{
		ResultMessageWithBake += FString::Printf(TEXT("\n攀爬面烘焙：%s"), *BakeMessage);
	}
	// 2026.12.02 李奕勋 start
	// C4702 対応：先行 return で CancelPreview が到達不能になるのを解消する。
	// 関数の出口は単一とし、CancelPreview の後に烘焙結果連結済みメッセージを返す。
	// 元のコードは消さない
	//return ResultMessageWithBake;
	//return ResultMessage;
	//CancelPreview();
	//return ResultMessage;
	CancelPreview();
	// 2026.12.10 Lee start
	// パネルの結果欄が BuildStatusText に上書きされないよう LastActionResult へ保持する
	LastActionResult = ResultMessageWithBake;
	NotifyChanged();
	// 2026.12.10 Lee end
	return ResultMessageWithBake;
	// 2026.12.02 李奕勋 end
	// 2026.12.01 李奕勋 end
}

// 2026.12.10 Lee start
// 普通岩体配置モードは Place Actors / 岩壁素材ウィンドウからのドラッグ配置へ一本化したため廃止。元のコードは消さない
//FString FLeeMapEditorTool::ApplyRock()
//{
//	UWorld* World = GetWorldSafe();
//	if (!World || !World->GetCurrentLevel())
//	{
//		return TEXT("没有可编辑的关卡");
//	}
//	if (!bPreviewActive)
//	{
//		return TEXT("预览未建立，请先在视口中点击岩面");
//	}
//	UStaticMesh* SelectedMesh = RockMesh;
//	if (!SelectedMesh)
//	{
//		return TEXT("未选择岩体网格");
//	}
//
//	FTransform PreviewTransform;
//	if (!ComputePreviewTransform(PreviewTransform))
//	{
//		return TEXT("预览变换无效");
//	}
//
//	AActor* ExistingHold = EditTarget.Get();
//	FScopedTransaction Transaction(
//		TEXT("SplitClimbMapEditor"),
//		NSLOCTEXT("SplitClimbMapEditor", "ApplyRockTransaction", "SplitClimb 岩体 应用"),
//		ExistingHold);
//
//	AStaticMeshActor* RockActor = Cast<AStaticMeshActor>(
//		GEditor->AddActor(World->GetCurrentLevel(), AStaticMeshActor::StaticClass(), PreviewTransform, /*bSilent*/ true, RF_Transactional, /*bSelectActor*/ false));
//	if (!RockActor)
//	{
//		return TEXT("岩体生成失败");
//	}
//
//	if (UStaticMeshComponent* MeshComp = RockActor->GetStaticMeshComponent())
//	{
//		MeshComp->Modify();
//		MeshComp->SetStaticMesh(SelectedMesh);
//	}
//	RockActor->SetMobility(EComponentMobility::Static);
//
//	if (Anchor.Component.IsValid())
//	{
//		RockActor->AttachToComponent(Anchor.Component.Get(), FAttachmentTransformRules::KeepWorldTransform);
//	}
//
//	const FString ResultMessage = FString::Printf(TEXT("已生成岩体 %s（%s）"),
//		*RockActor->GetName(),
//		*SelectedMesh->GetName());
//
//	CancelPreview();
//	return ResultMessage;
//}
// 2026.12.10 Lee end

// 2026.12.05 李奕勋 start
/** @brief 選択したメッシュをプレビューの姿勢で配置し、装飾として衝突を無効にする。 */
FString FLeeMapEditorTool::ApplyDecoration()
{
	UWorld* World = GetWorldSafe();
	if (!World || !World->GetCurrentLevel())
	{
		return TEXT("没有可编辑的关卡");
	}
	if (!bPreviewActive)
	{
		return TEXT("预览未建立，请先在视口中点击岩面");
	}
	UStaticMesh* SelectedMesh = DecorationMesh;
	if (!SelectedMesh)
	{
		LastNoticeMessage = TEXT("未选择装饰用静态网格");
		NotifyChanged();
		return LastNoticeMessage;
	}

	FTransform PreviewTransform;
	if (!ComputePreviewTransform(PreviewTransform))
	{
		return TEXT("预览变换无效");
	}

	FScopedTransaction Transaction(
		TEXT("SplitClimbMapEditor"),
		NSLOCTEXT("SplitClimbMapEditor", "ApplyDecorationTransaction", "SplitClimb 装饰模型 应用"),
		nullptr);

	AStaticMeshActor* DecorActor = Cast<AStaticMeshActor>(
		GEditor->AddActor(World->GetCurrentLevel(), AStaticMeshActor::StaticClass(), PreviewTransform, /*bSilent*/ true, RF_Transactional, /*bSelectActor*/ false));
	if (!DecorActor)
	{
		return TEXT("装饰模型生成失败");
	}

	DecorActor->Modify();
	DecorActor->SetMobility(EComponentMobility::Static);
	DecorActor->Tags.AddUnique(LeeMapEditor::DecorationTag);
	DecorActor->SetActorLabel(FString::Printf(TEXT("Decor_%s"), *SelectedMesh->GetName()));

	if (UStaticMeshComponent* MeshComp = DecorActor->GetStaticMeshComponent())
	{
		MeshComp->Modify();
		MeshComp->SetStaticMesh(SelectedMesh);
		MeshComp->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MeshComp->SetCollisionResponseToAllChannels(ECR_Ignore);
		MeshComp->SetGenerateOverlapEvents(false);
		MeshComp->CanCharacterStepUpOn = ECB_No;
		MeshComp->SetCanEverAffectNavigation(false);
		MeshComp->ComponentTags.AddUnique(LeeMapEditor::DecorationTag);
	}
	DecorActor->SetActorEnableCollision(false);
	// 2026.12.11 Lee start
	// 4 分類管理でも装飾として集計・選択できるよう SplitClimbKind=Decoration タグを付与する（衝突設定は上で確定済み）
	LeeMeshKind::SetKind(*DecorActor, LeeMeshKind::EKind::Decoration, /*bApplyDefaultCollision*/ false);
	// 2026.12.11 Lee end

	if (Anchor.Component.IsValid())
	{
		DecorActor->AttachToComponent(Anchor.Component.Get(), FAttachmentTransformRules::KeepWorldTransform);
	}

	const FString ResultMessage = FString::Printf(
		TEXT("已生成装饰模型 %s（%s，无碰撞，不可布置抓点）"),
		*DecorActor->GetActorLabel(),
		*SelectedMesh->GetName());

	CancelPreview();
	LastNoticeMessage = ResultMessage;
	// 2026.12.10 Lee start
	LastActionResult = ResultMessage;
	// 2026.12.10 Lee end
	NotifyChanged();
	return ResultMessage;
}
// 2026.12.05 李奕勋 end

/** @brief 既存の姿勢と寸法を読み込み、元のアクタを対象に調整を開始する。 */
FString FLeeMapEditorTool::StartEditHold(AActor* InHoldActor)
{
	if (!InHoldActor || !IsHoldActor(InHoldActor))
	{
		return TEXT("选中的 Actor 不是抓点");
	}

	UPrimitiveComponent* RootComp = Cast<UPrimitiveComponent>(InHoldActor->GetRootComponent());
	UBoxComponent* BoxComp = Cast<UBoxComponent>(RootComp);
	if (!RootComp || !BoxComp)
	{
		return TEXT("抓点缺少盒体组件，无法编辑");
	}

	EditTarget = InHoldActor;

	// タグから強弱を読み込む
	if (InHoldActor->Tags.Contains(LeeMapEditor::HoldWeakTag))
	{
		HoldType = LeeMapEditor::ELeeHoldType::Weak;
	}
	else if (InHoldActor->Tags.Contains(LeeMapEditor::HoldStrongTag))
	{
		HoldType = LeeMapEditor::ELeeHoldType::Strong;
	}

	// 現在の盒体の実寸法（スケール適用後）を引き継ぐ
	Size = BoxComp->GetScaledBoxExtent() * 2.0;

	// 姿勢からアンカー（面・法線・接線・回転角）を復元する。
	// 親のない旧独立抓点を勝手に岩面へ吸附してはいけない：貼り付け先はユーザーが明示選択する
	const FQuat RootQuat = RootComp->GetComponentQuat();
	const FVector AxisN = RootQuat.GetAxisY();
	const FVector Center = RootComp->GetComponentLocation();

	Anchor.Reset();
	Anchor.Normal = AxisN;
	// 2026.12.01 李奕勋 start
	// 編集読み出しは盒体中心を面上基準点とする新約定に統一する。
	// アンカー＝盒体中心で適用式に半厚を再加算しないため、旧約定（盒底貼面）で
	// 作られた点も無編集の再適用で同一位置に戻る（冪等）。新規選面時は
	// アンカーが岩面上の点そのものになるため、盒体中心が岩面に乗る
	// 元のコードは消さない
	//Anchor.Point = Center - AxisN * (Size.Y * 0.5);
	Anchor.Point = Center;
	// 2026.12.01 李奕勋 end
	Anchor.Component = Cast<UPrimitiveComponent>(RootComp->GetAttachParent());
	// 2026.11.27 李奕勋 start
	// 既存抓点の編集読み出しは常に抓点基準：近水平面でも右手系の面内基底を使う（明示的に true）
	//Anchor.RecomputeAxes();←元のコードは消さない
	Anchor.RecomputeAxes(true);
	// 2026.11.27 李奕勋 end

	OffsetU = 0.0;
	OffsetV = 0.0;
	OffsetN = 0.0;
	ValidatedSurfacePoint = Anchor.Point;
	ValidOffsetU = 0.0;
	ValidOffsetV = 0.0;
	AttachOverride = Anchor.Component;

	// 既存回転角を接線系へ復元
	const FVector AxisXBox = RootQuat.GetAxisX();
	const double CosAngle = FVector::DotProduct(AxisXBox, Anchor.AxisU);
	// 2026.11.27 李奕勋 start
	// プレビュー側は U' = U cosθ - V sinθ で回すため、盒体ローカル X と V の内積は -sinθ に一致する。
	// 既存インスタンスから AngleDeg を読み戻すときは符号を反転し、再適用しても同じ姿勢に戻るようにする
	//const double SinAngle = FVector::DotProduct(AxisXBox, Anchor.AxisV);
	const double SinAngle = -FVector::DotProduct(AxisXBox, Anchor.AxisV);
	// 2026.11.27 李奕勋 end
	AngleDeg = FMath::UnwindDegrees(FMath::RadiansToDegrees(FMath::Atan2(SinAngle, CosAngle)));

	bPreviewActive = true;
	bDragging = false;
	EditTargetOriginalTransform = RootComp->GetComponentTransform();
	LastCheck.bRan = false;
	RefreshMeasurements();
	NotifyChanged();

	return FString::Printf(TEXT("已载入抓点 %s（%s %.0f x %.0f x %.0f），调整后点击应用"),
		*InHoldActor->GetActorLabel(),
		HoldTagDisplayName(HoldType),
		Size.X, Size.Y, Size.Z);
}

/** @brief 近傍と手動指定の測定方式を切り替える。 */
void FLeeMapEditorTool::SetRefMode(LeeMapEditor::ELeeRefMode InMode)
{
	RefMode = InMode;
	RefreshMeasurements();
	NotifyChanged();
}

// 2026.12.10 Lee start
// 検査は単一モードへ統合したため SetCheckMode を廃止し、RunCheck で盒体設定＋抓握平面の ±X 往復クエリを一括実行する。元のコードは消さない
//void FLeeMapEditorTool::SetCheckMode(LeeMapEditor::ELeeCheckMode InMode)
//{
//	CheckMode = InMode;
//	LastCheck.bRan = false;
//	NotifyChanged();
//}
//
//const LeeMapEditor::FLeeCheckResult& FLeeMapEditorTool::RunCheck()
//{
//	... (旧 3 モード分岐は下へ統合)
//}
/** @brief 現在の設定と登攀面の判定を調べ、直近の検査結果を更新する。 */
const LeeMapEditor::FLeeCheckResult& FLeeMapEditorTool::RunCheck()
{
	FTransform FocusTransform;
	if (!GetFocusTransform(FocusTransform))
	{
		LastCheck = LeeMapEditor::FLeeCheckResult();
		LastCheck.bRan = false;
		LastCheck.Detail = TEXT("预览未建立，请先点击岩面建立预览或从列表载入抓点");
		return LastCheck;
	}

	UWorld* World = GetWorldSafe();
	if (!World)
	{
		LastCheck = LeeMapEditor::FLeeCheckResult();
		LastCheck.Detail = TEXT("没有可查询的关卡世界");
		return LastCheck;
	}

	LastCheck = LeeMapEditor::FLeeCheckResult();
	LastCheck.bRan = true;

	AActor* FocusActor = EditTarget.Get();
	const UBoxComponent* SelfBox = FocusActor ? Cast<UBoxComponent>(FocusActor->GetRootComponent()) : nullptr;
	FString ConfigLine;
	bool bConfigOk = true;
	if (SelfBox)
	{
		const bool bQueryOnly = (SelfBox->GetCollisionEnabled() == ECollisionEnabled::QueryOnly);
		const ECollisionResponse ClimbableResponse = SelfBox->GetCollisionResponseToChannel(ECC_GameTraceChannel1);
		const ECollisionResponse PawnResponse = SelfBox->GetCollisionResponseToChannel(ECC_Pawn);
		bConfigOk = bQueryOnly && (ClimbableResponse == ECR_Ignore) && (PawnResponse == ECR_Ignore);
		ConfigLine = FString::Printf(TEXT("盒体配置：CollisionEnabled=%s，Climbable=%s（应为 Ignore），Pawn=%s（应为 Ignore）\n"),
			bQueryOnly ? TEXT("QueryOnly") : TEXT("非 QueryOnly"),
			CollisionResponseName(ClimbableResponse),
			CollisionResponseName(PawnResponse));
	}
	else
	{
		ConfigLine = TEXT("盒体配置：抓点尚未应用，请先应用或载入已有抓点\n");
	}

	RunGripPlaneCheck(ConfigLine, bConfigOk);
	return LastCheck;
}
// 2026.12.10 Lee end

// 2026.12.05 李奕勋 start
/** @brief 焼き込み済みの三角形から衝突確認に使う代表点を抽出する。 */
bool FLeeMapEditorTool::CollectGripPlaneSamplePoints(UProceduralMeshComponent*& OutPlane, TArray<FVector>& OutSamplePoints) const
{
	OutPlane = nullptr;
	OutSamplePoints.Reset();

	// 検査対象は編集中の既存抓点（未適用のプレビューには平面が無い）
	AActor* FocusActor = EditTarget.Get();
	if (!IsValid(FocusActor))
	{
		return false;
	}

	UProceduralMeshComponent* Plane = LeeClimbSurfaceBake::FindPlane(FocusActor);
	OutPlane = Plane;
	if (!Plane)
	{
		return false;
	}

	// 登録済み・クエリ有効・Climbable を Block する平面の、保存済みの実頂点だけを使う
	TArray<FVector> WorldVertices;
	if (!LeeClimbSurfaceBake::ReadPlaneWorldTriangles(FocusActor, WorldVertices))
	{
		return false;
	}

	const int32 NumTriangles = WorldVertices.Num() / 3;
	const int32 NumSamples = FMath::Min(GripPlaneCheckMaxSamples, NumTriangles);
	for (int32 SampleIndex = 0; SampleIndex < NumSamples; ++SampleIndex)
	{
		// 三角形全体から等間隔に選ぶ（先頭に偏らない）
		const int32 TriangleIndex = (SampleIndex * NumTriangles) / NumSamples;
		const FVector& VertexA = WorldVertices[TriangleIndex * 3];
		const FVector& VertexB = WorldVertices[TriangleIndex * 3 + 1];
		const FVector& VertexC = WorldVertices[TriangleIndex * 3 + 2];
		OutSamplePoints.Add((VertexA + VertexB + VertexC) / 3.0);
	}

	// 盒体中心（YZ）に最も近い代表点を先頭へ移す。外側逆引きはこの点を使う
	const FVector BoxCenter = FocusActor->GetActorLocation();
	int32 NearestIndex = 0;
	double NearestDistanceSq = TNumericLimits<double>::Max();
	for (int32 SampleIndex = 0; SampleIndex < OutSamplePoints.Num(); ++SampleIndex)
	{
		const double DeltaY = OutSamplePoints[SampleIndex].Y - BoxCenter.Y;
		const double DeltaZ = OutSamplePoints[SampleIndex].Z - BoxCenter.Z;
		const double DistanceSq = DeltaY * DeltaY + DeltaZ * DeltaZ;
		if (DistanceSq < NearestDistanceSq)
		{
			NearestDistanceSq = DistanceSq;
			NearestIndex = SampleIndex;
		}
	}
	if (NearestIndex > 0)
	{
		Swap(OutSamplePoints[0], OutSamplePoints[NearestIndex]);
	}
	return OutSamplePoints.Num() > 0;
}

/** @brief 代表点に対して両側から判定し、対象の面と遮蔽物を区別する。 */
void FLeeMapEditorTool::RunGripPlaneCheck(const FString& InConfigLine, const bool bInConfigOk)
{
	UWorld* World = GetWorldSafe();
	if (!World)
	{
		LastCheck.Detail = TEXT("没有可查询的关卡世界");
		return;
	}

	UProceduralMeshComponent* Plane = nullptr;
	TArray<FVector> SamplePoints;
	if (!CollectGripPlaneSamplePoints(Plane, SamplePoints))
	{
		LastCheck.bSuccess = false;
		LastCheck.Detail = FString::Printf(TEXT("Climbable 查询：%s\n%s"),
			Plane
				? TEXT("该抓点的抓握平面没有三角形（空结果），角色无法在此抓握")
				: TEXT("未找到该抓点的抓握平面（未应用或未迁移）。请重新应用，或运行 splitclimb.BakeClimbSurfaces"),
			*InConfigLine);
		return;
	}

	// 平面の X は生成面コンポーネントの実測の位置から取る（局所頂点の X はすべて 0）
	const double PlaneX = Plane->GetComponentTransform().GetTranslation().X;
	const FCollisionQueryParams QueryParams = MakeTraceParams(/*bTraceComplex*/ true);

	// 2026.12.05 李奕勋 start
	// 対象抓点の所属区块（分類と表示に使う）。表示名は同層マーカーで検証する
	AActor* CheckOwner = Plane->GetOwner();
	const TOptional<FGuid> TargetBlockId = CheckOwner ? LeeClimbSurfaceBake::ReadHoldBlockId(CheckOwner) : TOptional<FGuid>();
	ULevel* CheckLevel = World->GetCurrentLevel();
	// 2026.12.10 Lee start
	// 共通ヘルパー FormatGripBlockLabel へ集約する。元のコードは消さない
	//FString TargetBlockText;
	//if (!TargetBlockId.IsSet())
	//{
	//	TargetBlockText = TEXT("默认");
	//}
	//else if (const ATargetPoint* TargetMarker = LeeClimbSurfaceBake::FindGripBlockMarker(CheckLevel, TargetBlockId.GetValue()))
	//{
	//	TargetBlockText = TargetMarker->GetActorLabel();
	//}
	//else
	//{
	//	TargetBlockText = FString::Printf(TEXT("区块 %s（失效）"), *TargetBlockId->ToString());
	//}
	const FString TargetBlockText = FormatGripBlockLabel(CheckLevel, TargetBlockId);
	FString CenterFrontHitText;
	FString CenterBackHitText;
	// 2026.12.10 Lee end
	// 2026.12.05 李奕勋 end

	int32 SelfCount = 0;
	int32 SamePlaneCount = 0;
	// 2026.12.05 李奕勋 start
	int32 OtherBlockCount = 0; //!< 同 X でも別区块の面に先に当たった数（有効な目標命中には数えない）
	// 2026.12.05 李奕勋 end
	int32 OtherCount = 0;
	int32 MissCount = 0;
	int32 FirstFailureSample = INDEX_NONE;
	FString FirstFailure;
	const int32 NumSamples = SamplePoints.Num();
	for (int32 SampleIndex = 0; SampleIndex < NumSamples; ++SampleIndex)
	{
		const FVector& SamplePoint = SamplePoints[SampleIndex];
		for (int32 Side = 0; Side < 2; ++Side)
		{
			// Side 0：プレイヤー側（-X）から +X へ、Side 1：反対側（+X）から -X へ。
			// どちらも平面の手前 100 cm から始め、平面を 1 cm 越えて止める
			const double SideSign = (Side == 0) ? -1.0 : 1.0;
			const FVector TraceStart = SamplePoint + FVector(SideSign * GripPlaneCheckClearanceCm, 0.0, 0.0);
			const FVector TraceEnd = SamplePoint - FVector(SideSign * GripPlaneCheckPenetrationCm, 0.0, 0.0);

			FHitResult PlaneHit;
			World->LineTraceSingleByChannel(PlaneHit, TraceStart, TraceEnd, ECC_GameTraceChannel1, QueryParams);

			const ELeeGripPlaneHitKind HitKind = ClassifyGripPlaneHit(PlaneHit, Plane, PlaneX, TargetBlockId);
			switch (HitKind)
			{
				case ELeeGripPlaneHitKind::Self:
					++SelfCount;
					break;
				case ELeeGripPlaneHitKind::SamePlane:
					++SamePlaneCount;
					break;
				// 2026.12.05 李奕勋 start
				case ELeeGripPlaneHitKind::OtherBlock:
					++OtherBlockCount;
					break;
				// 2026.12.05 李奕勋 end
				case ELeeGripPlaneHitKind::Other:
					++OtherCount;
					break;
				default:
					++MissCount;
					break;
			}

			// 2026.12.10 Lee start
			// 代表点 0（盒中心最寄り）の往復先頭命中を記録し、旧「外側逆引き」の情報を 1 回の検査へ統合する
			if (SampleIndex == 0)
			{
				if (Side == 0)
				{
					CenterFrontHitText = DescribeGripPlaneHit(PlaneHit, HitKind, CheckLevel);
				}
				else
				{
					CenterBackHitText = DescribeGripPlaneHit(PlaneHit, HitKind, CheckLevel);
				}
			}
			// 2026.12.10 Lee end

			// 最初に問題になったクエリを記録する（代表点の番号・側・最初の命中）
			if (HitKind != ELeeGripPlaneHitKind::Self && HitKind != ELeeGripPlaneHitKind::SamePlane && FirstFailureSample == INDEX_NONE)
			{
				FirstFailureSample = SampleIndex;
				FirstFailure = FString::Printf(TEXT("代表点 %d 的 %s：%s"),
					SampleIndex, (Side == 0) ? TEXT("-X → +X") : TEXT("+X → -X"), *DescribeGripPlaneHit(PlaneHit, HitKind, CheckLevel));
			}
		}
	}

	// 2026.12.05 李奕勋 start
	//const bool bAllOnPlane = (OtherCount == 0 && MissCount == 0);
	// OtherBlock は命中数には数えるが、目標区块の有効命中としては扱わない（成功判定に含めない）
	const bool bAllOnPlane = (OtherBlockCount == 0 && OtherCount == 0 && MissCount == 0);
	// 2026.12.05 李奕勋 end
	//LastCheck.HitCount = SelfCount + SamePlaneCount + OtherCount;
	LastCheck.HitCount = SelfCount + SamePlaneCount + OtherBlockCount + OtherCount;
	LastCheck.bSelfHit = (SelfCount > 0);
	LastCheck.bSuccess = bAllOnPlane && bInConfigOk;
	if (bAllOnPlane)
	{
		LastCheck.FirstHitName = Plane->GetOwner() ? Plane->GetOwner()->GetActorLabel() : TEXT("抓握平面");
	}
	// 2026.12.10 Lee start
	// 代表点 0 の往復先頭命中も併記して 1 回の検査で全確認を完結させる。元のコードは消さない
	//LastCheck.Detail = FString::Printf(TEXT("Climbable 查询（目标区块：%s，平面 X = %.2f，沿 ±X，%d 个代表点 × 2 方向）：%s\n自身平面 %d，同平面其他抓点 %d，其他区块 %d，非平面 %d，无命中 %d\n%s%s"),
	//	*TargetBlockText, PlaneX, NumSamples,
	//	bAllOnPlane ? TEXT("全部命中目标区块的抓握平面，攀爬查询有效") : TEXT("存在未落在目标区块抓握平面上的查询，请重新应用或重烘焙"),
	//	SelfCount, SamePlaneCount, OtherBlockCount, OtherCount, MissCount,
	//	*InConfigLine,
	//	FirstFailureSample == INDEX_NONE ? TEXT("") : *FString::Printf(TEXT("首个问题：%s\n"), *FirstFailure));
	LastCheck.Detail = FString::Printf(TEXT("Climbable 检查（目标区块：%s，平面 X = %.2f，%d 个代表点 × ±X）：%s\n中心反查：玩家侧(-X→+X) %s；反侧(+X→-X) %s\n统计：自身平面 %d，同区块其他抓点 %d，其他区块 %d，非平面 %d，无命中 %d\n%s%s"),
		*TargetBlockText, PlaneX, NumSamples,
		bAllOnPlane ? TEXT("全部命中目标区块的抓握平面") : TEXT("存在未落在目标区块抓握平面上的查询，请重新应用或重烘焙"),
		*CenterFrontHitText, *CenterBackHitText,
		SelfCount, SamePlaneCount, OtherBlockCount, OtherCount, MissCount,
		*InConfigLine,
		FirstFailureSample == INDEX_NONE ? TEXT("") : *FString::Printf(TEXT("首个问题：%s\n"), *FirstFailure));
	// 2026.12.10 Lee end
}

// 2026.12.10 Lee start
// RunGripPlaneReverseProbe / RunReverseProbe は RunGripPlaneCheck（RunCheck）へ統合したため廃止。元のコードは消さない
//void FLeeMapEditorTool::RunGripPlaneReverseProbe() { ... }
//const LeeMapEditor::FLeeCheckResult& FLeeMapEditorTool::RunReverseProbe() { ... }
// 2026.12.10 Lee end

/** @brief 編集ワールドからホールドに該当するアクタを列挙する。 */
TArray<AActor*> FLeeMapEditorTool::CollectHoldActors()
{
	TArray<AActor*> Result;
	UWorld* World = GetWorldSafe();
	ULevel* Level = World ? World->GetCurrentLevel() : nullptr;
	if (!Level)
	{
		return Result;
	}

	for (AActor* Actor : Level->Actors)
	{
		if (!Actor || Actor->IsPendingKillPending() || Actor->HasAnyFlags(RF_ArchetypeObject | RF_ClassDefaultObject))
		{
			continue;
		}
		// タグのみでは装飾岩も混入するため、実際の抓点クラス＋盒体コンポーネントで判定する
		if (IsHoldActor(Actor))
		{
			Result.AddUnique(Actor);
		}
	}
	return Result;
}

/** @brief 指定したホールドをビューポートで確認できるようにする。 */
void FLeeMapEditorTool::LocateHold(AActor* InHoldActor)
{
	if (!InHoldActor)
	{
		return;
	}
	GEditor->SelectActor(InHoldActor, true, true);
	const FBox Bounds = InHoldActor->GetComponentsBoundingBox(/*bNonColliding*/ true);
	if (!Bounds.IsValid)
	{
		return;
	}
	for (FLevelEditorViewportClient* ViewportClient : GEditor->GetLevelViewportClients())
	{
		if (ViewportClient)
		{
			ViewportClient->FocusViewportOnBox(Bounds, /*bInstant*/ true);
		}
	}
}

/** @brief ホールドのブループリントを読み込み、生成可能なアクタクラスか確かめる。 */
UClass* FLeeMapEditorTool::ResolveHoldClass()
{
	if (!HoldBlueprint)
	{
		HoldBlueprint = LoadObject<UBlueprint>(nullptr, *LeeMapEditor::HoldBlueprintPath);
	}

	UClass* GeneratedClass = nullptr;
	if (HoldBlueprint && HoldBlueprint->GeneratedClass)
	{
		UClass* CandidateClass = HoldBlueprint->GeneratedClass.Get();
		if (!CandidateClass->HasAnyClassFlags(CLASS_Abstract)
			&& CandidateClass->IsChildOf(AActor::StaticClass()))
		{
			GeneratedClass = CandidateClass;
		}
	}
	bUsingFallbackHoldClass = (GeneratedClass == nullptr);
	return GeneratedClass;
}

// 2026.12.10 Lee start
/** @brief ホールドの所属タグを一覧用のブロック名へ変換する。 */
FString FLeeMapEditorTool::GetHoldBlockDisplayName(const AActor* InHoldActor) const
{
	if (!InHoldActor)
	{
		return TEXT("-");
	}
	UWorld* World = GetWorldSafe();
	ULevel* Level = World ? World->GetCurrentLevel() : InHoldActor->GetLevel();
	return FormatGripBlockLabel(Level, LeeClimbSurfaceBake::ReadHoldBlockId(InHoldActor));
}
// 2026.12.10 Lee end

/** @brief 選択、プレビューと編集状態をパネルの説明文にまとめる。 */
FString FLeeMapEditorTool::BuildStatusText()
{
	ResolveHoldClass();

	FString StatusText;
	StatusText += bModeActive ? TEXT("工具状态：已启用（视口放置模式）\n") : TEXT("工具状态：已停用\n");
	// 2026.12.05 李奕勋 start
	// 2026.12.10 Lee start
	// 普通岩体配置モード廃止および重複していた現在寸法行を除去する。元のコードは消さない
	//switch (PlacementKind)
	//{
	//	case LeeMapEditor::ELeePlacementKind::Hold:
	//		StatusText += FString::Printf(TEXT("放置类型：抓点 %s\n当前尺寸（宽×厚×高）：%.0f × %.0f × %.0f cm\n"),
	//			HoldTagDisplayName(HoldType), Size.X, Size.Y, Size.Z);
	//		break;
	//	case LeeMapEditor::ELeePlacementKind::Rock:
	//		StatusText += FString::Printf(TEXT("放置类型：岩体 %s\n"),
	//			RockMesh ? *RockMesh->GetName() : TEXT("（未选择网格）"));
	//		break;
	//	case LeeMapEditor::ELeePlacementKind::Decoration:
	//		StatusText += FString::Printf(TEXT("放置类型：装饰模型 %s（无碰撞，不可布置抓点）\n"),
	//			DecorationMesh ? *DecorationMesh->GetName() : TEXT("（未选择网格）"));
	//		break;
	//	default:
	//		break;
	//}
	switch (PlacementKind)
	{
		case LeeMapEditor::ELeePlacementKind::Hold:
			StatusText += FString::Printf(TEXT("放置类型：抓点（%s）\n"), HoldTagDisplayName(HoldType));
			break;
		case LeeMapEditor::ELeePlacementKind::Decoration:
			StatusText += FString::Printf(TEXT("放置类型：装饰模型 %s（无碰撞，不可布置抓点）\n"),
				DecorationMesh ? *DecorationMesh->GetName() : TEXT("（未选择网格）"));
			break;
		default:
			break;
	}
	// 2026.12.10 Lee end
	// 2026.12.05 李奕勋 end

	FString AttachName = TEXT("无（自动贴附命中岩面）");
	UPrimitiveComponent* AttachComp = AttachOverride.IsValid() ? AttachOverride.Get() : (Anchor.bValid ? Anchor.Component.Get() : nullptr);
	if (AttachComp)
	{
		AttachName = AttachComp->GetOwner()
			? FString::Printf(TEXT("%s / %s%s"),
				*AttachComp->GetOwner()->GetActorLabel(),
				*AttachComp->GetName(),
				AttachOverride.IsValid() ? TEXT("（已锁定）") : TEXT(""))
			: AttachComp->GetName();
	}
	StatusText += FString::Printf(TEXT("贴附岩体：%s\n"), *AttachName);

	StatusText += bPreviewActive ? TEXT("预览：已建立（左键拖动贴面滑动，Esc 取消）\n") : TEXT("预览：无（左键点击岩面建立）\n");
	if (EditTarget.IsValid())
	{
		StatusText += FString::Printf(TEXT("编辑已有实例：%s\n"), *EditTarget->GetActorLabel());
	}
	if (PickMode != LeeMapEditor::ELeePickMode::None)
	{
		const TCHAR* PickHint = TEXT("");
		switch (PickMode)
		{
			case LeeMapEditor::ELeePickMode::Rock: PickHint = TEXT("请点击视口中的岩体表面"); break;
			case LeeMapEditor::ELeePickMode::Hold: PickHint = TEXT("请点击视口中的抓点"); break;
			// 2026.12.10 Lee start
			// Reference 拾取モード廃止。元のコードは消さない
			//case LeeMapEditor::ELeePickMode::Reference: PickHint = TEXT("请点击视口中的参照抓点"); break;
			// 2026.12.10 Lee end
			// 2026.12.01 李奕勋 start
			// 2026.12.05 李奕勋 start
			// 基準設定は廃止した（RouteBase は定義から外した）。元のコードは消さない
			//case LeeMapEditor::ELeePickMode::RouteBase: PickHint = TEXT("请点击视口中的基准抓点"); break;
			// 2026.12.05 李奕勋 end
			// 2026.12.01 李奕勋 end
			default: break;
		}
		StatusText += FString::Printf(TEXT("拾取模式：%s\n"), PickHint);
	}

	// 2026.11.25 Lee start
	// 主攀爬面チェック：抓点モードかつプレビュー表示中（アンカー有効）に合否を表示する。
	// 不合格文は MainFaceCheckRejectText() の単一ソースから生成する
	// 2026.11.27 李奕勋 start
	/**
	 * @brief 朝向ロック撤回に伴い、パネル状態表示への「抓点朝向检查」行の出力を止めた。
	 *        元のコードは消さない。
	 */
	//if (PlacementKind == LeeMapEditor::ELeePlacementKind::Hold && bPreviewActive && Anchor.bValid)
	//{
	//	if (IsMainFaceWithinTolerance(Anchor.Normal))
	//	{
	//		StatusText += TEXT("抓点朝向检查：通过\n");
	//	}
	//	else
	//	{
	//		StatusText += FString::Printf(TEXT("抓点朝向检查：未通过——%s\n"), *MainFaceCheckRejectText());
	//	}
	//}
	// 2026.11.27 李奕勋 end
	// 2026.11.25 Lee end

	// 2026.12.05 李奕勋 start
	if (!LastNoticeMessage.IsEmpty())
	{
		StatusText += FString::Printf(TEXT("提示：%s\n"), *LastNoticeMessage);
	}
	// 2026.12.05 李奕勋 end

	if (bUsingFallbackHoldClass)
	{
		StatusText += TEXT("抓点蓝图 BP_ClimbHold 缺失：禁止生成替代 Actor，应用不可用；原生岩体放置不受影响\n");
	}
	return StatusText;
}

/** @brief レベルエディタが使用中の編集ワールドを取得する。 */
UWorld* FLeeMapEditorTool::GetWorldSafe() const
{
	UWorld* World = GLevelEditorModeTools().GetWorld();
	if (World && World->IsEditorWorld())
	{
		return World;
	}
	// 2026.12.10 Lee start
	// GetLeeBlockEditorLevelSafe と取得経路を統一し、フォールバックとして EditorWorldContext を参照する
	if (GEditor)
	{
		UWorld* EditorWorld = GEditor->GetEditorWorldContext(/*bEnsureExists*/ false).World();
		if (EditorWorld && EditorWorld->IsEditorWorld())
		{
			return EditorWorld;
		}
	}
	// 2026.12.10 Lee end
	return nullptr;
}

/** @brief レイ上で貼り付けに適した面を探す。 */
bool FLeeMapEditorTool::SurfaceTrace(UWorld* InWorld, const FVector& InStart, const FVector& InDir, FHitResult& OutHit)
{
	if (!InWorld)
	{
		return false;
	}
	FCollisionQueryParams Params = MakeTraceParams(/*bTraceComplex*/ true);
	TArray<AActor*> HoldActors = CollectHoldActors();
	for (AActor* HoldActor : HoldActors)
	{
		Params.AddIgnoredActor(HoldActor);
	}
	if (AActor* EditActor = EditTarget.Get())
	{
		Params.AddIgnoredActor(EditActor);
	}
	// 2026.12.05 李奕勋 start
	if (ULevel* Level = InWorld->GetCurrentLevel())
	{
		for (AActor* Actor : Level->Actors)
		{
			if (IsDecorationActor(Actor))
			{
				Params.AddIgnoredActor(Actor);
			}
		}
	}
	// 2026.12.05 李奕勋 end
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	return InWorld->LineTraceSingleByObjectType(OutHit, InStart, InStart + InDir * LEE_TRACE_RANGE, ObjectParams, Params);
}

// 2026.12.10 Lee start
// 呼び出し元がない旧拾取経路 HoldPickTrace を廃止。元のコードは消さない
//bool FLeeMapEditorTool::HoldPickTrace(UWorld* InWorld, const FVector& InStart, const FVector& InDir, FHitResult& OutHit)
//{
//	if (!InWorld)
//	{
//		return false;
//	}
//	FCollisionQueryParams Params = MakeTraceParams(/*bTraceComplex*/ false);
//	return InWorld->LineTraceSingleByChannel(OutHit, InStart, InStart + InDir * LEE_TRACE_RANGE, ECC_GameTraceChannel1, Params);
//}

// 2026.12.17 Lee start
/** @brief 編集中のビュー中央から指定した X 平面上の位置を求める。 */
TOptional<FVector> FLeeMapEditorTool::GetViewportCenterAtX(double PlaneX) const
{
	FLevelEditorViewportClient* Client = GCurrentLevelEditingViewportClient;
	if (!Client || !Client->Viewport || Client->GetWorld() != GetWorldSafe()) return {};
	const FIntPoint ViewportSize = Client->Viewport->GetSizeXY();
	FVector Origin, Direction;
	bool bOrtho = false;
	if (ViewportSize.X <= 0 || ViewportSize.Y <= 0 ||
		!ComputeViewportRay(Client, Client->Viewport, ViewportSize.X / 2, ViewportSize.Y / 2, Origin, Direction, bOrtho)
		|| FMath::IsNearlyZero(Direction.X)) return {};
	const double Distance = (PlaneX - Origin.X) / Direction.X;
	const FVector Point = Origin + Distance * Direction;
	if ((!bOrtho && Distance <= 0) || Point.ContainsNaN() || Point.GetAbsMax() >= HALF_WORLD_MAX) return {};
	return Point;
}
// 2026.12.17 Lee end

/** @brief 画面上のピクセル位置をワールド空間の始点と方向へ変換する。 */
bool FLeeMapEditorTool::ComputeViewportRay(FEditorViewportClient* InViewportClient, FViewport* InViewport, int32 InX, int32 InY,
	FVector& OutRayStart, FVector& OutRayDir, bool& OutIsOrtho) const
{
	if (!InViewportClient || !InViewport)
	{
		return false;
	}

	FSceneViewFamilyContext ViewFamily(FSceneViewFamily::ConstructionValues(
		InViewport,
		InViewportClient->GetScene(),
		InViewportClient->EngineShowFlags)
		.SetRealtimeUpdate(InViewportClient->IsRealtime()));

	FSceneView* View = InViewportClient->CalcSceneView(&ViewFamily);
	if (!View)
	{
		return false;
	}

	FViewportCursorLocation MouseRay(View, InViewportClient, InX, InY);
	OutRayStart = MouseRay.GetOrigin();
	OutRayDir = MouseRay.GetDirection();
	OutIsOrtho = InViewportClient->IsOrtho();
	if (OutIsOrtho)
	{
		OutRayStart -= LEE_ORTHO_BACKOFF * OutRayDir;
	}
	return !OutRayDir.IsNearlyZero();
}
// 2026.12.10 Lee end

// 2026.12.01 李奕勋 start
/** @brief 掴み用の衝突設定に依存せず、レイと判定箱の交差から最も近い対象を選ぶ。 */
bool FLeeMapEditorTool::PickHoldActorByRay(UWorld* InWorld, const FVector& InStart, const FVector& InDir, AActor*& OutActor, double& OutDist)
{
	OutActor = nullptr;
	if (!InWorld)
	{
		return false;
	}

	// 盒体が Climbable を Block しない新体系でも拾取できるよう、
	// 物理クエリを使わずレイと抓点盒体（OBB）の slab テストで最近接を求める。
	// 対象は IsHoldActor（BP_ClimbHold 生成クラス＋ルート盒体）に限定し、
	// 隣接岩体や装飾岩を誤って拾わない
	double BestDist = TNumericLimits<double>::Max();
	for (AActor* HoldActor : CollectHoldActors())
	{
		const UBoxComponent* BoxComp = Cast<UBoxComponent>(HoldActor ? HoldActor->GetRootComponent() : nullptr);
		if (!BoxComp || !HoldActor->GetWorld() || HoldActor->GetWorld() != InWorld)
		{
			continue;
		}

		// レイを盒体ローカル空間へ変換する（スケール込みの位置変換・スケール除去の方向変換）
		const FTransform BoxTransform = BoxComp->GetComponentTransform();
		const FTransform BoxInverse = BoxTransform.Inverse();
		const FVector LocalStart = BoxInverse.TransformPosition(InStart);
		const FVector LocalEnd = BoxInverse.TransformPosition(InStart + InDir * LEE_TRACE_RANGE);
		const FVector LocalDelta = LocalEnd - LocalStart;

		// 各軸の slab と [0, 1] 区間の重なりから入射 t を求める
		const FVector BoxHalf = BoxComp->GetUnscaledBoxExtent();
		double EnterT = 0.0;
		double ExitT = 1.0;
		bool bIntersects = true;
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			const double DirComp = LocalDelta[Axis];
			const double StartComp = LocalStart[Axis];
			const double HalfComp = BoxHalf[Axis];
			if (FMath::IsNearlyZero(DirComp))
			{
				if (FMath::Abs(StartComp) > HalfComp)
				{
					bIntersects = false;
					break;
				}
				continue;
			}
			double T0 = (-HalfComp - StartComp) / DirComp;
			double T1 = (HalfComp - StartComp) / DirComp;
			if (T0 > T1)
			{
				Swap(T0, T1);
			}
			EnterT = FMath::Max(EnterT, T0);
			ExitT = FMath::Min(ExitT, T1);
			if (EnterT > ExitT)
			{
				bIntersects = false;
				break;
			}
		}

		if (!bIntersects)
		{
			continue;
		}

		// 起点が盒体内部のときは EnterT = 0（距離 0）として扱う
		const double HitDist = EnterT * LEE_TRACE_RANGE;
		if (HitDist < BestDist)
		{
			BestDist = HitDist;
			OutActor = HoldActor;
		}
	}

	if (!OutActor)
	{
		return false;
	}
	OutDist = BestDist;
	return true;
}
// 2026.12.01 李奕勋 end

/** @brief 画面座標をレイに変換して岩面検索とホールド選択を振り分ける。 */
bool FLeeMapEditorTool::TraceFromScreen(FEditorViewportClient* InViewportClient, FViewport* InViewport, int32 InX, int32 InY, bool bPickHolds, FHitResult& OutHit)
{
	UWorld* World = GetWorldSafe();
	if (!World || !InViewportClient || !InViewport)
	{
		return false;
	}

	// 2026.12.10 Lee start
	// ワールドレイ算出を共通ヘルパー ComputeViewportRay へ統一する。元のコードは消さない
	//FSceneViewFamilyContext ViewFamily(FSceneViewFamily::ConstructionValues(
	//	InViewport,
	//	InViewportClient->GetScene(),
	//	InViewportClient->EngineShowFlags)
	//	.SetRealtimeUpdate(InViewportClient->IsRealtime()));
	//
	//FSceneView* View = InViewportClient->CalcSceneView(&ViewFamily);
	//if (!View)
	//{
	//	return false;
	//}
	//
	//FViewportCursorLocation MouseRay(View, InViewportClient, InX, InY);
	//FVector RayStart = MouseRay.GetOrigin();
	//const FVector RayDirection = MouseRay.GetDirection();
	//if (InViewportClient->IsOrtho())
	//{
	//	RayStart -= LEE_ORTHO_BACKOFF * RayDirection;
	//}
	FVector RayStart = FVector::ZeroVector;
	FVector RayDirection = FVector::ForwardVector;
	bool bIsOrtho = false;
	if (!ComputeViewportRay(InViewportClient, InViewport, InX, InY, RayStart, RayDirection, bIsOrtho))
	{
		return false;
	}
	// 2026.12.10 Lee end
	// 2026.12.01 李奕勋 start
	// 盒体 Ignore 化後は Climbable チャンネルで抓点盒体を拾えないため、幾何交差による拾取へ切り替える。
	// 元のコードは消さない
	//return bPickHolds
	//	? HoldPickTrace(World, RayStart, RayDirection, OutHit)
	//	: SurfaceTrace(World, RayStart, RayDirection, OutHit);
	AActor* PickedHold = nullptr;
	double PickedDist = TNumericLimits<double>::Max();
	if (bPickHolds && PickHoldActorByRay(World, RayStart, RayDirection, PickedHold, PickedDist))
	{
		// 2026.12.02 李奕勋 start
		// UE 5.9 では FHitResult::Actor メンバーが廃止されており、
		// HitObjectHandle（FActorInstanceHandle）経由で拾取アクタを渡す。
		// GetActor() はハンドルから解決されるため、呼び出し側の
		// PickHit.GetActor() ＋ IsHoldActor() フィルタの挙動は従来どおり。
		// 元のコードは消さない
		//OutHit.Actor = PickedHold;
		OutHit.HitObjectHandle = FActorInstanceHandle(PickedHold);
		// 2026.12.02 李奕勋 end
		OutHit.Component = PickedHold ? Cast<UPrimitiveComponent>(PickedHold->GetRootComponent()) : nullptr;
		OutHit.Distance = static_cast<float>(PickedDist);
		OutHit.TraceStart = RayStart;
		OutHit.ImpactPoint = RayStart + RayDirection * PickedDist;
		return true;
	}
	return bPickHolds ? false : SurfaceTrace(World, RayStart, RayDirection, OutHit);
	// 2026.12.01 李奕勋 end
}

/** @brief 命中位置と面の向きから新しいプレビューの基準を作る。 */
void FLeeMapEditorTool::BeginPreviewFromHit(const FHitResult& InHit)
{
	Anchor.Component = InHit.Component;
	Anchor.Point = InHit.ImpactPoint;
	Anchor.Normal = InHit.ImpactNormal.GetSafeNormal();
	// 2026.11.27 李奕勋 start
	// 配置フロー：現在の配置種別を渡し、抓点モードでは近水平面でも右手系の面内基底を使う
	//Anchor.RecomputeAxes();←元のコードは消さない
	Anchor.RecomputeAxes(PlacementKind == LeeMapEditor::ELeePlacementKind::Hold);
	// 2026.11.27 李奕勋 end
	ValidatedSurfacePoint = InHit.ImpactPoint;
	ValidOffsetU = 0.0;
	ValidOffsetV = 0.0;
	OffsetU = 0.0;
	OffsetV = 0.0;
	OffsetN = 0.0;
	bPreviewActive = true;
	LastCheck.bRan = false;
	// 2026.12.05 李奕勋 start
	LastNoticeMessage.Reset();
	// 2026.12.05 李奕勋 end
	RefreshMeasurements();
}

/** @brief 焼き込み側と同じ条件でホールドを識別する。 */
bool FLeeMapEditorTool::IsHoldActor(AActor* InActor)
{
	// 2026.12.05 李奕勋 start
	// 抓点の判定は LeeClimbSurfaceBake::IsHoldActor に集約した（烘焙・移行・ツール・検査が同じ基準を使う）。
	// 内容は従来と同じ（クラスパス接頭辞＋ルート盒体）。元のコードは消さない
	//if (!InActor || InActor->IsPendingKillPending() || InActor->HasAnyFlags(RF_ArchetypeObject | RF_ClassDefaultObject))
	//{
	//	return false;
	//}
	//
	//// 1) 実際の抓点クラスであること：BP_ClimbHold の生成クラス（またはそのクラスパス）で判定する。
	////    BP アセットのロードに失敗しても、インスタンスのクラスパスで判定できる。
	//const FString ClassPath = InActor->GetClass()->GetPathName();
	//if (!ClassPath.StartsWith(LeeMapEditor::HoldClassPathPrefix))
	//{
	//	return false;
	//}
	//
	//// 2) 盒体コンポーネントを持つこと（TriggerBox 由来の実配置盒体）。
	//return Cast<UBoxComponent>(InActor->GetRootComponent()) != nullptr;
	return LeeClimbSurfaceBake::IsHoldActor(InActor);
	// 2026.12.05 李奕勋 end
}

// 2026.12.01 李奕勋 start
/** @brief 装飾などを除外し、掴み判定を切り出す元の岩を特定する。 */
UStaticMeshComponent* FLeeMapEditorTool::ResolveBakeRock(AActor* InHoldActor) const
{
	// 正規入口の烘焙ソースはユーザーが明示拾取（AttachOverride）・貼面ヒット
	// （Anchor.Component）で実際に選んだ静的メッシュコンポーネントに限る。
	// FindSurface の生成面（UProceduralMeshComponent）は岩体原件ではないため
	// ここでは一切使わない。解決できない（無効ソース）場合は呼び出し側が
	// 変更前に拒否し、旧面の残留を防ぐ
	// （InHoldActor は呼び出し互換のため受け取るが、ソース解決には使わない）
	// 2026.12.05 李奕勋 start
	// 装飾用モデルの静的メッシュコンポーネントは烘焙ソースにしない。元のコードは消さない
	//return Cast<UStaticMeshComponent>(
	//	AttachOverride.IsValid() ? AttachOverride.Get() : Anchor.Component.Get());
	UStaticMeshComponent* Candidate = Cast<UStaticMeshComponent>(
		AttachOverride.IsValid() ? AttachOverride.Get() : Anchor.Component.Get());
	if (IsDecorationComponent(Candidate))
	{
		return nullptr;
	}
	return Candidate;
	// 2026.12.05 李奕勋 end
}
// 2026.12.01 李奕勋 end

/** @brief 自分自身を除いた近傍または指定先との距離と高低差を測る。 */
void FLeeMapEditorTool::RefreshMeasurements()
{
	Measurements.Reset();

	FVector FocusCenter;
	if (!GetFocusCenter(FocusCenter))
	{
		return;
	}

	TArray<AActor*> Candidates;
	AActor* SelfActor = EditTarget.Get();
	if (RefMode == LeeMapEditor::ELeeRefMode::Specified)
	{
		Candidates = GetSpecifiedRefs();
	}
	else
	{
		Candidates = CollectHoldActors();
		Candidates.Remove(SelfActor);
		Candidates.Sort([FocusCenter](const AActor& A, const AActor& B)
		{
			const double DistA = FVector::DistSquared(FocusCenter, A.GetActorLocation());
			const double DistB = FVector::DistSquared(FocusCenter, B.GetActorLocation());
			return DistA < DistB;
		});
		if (Candidates.Num() > 3)
		{
			Candidates.SetNum(3);
		}
	}

	for (AActor* Target : Candidates)
	{
		if (!Target || Target == SelfActor)
		{
			continue;
		}
		LeeMapEditor::FLeeMeasureEntry Entry;
		Entry.Target = Target;
		Entry.Distance = FVector::Distance(FocusCenter, Target->GetActorLocation());
		Entry.DeltaZ = FocusCenter.Z - Target->GetActorLocation().Z;
		Entry.bSpecified = (RefMode == LeeMapEditor::ELeeRefMode::Specified);
		Measurements.Add(Entry);
	}
}

/** @brief 配置候補または編集対象の中心を測定の基準にする。 */
bool FLeeMapEditorTool::GetFocusCenter(FVector& OutCenter) const
{
	FTransform FocusTransform;
	if (!GetFocusTransform(FocusTransform))
	{
		return false;
	}
	OutCenter = FocusTransform.GetTranslation();
	return true;
}

/** @brief 装飾メッシュの境界またはホールド寸法から表示用の大きさを求める。 */
FVector FLeeMapEditorTool::GetFocusSize() const
{
	// 2026.12.10 Lee start
	// 普通岩体配置モード廃止に伴い Rock 分岐を削除。元のコードは消さない
	//if (PlacementKind == LeeMapEditor::ELeePlacementKind::Rock && RockMesh)
	//{
	//	return RockMesh->GetBounds().GetBox().GetSize();
	//}
	// 2026.12.10 Lee end
	// 2026.12.05 李奕勋 start
	if (PlacementKind == LeeMapEditor::ELeePlacementKind::Decoration && DecorationMesh)
	{
		const FVector BoundsSize = DecorationMesh->GetBounds().GetBox().GetSize();
		return FVector(
			FMath::Max(BoundsSize.X, 10.0),
			FMath::Max(BoundsSize.Y, 10.0),
			FMath::Max(BoundsSize.Z, 10.0));
	}
	// 2026.12.05 李奕勋 end
	return Size;
}

/** @brief プレビューまたは編集対象から基準となるワールド変換を取り出す。 */
bool FLeeMapEditorTool::GetFocusTransform(FTransform& OutTransform) const
{
	if (bPreviewActive && ComputePreviewTransform(OutTransform))
	{
		return true;
	}
	if (AActor* EditActor = EditTarget.Get())
	{
		if (const UPrimitiveComponent* RootComp = Cast<UPrimitiveComponent>(EditActor->GetRootComponent()))
		{
			OutTransform = RootComp->GetComponentTransform();
			return true;
		}
		OutTransform = EditActor->GetActorTransform();
		return true;
	}
	return false;
}

// 2026.12.05 李奕勋 start
// ---------------------------------------------------------------------------
// 抓握区块（固定インターフェース群）と Undo/Redo 更新
// ---------------------------------------------------------------------------

/** @brief 取り消し前の参照と検査結果を破棄し、パネルとビューを更新する。 */
void FLeeMapEditorTool::PostUndo(bool bSuccess)
{
	// Undo 実行後：無効参照の掃除・旧検査結果の破棄・視口とパネルの更新を行う
	UE_LOG(LogLeeSplitClimbMapEditor, Log, TEXT("PostUndo (bSuccess=%d): refresh grip plane state"), bSuccess ? 1 : 0);
	InvalidateWorldReferences();
	LastCheck = LeeMapEditor::FLeeCheckResult();
	LastNoticeMessage.Reset();
	NotifyChanged();
	InvalidateAllLevelViewports();
}

/** @brief 再実行後も取り消しと同じ手順で参照を再評価する。 */
void FLeeMapEditorTool::PostRedo(bool bSuccess)
{
	// Redo 実行後も Undo と同じ更新を行う
	PostUndo(bSuccess);
}

namespace
{
	/**
	 * @brief 現在のエディタレベルを安全に取得する（PIE 中や無効状態は nullptr）。
	 * @return 編集可能な ULevel。取得できなければ nullptr。
	 */
	ULevel* GetLeeBlockEditorLevelSafe()
	{
		if (!GEditor)
		{
			return nullptr;
		}
		const UWorld* World = GEditor->GetEditorWorldContext(/*bEnsureExists*/ false).World();
		return World ? World->GetCurrentLevel() : nullptr;
	}

	/**
	 * @brief 抓点の投影元三角形を取得する（事前検査＋幾何キャッシュ用）。
	 *        保存済み生成面を優先し、既存の空平面は「空結果」として許容する（空面の保持を壊さない）。
	 *        未烘焙の場合は盒体の実貼附先 UStaticMeshComponent から ClipRockToWorld で裁切する。
	 * @param Hold 対象抓点。
	 * @param OutVertices 取得した世界三角形（空も許容）。
	 * @param OutMessage 失敗理由。
	 * @return 幾何の取得（空結果を含む）に成功すれば true。
	 */
	bool CollectHoldGeometryForBlock(AActor* Hold, TArray<FVector>& OutVertices, FString& OutMessage)
	{
		OutVertices.Reset();
		OutMessage.Reset();
		if (LeeClimbSurfaceBake::FindPlane(Hold))
		{
			// 既存生成面（空平面を含む）をそのまま使う
			LeeClimbSurfaceBake::ReadPlaneWorldTriangles(Hold, OutVertices);
			return true;
		}

		USceneComponent* RootComp = Hold ? Hold->GetRootComponent() : nullptr;
		UStaticMeshComponent* Rock = RootComp ? Cast<UStaticMeshComponent>(RootComp->GetAttachParent()) : nullptr;
		if (!Rock)
		{
			OutMessage = TEXT("预检失败：抓点没有已烘焙的生成面，也未贴附到静态网格岩体");
			return false;
		}
		FString ClipMessage;
		if (!LeeClimbSurfaceBake::ClipRockToWorld(Hold, Rock, OutVertices, ClipMessage))
		{
			OutMessage = ClipMessage;
			return false;
		}
		return true;
	}

	/**
	 * @brief GEditor の現在選択から、指定レベルに属する実抓点だけを集める。
	 * @param InLevel 対象レベル。
	 * @param OutHolds 選択順の抓点配列。
	 */
	void CollectSelectedBlockHolds(ULevel* InLevel, TArray<AActor*>& OutHolds)
	{
		OutHolds.Reset();
		if (!InLevel || !GEditor)
		{
			return;
		}
		USelection* SelectedActors = GEditor->GetSelectedActors();
		if (!SelectedActors)
		{
			return;
		}
		TArray<AActor*> Selected;
		SelectedActors->GetSelectedObjects<AActor>(Selected);
		for (AActor* Actor : Selected)
		{
			if (Actor && Actor->GetLevel() == InLevel && LeeClimbSurfaceBake::IsHoldActor(Actor))
			{
				OutHolds.AddUnique(Actor);
			}
		}
	}

	//（Codex 審査により不使用のため退避。元のコードは消さない）
	/**
	 * @brief 抓点 1 件の所属区块 ID を既定（無効 GUID）込みで正規化して返す。
	 * @param Hold 対象抓点。
	 * @return タグ無しなら無効 GUID、タグ付きならその GUID（無効値もそのまま）。
	 */
	//FGuid NormalizeHoldBlockId(AActor* Hold)
	//{
	//	const TOptional<FGuid> BlockId = LeeClimbSurfaceBake::ReadHoldBlockId(Hold);
	//	return BlockId.IsSet() ? BlockId.GetValue() : FGuid();
	//}
}

/** @brief 既定ブロックとレベル内の明示的なブロックを選択肢にまとめる。 */
void FLeeMapEditorTool::GetGripBlocks(TArray<FGripBlockOption>& OutBlocks) const
{
	OutBlocks.Reset();

	// 先頭は必ず既定項（無効 GUID）。深度は無タグ抓点の投票で解決する
	FGripBlockOption& DefaultOption = OutBlocks.AddDefaulted_GetRef();
	DefaultOption.Id = FGuid();
	DefaultOption.Name = TEXT("默认（无区块）");

	ULevel* Level = GetLeeBlockEditorLevelSafe();
	if (!Level)
	{
		return;
	}

	double DefaultPlaneX = 0.0;
	FString DefaultSource;
	int32 DefaultCount = 0;
	if (LeeClimbSurfaceBake::ResolveDefaultBlockPlaneX(Level, DefaultPlaneX, DefaultSource, DefaultCount))
	{
		DefaultOption.PlaneX = DefaultPlaneX;
	}

	// EditorOnly かつ BlockMarkerTag を持つ ATargetPoint を列挙する
	for (AActor* Actor : Level->Actors)
	{
		const ATargetPoint* Marker = Cast<ATargetPoint>(Actor);
		if (!Marker || !Marker->bIsEditorOnlyActor || !Marker->ActorHasTag(LeeClimbSurfaceBake::BlockMarkerTag))
		{
			continue;
		}
		FGripBlockOption& Option = OutBlocks.AddDefaulted_GetRef();
		Option.Id = Marker->GetActorGuid();
		Option.Name = Marker->GetActorLabel();
		const double MarkerX = Marker->GetActorLocation().X;
		if (FMath::IsFinite(MarkerX))
		{
			Option.PlaneX = MarkerX;
		}
	}
}

/** @brief 現在のブロック選択を識別子で取得する。 */
FGuid FLeeMapEditorTool::GetActiveGripBlockId() const
{
	if (!ActiveGripBlockId.IsValid())
	{
		return ActiveGripBlockId;
	}

	// 同層のマーカーを検証：不在なら既定（無効 GUID）へ読み替えて返す
	ULevel* Level = GetLeeBlockEditorLevelSafe();
	if (!Level || !LeeClimbSurfaceBake::FindGripBlockMarker(Level, ActiveGripBlockId))
	{
		return FGuid();
	}
	return ActiveGripBlockId;
}

/** @brief 次に操作するブロックを切り替える。 */
void FLeeMapEditorTool::SetActiveGripBlockId(const FGuid& InId)
{
	if (ActiveGripBlockId != InId)
	{
		// 2026.12.10 Lee start
		CancelGripBlockSizePreview();
		// 2026.12.10 Lee end
		ActiveGripBlockId = InId;
		NotifyChanged();
		// 2026.12.09 李奕勋 start
		InvalidateAllLevelViewports();
		// 2026.12.09 李奕勋 end
	}
}

/** @brief 所属先の名称、深度と無効な参照を表示用に集計する。 */
FString FLeeMapEditorTool::GetGripBlockStatus() const
{
	ULevel* Level = GetLeeBlockEditorLevelSafe();
	if (!Level)
	{
		return TEXT("抓握区块：没有可编辑的关卡");
	}

	// 2026.12.10 Lee start
	// Level->Actors の入れ子走査 O(Holds * Actors) を避けるため、1 パスでマーカー辞書を集めてから集計する（O(Actors)）。
	// 元のコードは消さない
	//const FGuid ActiveId = GetActiveGripBlockId();
	//FString ActiveName = TEXT("默认（无区块）");
	//if (ActiveId.IsValid())
	//{
	//	if (const ATargetPoint* Marker = LeeClimbSurfaceBake::FindGripBlockMarker(Level, ActiveId))
	//	{
	//		ActiveName = Marker->GetActorLabel();
	//	}
	//}
	//FString Status = FString::Printf(TEXT("当前区块：%s"), *ActiveName);
	//
	//AActor* FocusHold = EditTarget.Get();
	//if (FocusHold && FocusHold->GetLevel() == Level && LeeClimbSurfaceBake::IsHoldActor(FocusHold))
	//{
	//	const TOptional<FGuid> FocusId = LeeClimbSurfaceBake::ReadHoldBlockId(FocusHold);
	//	if (!FocusId.IsSet())
	//	{
	//		Status += FString::Printf(TEXT("；焦点抓点 [%s]：默认"), *FocusHold->GetActorLabel());
	//	}
	//	else if (const ATargetPoint* FocusMarker = LeeClimbSurfaceBake::FindGripBlockMarker(Level, FocusId.GetValue()))
	//	{
	//		Status += FString::Printf(TEXT("；焦点抓点 [%s]：区块 [%s]"), *FocusHold->GetActorLabel(), *FocusMarker->GetActorLabel());
	//	}
	//	else
	//	{
	//		Status += FString::Printf(TEXT("；焦点抓点 [%s]：引用的区块 %s 缺少标记（失效）"),
	//			*FocusHold->GetActorLabel(), *FocusId->ToString());
	//	}
	//}
	//
	//int32 InvalidRefCount = 0;
	//for (AActor* Actor : Level->Actors)
	//{
	//	if (!LeeClimbSurfaceBake::IsHoldActor(Actor))
	//	{
	//		continue;
	//	}
	//	const TOptional<FGuid> HoldId = LeeClimbSurfaceBake::ReadHoldBlockId(Actor);
	//	if (HoldId.IsSet() && !LeeClimbSurfaceBake::FindGripBlockMarker(Level, HoldId.GetValue()))
	//	{
	//		++InvalidRefCount;
	//	}
	//}
	TMap<FGuid, FString> MarkerLabels;
	TArray<AActor*> HoldActors;
	for (AActor* Actor : Level->Actors)
	{
		if (const ATargetPoint* Marker = Cast<ATargetPoint>(Actor))
		{
			if (Marker->bIsEditorOnlyActor && Marker->ActorHasTag(LeeClimbSurfaceBake::BlockMarkerTag))
			{
				MarkerLabels.Add(Marker->GetActorGuid(), Marker->GetActorLabel());
			}
			continue;
		}
		if (LeeClimbSurfaceBake::IsHoldActor(Actor))
		{
			HoldActors.Add(Actor);
		}
	}

	const FString* FoundActiveName = ActiveGripBlockId.IsValid() ? MarkerLabels.Find(ActiveGripBlockId) : nullptr;
	const FString ActiveName = FoundActiveName ? *FoundActiveName : TEXT("默认（无区块）");
	FString Status = FString::Printf(TEXT("当前区块：%s"), *ActiveName);

	AActor* FocusHold = EditTarget.Get();
	if (FocusHold && FocusHold->GetLevel() == Level && LeeClimbSurfaceBake::IsHoldActor(FocusHold))
	{
		const TOptional<FGuid> FocusId = LeeClimbSurfaceBake::ReadHoldBlockId(FocusHold);
		if (!FocusId.IsSet())
		{
			Status += FString::Printf(TEXT("；焦点抓点 [%s]：默认"), *FocusHold->GetActorLabel());
		}
		else if (const FString* FocusLabel = MarkerLabels.Find(FocusId.GetValue()))
		{
			Status += FString::Printf(TEXT("；焦点抓点 [%s]：区块 [%s]"), *FocusHold->GetActorLabel(), **FocusLabel);
		}
		else
		{
			Status += FString::Printf(TEXT("；焦点抓点 [%s]：引用的区块 %s 缺少标记（失效）"),
				*FocusHold->GetActorLabel(), *FocusId->ToString());
		}
	}

	int32 InvalidRefCount = 0;
	for (AActor* HoldActor : HoldActors)
	{
		const TOptional<FGuid> HoldId = LeeClimbSurfaceBake::ReadHoldBlockId(HoldActor);
		if (HoldId.IsSet() && !MarkerLabels.Contains(HoldId.GetValue()))
		{
			++InvalidRefCount;
		}
	}
	// 2026.12.10 Lee end
	if (InvalidRefCount > 0)
	{
		Status += FString::Printf(TEXT("；%d 个抓点引用了缺少标记的区块"), InvalidRefCount);
	}
	return Status;
}

/** @brief 選択したホールドを検証し、新しいブロックのマーカーと所属を設定する。 */
FString FLeeMapEditorTool::CreateGripBlockFromSelection()
{
	ULevel* Level = GetLeeBlockEditorLevelSafe();
	if (!Level)
	{
		return TEXT("创建失败：没有可编辑的关卡");
	}

	// 同レベルの実抓点を優先し、空選択は有効な EditTarget で代替する
	TArray<AActor*> SelectedHolds;
	CollectSelectedBlockHolds(Level, SelectedHolds);
	AActor* SourceHold = nullptr;
	if (SelectedHolds.Num() == 1)
	{
		SourceHold = SelectedHolds[0];
	}
	else if (SelectedHolds.Num() == 0)
	{
		AActor* EditTargetHold = EditTarget.Get();
		if (EditTargetHold && EditTargetHold->GetLevel() == Level && LeeClimbSurfaceBake::IsHoldActor(EditTargetHold))
		{
			SourceHold = EditTargetHold;
		}
	}
	if (!SourceHold)
	{
		return SelectedHolds.Num() > 1
			? TEXT("创建失败：一次只能为 1 个选中的抓点创建区块（请只选择 1 个抓点）")
			: TEXT("创建失败：请先选中 1 个抓点，或进入一个抓点的编辑状态");
	}

	UBoxComponent* SourceBox = LeeClimbSurfaceBake::GetHoldBox(SourceHold);
	if (!SourceBox)
	{
		return TEXT("创建失败：抓点缺少 UBoxComponent 盒体");
	}

	// 書き込み前の検査：実岩面の代表 X と、投影用の幾何を先に取得してキャッシュする
	double RepresentativeX = 0.0;
	FString RepresentativeSource;
	if (!LeeClimbSurfaceBake::TryReadRepresentativeRockX(SourceHold, RepresentativeX, RepresentativeSource))
	{
		return FString::Printf(TEXT("创建失败：%s"), *RepresentativeSource);
	}
	TArray<FVector> SourceVertices;
	FString GeometryMessage;
	// 2026.12.09 李奕勋 start
	//if (!CollectHoldGeometryForBlock(SourceHold, SourceVertices, GeometryMessage))
	const bool bHasGeometry = LeeClimbSurfaceBake::ReadHoldBlockBounds(SourceHold).IsSet()
		? LeeClimbSurfaceBake::ClipAttachedRock(SourceHold, SourceVertices, GeometryMessage)
		: CollectHoldGeometryForBlock(SourceHold, SourceVertices, GeometryMessage);
	if (!bHasGeometry)
	// 2026.12.09 李奕勋 end
	{
		return FString::Printf(TEXT("创建失败：%s"), *GeometryMessage);
	}

	// ---- ここから書き込み：単一トランザクション（TUniquePtr で保持し、想定外失敗は Undo で戻す） ----
	// トランザクションの多重開始は拒否する
	if (GEditor->IsTransactionActive())
	{
		return TEXT("创建失败：编辑器已在其他事务中，请先结束当前操作");
	}
	TUniquePtr<FScopedTransaction> Transaction = MakeUnique<FScopedTransaction>(
		TEXT("SplitClimbMapEditor"),
		NSLOCTEXT("SplitClimbMapEditor", "CreateGripBlockTransaction", "SplitClimb 抓握区块 创建"),
		SourceHold);
	if (!Transaction.IsValid() || !Transaction->IsOutstanding())
	{
		Transaction.Reset();
		return TEXT("创建失败：事务开启失败");
	}

	// マーカー生成：位置 X は代表 X、Y/Z は抓点位置
	const FVector SourceLocation = SourceBox->GetComponentLocation();
	const FTransform MarkerTransform(FQuat::Identity, FVector(RepresentativeX, SourceLocation.Y, SourceLocation.Z));
	ATargetPoint* Marker = Cast<ATargetPoint>(GEditor->AddActor(
		Level, ATargetPoint::StaticClass(), MarkerTransform, /*bSilent*/ true, RF_Transactional, /*bSelectActor*/ false));
	if (!Marker)
	{
		// マーカー生成失敗：書き込みは未発生のため Undo せず正常に閉じるだけ
		Transaction.Reset();
		return TEXT("创建失败：区块标记（ATargetPoint）生成失败");
	}

	Marker->Modify();
	Marker->bIsEditorOnlyActor = true;
	Marker->SetActorEnableCollision(false);
	//（UE 5.9 の AActor には SetIsSpatiallyLocked が無い。位置 gizmo のロックは SetLockLocation を使う）
	//Marker->SetIsSpatiallyLocked(true);
	Marker->SetLockLocation(true);
	if (!Marker->Tags.Contains(LeeClimbSurfaceBake::BlockMarkerTag))
	{
		Marker->Tags.Add(LeeClimbSurfaceBake::BlockMarkerTag);
	}
	// 区块名は抓握区块＋短い GUID で他のマーカーと区別できるようにする
	Marker->SetActorLabel(FString::Printf(TEXT("抓握区块 %s"), *FGuid::NewGuid().ToString(EGuidFormats::Short)));

	// 実際の ActorGuid を取得し、無効ならここまでの生成を Undo で取り消す
	const FGuid NewBlockId = Marker->GetActorGuid();
	if (!NewBlockId.IsValid())
	{
		//（FScopedTransaction::Cancel は記録を失うだけで対象を復元しないため使わない）
		Transaction.Reset();
		GEditor->UndoTransaction(/*bPollForCompletion*/ false);
		return TEXT("创建失败：区块标记的 ActorGuid 无效，已回滚本次创建");
	}

	LeeClimbSurfaceBake::SetHoldBlockId(SourceHold, NewBlockId);
	FString ProjectMessage;
	if (!LeeClimbSurfaceBake::ProjectToPlane(SourceHold, RepresentativeX, SourceVertices, ProjectMessage))
	{
		// 想定外の投影失敗：以降の処理を中止し、今回の生成を取り消して実結果を返す
		Transaction.Reset();
		GEditor->UndoTransaction(/*bPollForCompletion*/ false);
		NotifyChanged();
		InvalidateAllLevelViewports();
		return FString::Printf(TEXT("创建失败：抓点投影失败，已回滚本次创建：%s"), *ProjectMessage);
	}

	// マーカーと投影の両方が成功した後でだけ新区块を活動化する
	ActiveGripBlockId = NewBlockId;
	LastNoticeMessage.Reset();
	// 2026.12.10 Lee start
	LastGripBlockFeedback = FString::Printf(TEXT("已创建抓握区块 [%s]，抓点 [%s] 已加入并投影（X = %.2f cm）"),
		*Marker->GetActorLabel(), *SourceHold->GetActorLabel(), RepresentativeX);
	NotifyChanged();
	InvalidateAllLevelViewports();
	return LastGripBlockFeedback;
	// 2026.12.10 Lee end
}

/** @brief 移動対象の形状を確認してから所属を変更し、移動先の深度に合わせる。 */
FString FLeeMapEditorTool::MoveSelectedHoldsToActiveGripBlock()
{
	ULevel* Level = GetLeeBlockEditorLevelSafe();
	if (!Level)
	{
		return TEXT("转移失败：没有可编辑的关卡");
	}

	// 活動区块は検証済み値（失效中は既定へ読み替え）を使う
	const FGuid TargetBlockId = GetActiveGripBlockId();

	// 2026.12.05 李奕勋 start
	// 対象収集：GEditor 選択の同レベル実抓点を優先し、空選択は有効な EditTarget で代替する。
	// 既定深度のフォールバックを「本次の転入候補」だけへ限定するため、収集を目標 GUID の確定直後へ移した
	TArray<AActor*> SelectedHolds;
	CollectSelectedBlockHolds(Level, SelectedHolds);
	if (SelectedHolds.Num() == 0)
	{
		AActor* EditTargetHold = EditTarget.Get();
		if (EditTargetHold && EditTargetHold->GetLevel() == Level && LeeClimbSurfaceBake::IsHoldActor(EditTargetHold))
		{
			SelectedHolds.Add(EditTargetHold);
		}
	}
	if (SelectedHolds.Num() == 0)
	{
		return TEXT("转移失败：请先选中要转入的抓点（或进入一个抓点的编辑状态）");
	}
	// 2026.12.05 李奕勋 end

	// 目標 X を書き込み前に確定させる：明示区块はマーカー X、既定は投票→名前順フォールバック
	double TargetX = 0.0;
	FString XSource;
	bool bResolved = false;
	if (TargetBlockId.IsValid())
	{
		ATargetPoint* Marker = LeeClimbSurfaceBake::FindGripBlockMarker(Level, TargetBlockId);
		if (!Marker)
		{
			return TEXT("转移失败：活动区块的标记不存在");
		}
		TargetX = Marker->GetActorLocation().X;
		if (!FMath::IsFinite(TargetX))
		{
			return FString::Printf(TEXT("转移失败：区块 [%s] 的标记位置 X 无效"), *Marker->GetActorLabel());
		}
		XSource = FString::Printf(TEXT("活动区块 [%s] 的标记 X"), *Marker->GetActorLabel());
		bResolved = true;
	}
	else
	{
		int32 VoteCount = 0;
		if (LeeClimbSurfaceBake::ResolveDefaultBlockPlaneX(Level, TargetX, XSource, VoteCount))
		{
			bResolved = true;
		}
		else
		{
			// 2026.12.05 李奕勋 start
			// 既定深度が決まらない場合：本次の転入候補（SelectedHolds）を Actor 名順に並べ、
			// 最初の有効な保存済み X を決定論的に使う（レベル全体の抓点を集めて投票はしない）。
			// UE 5.9 の TArray<AActor*>::Sort は比較器へ要素の参照（const AActor&）を渡すため、
			// ポインタを受け取る比較器は C2664 になる（元のコードは消さない）
			//TArray<AActor*> LevelHolds;
			//for (AActor* Actor : Level->Actors)
			//{
			//	if (LeeClimbSurfaceBake::IsHoldActor(Actor))
			//	{
			//		LevelHolds.Add(Actor);
			//	}
			//}
			//LevelHolds.Sort([](AActor* A, AActor* B)
			//{
			//	return A->GetName() < B->GetName();
			//});
			//for (AActor* HoldActor : LevelHolds)
			TArray<AActor*> SortedCandidates = SelectedHolds;
			SortedCandidates.Sort([](const AActor& A, const AActor& B)
			{
				return A.GetName() < B.GetName();
			});
			for (AActor* HoldActor : SortedCandidates)
			// 2026.12.05 李奕勋 end
			{
				double StoredX = 0.0;
				if (LeeClimbSurfaceBake::GetStoredPlaneX(HoldActor, StoredX) && FMath::IsFinite(StoredX))
				{
					TargetX = StoredX;
					XSource = FString::Printf(TEXT("默认：按名称顺序首个已保存平面 [%s]"), *HoldActor->GetActorLabel());
					bResolved = true;
					break;
				}
			}
		}
	}
	// 解決できた深度が非有限ならやはり拒否する（トランザクション前に確定させる）
	if (!bResolved || !FMath::IsFinite(TargetX))
	{
		return TEXT("转移失败：无法确定有效的默认深度（关卡内没有任何已保存的平面 X，请先烘焙抓点或创建区块）");
	}

	// 2026.12.05 李奕勋 start
	//（対象収集は目標 GUID 確定の直後へ移動した。元のコードは消さない）
	//// 対象収集：GEditor 選択の同レベル実抓点を優先し、空選択は有効な EditTarget で代替する
	//TArray<AActor*> SelectedHolds;
	//CollectSelectedBlockHolds(Level, SelectedHolds);
	//if (SelectedHolds.Num() == 0)
	//{
	//	AActor* EditTargetHold = EditTarget.Get();
	//	if (EditTargetHold && EditTargetHold->GetLevel() == Level && LeeClimbSurfaceBake::IsHoldActor(EditTargetHold))
	//	{
	//		SelectedHolds.Add(EditTargetHold);
	//	}
	//}
	//if (SelectedHolds.Num() == 0)
	//{
	//	return TEXT("转移失败：请先选中要转入的抓点（或进入一个抓点的编辑状态）");
	//}
	// 2026.12.05 李奕勋 end

	// 事前検査：全対象の幾何を取得してキャッシュする（同区块の抓点はスキップ）
	/** @brief 所属を移す前にホールドと再投影用の頂点をまとめて保持する項目。 */
	struct FPendingBlockMove
	{
		AActor* Hold;                 //!< 転送先抓点
		TArray<FVector> Vertices;     //!< 投影用のキャッシュ済み世界三角形
	};
	TArray<FPendingBlockMove> Pending;
	int32 SkippedCount = 0;
	// 2026.12.09 李奕勋 start
	const bool bTargetHasBounds = LeeClimbSurfaceBake::ReadBlockBounds(
		LeeClimbSurfaceBake::FindGripBlockMarker(Level, TargetBlockId)).IsSet();
	// 2026.12.09 李奕勋 end
	for (AActor* HoldActor : SelectedHolds)
	{
		// 既に転送先にいる抓点はスキップ：既定は「無タグ」だけ、明示区块は「設定済みかつ同 GUID」。
		// 無効 GUID タグ付きの孤立点は既定へ転入（タグ除去）できる
		const TOptional<FGuid> CurrentBlockId = LeeClimbSurfaceBake::ReadHoldBlockId(HoldActor);
		const bool bAlreadyInTarget = TargetBlockId.IsValid()
			? (CurrentBlockId.IsSet() && CurrentBlockId.GetValue() == TargetBlockId)
			: !CurrentBlockId.IsSet();
		if (bAlreadyInTarget)
		{
			++SkippedCount;
			continue;
		}
		TArray<FVector> Vertices;
		FString GeometryMessage;
		// 2026.12.09 李奕勋 start
		//if (!CollectHoldGeometryForBlock(HoldActor, Vertices, GeometryMessage))
		const bool bNeedsRockGeometry = bTargetHasBounds || LeeClimbSurfaceBake::ReadHoldBlockBounds(HoldActor).IsSet();
		const bool bHasGeometry = bNeedsRockGeometry
			? LeeClimbSurfaceBake::ClipAttachedRock(HoldActor, Vertices, GeometryMessage)
			: CollectHoldGeometryForBlock(HoldActor, Vertices, GeometryMessage);
		if (!bHasGeometry)
		// 2026.12.09 李奕勋 end
		{
			return FString::Printf(TEXT("转移失败：[%s] %s"), *HoldActor->GetActorLabel(), *GeometryMessage);
		}
		FPendingBlockMove& NewMove = Pending.AddDefaulted_GetRef();
		NewMove.Hold = HoldActor;
		NewMove.Vertices = MoveTemp(Vertices);
	}
	if (Pending.Num() == 0)
	{
		return SkippedCount > 0
			? FString::Printf(TEXT("选中的 %d 个抓点已在活动区块中，无需转移"), SkippedCount)
			: TEXT("转移失败：没有可转移的抓点");
	}

	// ---- ここから書き込み：単一トランザクション（想定外失敗は正常に閉じてから Undo で戻す） ----
	// トランザクションの多重開始は拒否する
	if (GEditor->IsTransactionActive())
	{
		return TEXT("转移失败：编辑器已在其他事务中，请先结束当前操作");
	}
	TUniquePtr<FScopedTransaction> Transaction = MakeUnique<FScopedTransaction>(
		TEXT("SplitClimbMapEditor"),
		NSLOCTEXT("SplitClimbMapEditor", "MoveGripBlockTransaction", "SplitClimb 抓握区块 转移"),
		Pending[0].Hold);
	if (!Transaction.IsValid() || !Transaction->IsOutstanding())
	{
		Transaction.Reset();
		return TEXT("转移失败：事务开启失败");
	}

	// どれか 1 点でも想定外の失敗をしたら以降の点を中止し、今回は全件を取り消す
	int32 OkCount = 0;
	for (const FPendingBlockMove& Move : Pending)
	{
		AActor* HoldActor = Move.Hold;
		HoldActor->Modify();
		// 既定（無効 GUID）へは区块タグを除去、明示区块へは前置詞タグ 1 件を書き込む
		LeeClimbSurfaceBake::SetHoldBlockId(HoldActor, TargetBlockId);
		FString ProjectMessage;
		if (!LeeClimbSurfaceBake::ProjectToPlane(HoldActor, TargetX, Move.Vertices, ProjectMessage))
		{
			//（FScopedTransaction::Cancel は記録を失うだけで対象を復元しないため使わない）
			Transaction.Reset();
			GEditor->UndoTransaction(/*bPollForCompletion*/ false);
			NotifyChanged();
			InvalidateAllLevelViewports();
			return FString::Printf(TEXT("转移失败：[%s] 投影失败，已回滚本次全部转移：%s"),
				*HoldActor->GetActorLabel(), *ProjectMessage);
		}
		++OkCount;
	}

	// 成功：旧検査結果を破棄してから更新する（古い X の診断を残さない）
	LastCheck = LeeMapEditor::FLeeCheckResult();
	NotifyChanged();
	InvalidateAllLevelViewports();

	FString Summary = FString::Printf(TEXT("已把 %d 个抓点转到%s（%s，X = %.2f cm）"),
		OkCount,
		TargetBlockId.IsValid() ? TEXT("活动区块") : TEXT("默认段"),
		*XSource, TargetX);
	if (SkippedCount > 0)
	{
		Summary += FString::Printf(TEXT("；%d 个已在同区块，跳过"), SkippedCount);
	}
	// 2026.12.10 Lee start
	LastGripBlockFeedback = Summary;
	// 2026.12.10 Lee end
	return Summary;
}

/** @brief 対象の有効性と形状を確認し、マーカーと所属ホールドの深度をそろえる。 */
FString FLeeMapEditorTool::SetActiveGripBlockDepth(double InDepth)
{
	if (!FMath::IsFinite(InDepth))
	{
		return TEXT("调整失败：深度值无效");
	}
	ULevel* Level = GetLeeBlockEditorLevelSafe();
	if (!Level)
	{
		return TEXT("调整失败：没有可编辑的关卡");
	}

	// 既定（無効 GUID）は投票で決まるため手動変更は不可。明示区块だけを対象にする
	const FGuid BlockId = GetActiveGripBlockId();
	if (!BlockId.IsValid())
	{
		return TEXT("调整失败：当前为默认段，默认深度由抓点投票决定；请先选择一个显式区块");
	}
	ATargetPoint* Marker = LeeClimbSurfaceBake::FindGripBlockMarker(Level, BlockId);
	if (!Marker)
	{
		return TEXT("调整失败：活动区块的标记不存在");
	}
	const FVector MarkerLocation = Marker->GetActorLocation();

	// 深度が現状と同じなら何もしない（トランザクションも開かない）
	if (FMath::IsNearlyEqual(InDepth, MarkerLocation.X))
	{
		return FString::Printf(TEXT("区块 [%s] 已在深度 %.2f cm，无需调整"), *Marker->GetActorLabel(), InDepth);
	}

	// 事前検査：この区块のメンバー抓点の幾何を先に取得してキャッシュする
	/** @brief 深度変更の前に検証したブロック所属ホールド。 */
	struct FPendingBlockMember
	{
		AActor* Hold;                 //!< 対象メンバー抓点
		TArray<FVector> Vertices;     //!< 投影用のキャッシュ済み世界三角形
	};
	TArray<FPendingBlockMember> Pending;
	for (AActor* Actor : Level->Actors)
	{
		if (!LeeClimbSurfaceBake::IsHoldActor(Actor))
		{
			continue;
		}
		const TOptional<FGuid> MemberId = LeeClimbSurfaceBake::ReadHoldBlockId(Actor);
		if (!MemberId.IsSet() || MemberId.GetValue() != BlockId)
		{
			continue;
		}
		TArray<FVector> Vertices;
		FString GeometryMessage;
		if (!CollectHoldGeometryForBlock(Actor, Vertices, GeometryMessage))
		{
			return FString::Printf(TEXT("调整失败：[%s] %s"), *Actor->GetActorLabel(), *GeometryMessage);
		}
		FPendingBlockMember& NewMember = Pending.AddDefaulted_GetRef();
		NewMember.Hold = Actor;
		NewMember.Vertices = MoveTemp(Vertices);
	}
	// メンバーが 0 件でもマーカー移動自体は行う（この後の共通経路で処理する）

	// ---- ここから書き込み：単一トランザクション（想定外失敗は正常に閉じてから Undo で戻す） ----
	// トランザクションの多重開始は拒否する
	if (GEditor->IsTransactionActive())
	{
		return TEXT("调整失败：编辑器已在其他事务中，请先结束当前操作");
	}
	TUniquePtr<FScopedTransaction> Transaction = MakeUnique<FScopedTransaction>(
		TEXT("SplitClimbMapEditor"),
		NSLOCTEXT("SplitClimbMapEditor", "GripBlockDepthTransaction", "SplitClimb 抓握区块 深度"),
		Marker);
	if (!Transaction.IsValid() || !Transaction->IsOutstanding())
	{
		Transaction.Reset();
		return TEXT("调整失败：事务开启失败");
	}

	// マーカーの位置 X だけを変更（Y/Z は保持）。移動が拒否されたらここまでを取り消す
	Marker->Modify();
	if (!Marker->SetActorLocation(FVector(InDepth, MarkerLocation.Y, MarkerLocation.Z)))
	{
		//（FScopedTransaction::Cancel は記録を失うだけで対象を復元しないため使わない）
		Transaction.Reset();
		GEditor->UndoTransaction(/*bPollForCompletion*/ false);
		return FString::Printf(TEXT("调整失败：区块标记 [%s] 的移动被拒绝，已回滚本次调整"),
			*Marker->GetActorLabel());
	}

	// この区块のメンバーだけを再投影（既に空面の抓点は空のまま保たれる）。
	// どれか 1 点でも想定外の失敗をしたら以降を中止し、今回は全件を取り消す
	int32 OkCount = 0;
	for (const FPendingBlockMember& Member : Pending)
	{
		Member.Hold->Modify();
		FString ProjectMessage;
		if (!LeeClimbSurfaceBake::ProjectToPlane(Member.Hold, InDepth, Member.Vertices, ProjectMessage))
		{
			Transaction.Reset();
			GEditor->UndoTransaction(/*bPollForCompletion*/ false);
			NotifyChanged();
			InvalidateAllLevelViewports();
			return FString::Printf(TEXT("调整失败：[%s] 投影失败，已回滚本次调整：%s"),
				*Member.Hold->GetActorLabel(), *ProjectMessage);
		}
		++OkCount;
	}

	// 成功：旧検査結果を破棄してから更新する（古い X の診断を残さない）
	LastCheck = LeeMapEditor::FLeeCheckResult();
	NotifyChanged();
	InvalidateAllLevelViewports();

	LastNoticeMessage.Reset();
	// 2026.12.10 Lee start
	LastGripBlockFeedback = FString::Printf(TEXT("已调整区块 [%s] 深度到 %.2f cm，成员 %d / %d 个投影完成"),
		*Marker->GetActorLabel(), InDepth, OkCount, Pending.Num());
	return LastGripBlockFeedback;
	// 2026.12.10 Lee end
}
// 2026.12.05 李奕勋 end

// 2026.12.09 李奕勋 start
/** @brief マーカーに保存された手動範囲から幅と高さを取り出す。 */
TOptional<FVector2D> FLeeMapEditorTool::GetActiveGripBlockSize() const
{
	const ATargetPoint* Marker = LeeClimbSurfaceBake::FindGripBlockMarker(GetLeeBlockEditorLevelSafe(), ActiveGripBlockId);
	const TOptional<FBox2D> Bounds = LeeClimbSurfaceBake::ReadBlockBounds(Marker);
	return Bounds.IsSet() ? TOptional<FVector2D>(Bounds->GetSize()) : TOptional<FVector2D>();
}

/** @brief 元の岩面を基準に幅と高さを変更し、指定を外した時は自動範囲を復元する。 */
FString FLeeMapEditorTool::SetActiveGripBlockSize(const TOptional<FVector2D>& InSize)
{
	if (InSize.IsSet() && (!FMath::IsFinite(InSize->X) || !FMath::IsFinite(InSize->Y)
		|| InSize->X <= 0.0 || InSize->Y <= 0.0))
	{
		return TEXT("调整失败：宽和高必须是大于 0 的有限数值");
	}

	ULevel* Level = GetLeeBlockEditorLevelSafe();
	ATargetPoint* Marker = LeeClimbSurfaceBake::FindGripBlockMarker(Level, ActiveGripBlockId);
	if (!Marker || !FMath::IsFinite(Marker->GetActorLocation().X))
	{
		return TEXT("调整失败：请先选择一个有效的显式区块");
	}
	if (GEditor->IsTransactionActive())
	{
		return TEXT("调整失败：编辑器已在其他事务中，请先结束当前操作");
	}

	const TOptional<FBox2D> OldBounds = LeeClimbSurfaceBake::ReadBlockBounds(Marker);
	if (!InSize.IsSet() && !OldBounds.IsSet())
	{
		return TEXT("当前区块已使用自动范围");
	}
	if (InSize.IsSet() && OldBounds.IsSet() && *InSize == OldBounds->GetSize())
	{
		return TEXT("区块宽高未变");
	}

	/** @brief 編集前に全メンバーの元岩面を取得する。裁切済みの生成面では範囲を復元できない。 */
	struct FBlockMemberGeometry
	{
		/** @brief 範囲変更後に面を再生成する対象。 */
		AActor* Hold = nullptr;
		/** @brief 手動範囲で切り取る前のワールド頂点列。 */
		TArray<FVector> Vertices;
	};
	TArray<FBlockMemberGeometry> Members;
	FBox2D SourceBounds(ForceInit);
	for (AActor* Actor : Level->Actors)
	{
		if (!LeeClimbSurfaceBake::IsHoldActor(Actor) || LeeClimbSurfaceBake::ReadHoldBlockId(Actor) != ActiveGripBlockId)
		{
			continue;
		}
		FBlockMemberGeometry& Member = Members.AddDefaulted_GetRef();
		Member.Hold = Actor;
		FString Error;
		if (!LeeClimbSurfaceBake::ClipAttachedRock(Actor, Member.Vertices, Error))
		{
			return FString::Printf(TEXT("调整失败：[%s] %s"), *Actor->GetActorLabel(), *Error);
		}
		if (InSize.IsSet() && !OldBounds.IsSet())
		{
			for (const FVector& Vertex : Member.Vertices)
			{
				SourceBounds += FVector2D(Vertex.Y, Vertex.Z);
			}
		}
	}

	const FVector MarkerLocation = Marker->GetActorLocation();
	TOptional<FBox2D> NewBounds;
	if (InSize.IsSet())
	{
		FVector2D Center(MarkerLocation.Y, MarkerLocation.Z);
		if (OldBounds.IsSet())
		{
			Center = OldBounds->GetCenter();
		}
		else if (SourceBounds.bIsValid)
		{
			Center = SourceBounds.GetCenter();
		}
		const FVector2D HalfSize = *InSize * 0.5;
		const FVector2D Min = Center - HalfSize;
		const FVector2D Max = Center + HalfSize;
		if (Min.ContainsNaN() || Max.ContainsNaN() || Min.X >= Max.X || Min.Y >= Max.Y
			|| Min.GetAbsMax() > HALF_WORLD_MAX || Max.GetAbsMax() > HALF_WORLD_MAX)
		{
			return TEXT("调整失败：该尺寸无法在当前区块中心形成有效的世界范围");
		}
		NewBounds.Emplace(Min, Max);
	}

	TUniquePtr<FScopedTransaction> Transaction = MakeUnique<FScopedTransaction>(
		TEXT("SplitClimbMapEditor"),
		NSLOCTEXT("SplitClimbMapEditor", "GripBlockSizeTransaction", "SplitClimb 抓握区块 宽高"),
		Marker);
	if (!Transaction->IsOutstanding())
	{
		return TEXT("调整失败：事务开启失败");
	}

	LeeClimbSurfaceBake::SetBlockBounds(*Marker, NewBounds);
	for (const FBlockMemberGeometry& Member : Members)
	{
		Member.Hold->Modify();
		FString Message;
		if (!LeeClimbSurfaceBake::ProjectToPlane(Member.Hold, MarkerLocation.X, Member.Vertices, Message))
		{
			Transaction.Reset();
			GEditor->UndoTransaction(/*bPollForCompletion*/ false);
			NotifyChanged();
			InvalidateAllLevelViewports();
			return FString::Printf(TEXT("调整失败：[%s] %s，已回滚本次调整"), *Member.Hold->GetActorLabel(), *Message);
		}
	}
	Transaction.Reset();

	LastCheck = LeeMapEditor::FLeeCheckResult();
	LastNoticeMessage.Reset();
	// 2026.12.10 Lee start
	LastGripBlockFeedback = InSize.IsSet()
		? FString::Printf(TEXT("已设置区块 [%s] 宽 %.2f cm、高 %.2f cm，已更新 %d 个抓点"),
			*Marker->GetActorLabel(), InSize->X, InSize->Y, Members.Num())
		: FString::Printf(TEXT("区块 [%s] 已恢复自动范围，已更新 %d 个抓点"), *Marker->GetActorLabel(), Members.Num());
	NotifyChanged();
	InvalidateAllLevelViewports();
	return LastGripBlockFeedback;
	// 2026.12.10 Lee end
}
// 2026.12.09 李奕勋 end

// 2026.12.10 Lee start
/** @brief 同じブロックの仮深度があれば保存された値より優先する。 */
TOptional<double> FLeeMapEditorTool::GetActiveGripBlockPlaneX() const
{
	if (!ActiveGripBlockId.IsValid())
	{
		return TOptional<double>();
	}
	if (PreviewGripBlockPlaneX.IsSet() && PreviewGripBlockId == ActiveGripBlockId)
	{
		return PreviewGripBlockPlaneX;
	}
	ULevel* Level = GetLeeBlockEditorLevelSafe();
	const ATargetPoint* Marker = LeeClimbSurfaceBake::FindGripBlockMarker(Level, ActiveGripBlockId);
	if (!Marker)
	{
		return TOptional<double>();
	}
	const double MarkerX = Marker->GetActorLocation().X;
	return FMath::IsFinite(MarkerX) ? TOptional<double>(MarkerX) : TOptional<double>();
}

/** @brief 選択中の識別子からマーカーの表示名を解決する。 */
FString FLeeMapEditorTool::GetActiveGripBlockName() const
{
	if (!ActiveGripBlockId.IsValid())
	{
		return TEXT("默认（无区块）");
	}
	ULevel* Level = GetLeeBlockEditorLevelSafe();
	if (const ATargetPoint* Marker = LeeClimbSurfaceBake::FindGripBlockMarker(Level, ActiveGripBlockId))
	{
		return Marker->GetActorLabel();
	}
	return TEXT("默认（无区块）");
}

/** @brief 手動設定と生成形状から表示する YZ 範囲と平面深度を決める。 */
TOptional<FBox2D> FLeeMapEditorTool::GetActiveGripBlockDisplayBounds(double* OutPlaneX) const
{
	const FGuid ActiveId = GetActiveGripBlockId();
	if (!ActiveId.IsValid())
	{
		return TOptional<FBox2D>();
	}
	ULevel* Level = GetLeeBlockEditorLevelSafe();
	const ATargetPoint* Marker = LeeClimbSurfaceBake::FindGripBlockMarker(Level, ActiveId);
	if (!Marker)
	{
		return TOptional<FBox2D>();
	}
	const FVector MarkerLoc = Marker->GetActorLocation();
	const double EffectivePlaneX = (PreviewGripBlockPlaneX.IsSet() && PreviewGripBlockId == ActiveId)
		? PreviewGripBlockPlaneX.GetValue()
		: MarkerLoc.X;
	if (!FMath::IsFinite(EffectivePlaneX))
	{
		return TOptional<FBox2D>();
	}
	if (OutPlaneX)
	{
		*OutPlaneX = EffectivePlaneX;
	}

	if (PreviewGripBlockBounds.IsSet() && PreviewGripBlockId == ActiveId)
	{
		return PreviewGripBlockBounds;
	}

	if (const TOptional<FBox2D> ManualBounds = LeeClimbSurfaceBake::ReadBlockBounds(Marker); ManualBounds.IsSet())
	{
		return ManualBounds;
	}

	// 自動範囲：RenderRoutePlanePreview と同一ルール（実三角形 YZ 包囲箱＋余白・最小半辺長）で表示枠を算出する
	FBox2D TriangleBounds(ForceInit);
	TArray<FVector> PlaneVertices;
	for (AActor* Actor : Level->Actors)
	{
		if (!LeeClimbSurfaceBake::IsHoldActor(Actor))
		{
			continue;
		}
		const TOptional<FGuid> HoldBlockId = LeeClimbSurfaceBake::ReadHoldBlockId(Actor);
		if (!HoldBlockId.IsSet() || HoldBlockId.GetValue() != ActiveId)
		{
			continue;
		}
		PlaneVertices.Reset();
		if (LeeClimbSurfaceBake::ReadPlaneWorldTriangles(Actor, PlaneVertices))
		{
			for (const FVector& Vertex : PlaneVertices)
			{
				TriangleBounds += FVector2D(Vertex.Y, Vertex.Z);
			}
		}
	}

	if (TriangleBounds.bIsValid)
	{
		const FVector2D Center = TriangleBounds.GetCenter();
		const FVector2D Extent = TriangleBounds.GetExtent();
		const double HalfY = FMath::Max(LeeMapEditor::RoutePlaneIndicatorHalfSize, static_cast<double>(Extent.X) + RoutePlaneGridMarginCm);
		const double HalfZ = FMath::Max(LeeMapEditor::RoutePlaneIndicatorHalfSize, static_cast<double>(Extent.Y) + RoutePlaneGridMarginCm);
		return FBox2D(Center - FVector2D(HalfY, HalfZ), Center + FVector2D(HalfY, HalfZ));
	}

	const FVector2D FallbackCenter(MarkerLoc.Y, MarkerLoc.Z);
	const FVector2D FallbackHalf(LeeMapEditor::RoutePlaneIndicatorHalfSize, LeeMapEditor::RoutePlaneIndicatorHalfSize);
	return FBox2D(FallbackCenter - FallbackHalf, FallbackCenter + FallbackHalf);
}

/** @brief 描画に使用する範囲から実効幅と高さを求める。 */
TOptional<FVector2D> FLeeMapEditorTool::GetActiveGripBlockEffectiveSize() const
{
	const TOptional<FBox2D> Bounds = GetActiveGripBlockDisplayBounds();
	return Bounds.IsSet() ? TOptional<FVector2D>(Bounds->GetSize()) : TOptional<FVector2D>();
}

/** @brief レベルに書き込まずに変更後のブロック寸法を表示する。 */
void FLeeMapEditorTool::PreviewActiveGripBlockSize(const FVector2D& InSize)
{
	const FGuid ActiveId = GetActiveGripBlockId();
	if (!ActiveId.IsValid() || !FMath::IsFinite(InSize.X) || !FMath::IsFinite(InSize.Y))
	{
		return;
	}

	const FVector2D ClampedSize(
		FMath::Max(InSize.X, LeeMapEditor::MinGripBlockSizeCm),
		FMath::Max(InSize.Y, LeeMapEditor::MinGripBlockSizeCm));

	// 基準中心を固定（プレビュー継続中は現在中心を保ち、初回は既存手動範囲または現在表示範囲の中心を使う）
	FVector2D Center = FVector2D::ZeroVector;
	if (PreviewGripBlockBounds.IsSet() && PreviewGripBlockId == ActiveId)
	{
		Center = PreviewGripBlockBounds->GetCenter();
	}
	else if (const TOptional<FBox2D> CurrentBounds = GetActiveGripBlockDisplayBounds(); CurrentBounds.IsSet())
	{
		Center = CurrentBounds->GetCenter();
	}
	else
	{
		return;
	}

	const FVector2D HalfSize = ClampedSize * 0.5;
	const FVector2D Min = Center - HalfSize;
	const FVector2D Max = Center + HalfSize;
	if (Min.ContainsNaN() || Max.ContainsNaN() || Min.X >= Max.X || Min.Y >= Max.Y
		|| Min.GetAbsMax() > HALF_WORLD_MAX || Max.GetAbsMax() > HALF_WORLD_MAX)
	{
		return;
	}

	PreviewGripBlockId = ActiveId;
	PreviewGripBlockBounds.Emplace(Min, Max);
	InvalidateAllLevelViewports();
}

/** @brief ブロックの新しい深度を確定前の一時値として保持する。 */
void FLeeMapEditorTool::PreviewActiveGripBlockDepth(double InDepthX)
{
	const FGuid ActiveId = GetActiveGripBlockId();
	if (!ActiveId.IsValid() || !FMath::IsFinite(InDepthX) || FMath::Abs(InDepthX) > HALF_WORLD_MAX)
	{
		return;
	}

	PreviewGripBlockId = ActiveId;
	PreviewGripBlockPlaneX = InDepthX;
	InvalidateAllLevelViewports();
}

/** @brief 対象が切り替わっていないことを確認して深度を確定する。 */
FString FLeeMapEditorTool::CommitGripBlockDepthPreview()
{
	if (!PreviewGripBlockPlaneX.IsSet() || !PreviewGripBlockId.IsValid())
	{
		CancelGripBlockSizePreview();
		return FString();
	}

	const FGuid TargetId = PreviewGripBlockId;
	const double TargetX = PreviewGripBlockPlaneX.GetValue();
	PreviewGripBlockId.Invalidate();
	PreviewGripBlockPlaneX.Reset();
	bDraggingGripBlockViewport = false;
	DragGripBlockEdgeMask = 0;

	if (TargetId != GetActiveGripBlockId())
	{
		InvalidateAllLevelViewports();
		NotifyChanged();
		return TEXT("当前活动区块已变更，已取消本次深度拖拽调整");
	}

	return SetActiveGripBlockDepth(TargetX);
}

/** @brief 仮の範囲と深度をまとめて解除し、保存された表示に戻す。 */
void FLeeMapEditorTool::CancelGripBlockSizePreview()
{
	const bool bHadPreview = PreviewGripBlockBounds.IsSet() || PreviewGripBlockPlaneX.IsSet() || bDraggingGripBlockViewport;
	PreviewGripBlockId.Invalidate();
	PreviewGripBlockBounds.Reset();
	PreviewGripBlockPlaneX.Reset();
	bDraggingGripBlockViewport = false;
	DragGripBlockEdgeMask = 0;
	if (bHadPreview)
	{
		InvalidateAllLevelViewports();
		NotifyChanged();
	}
}

/** @brief ドラッグ開始時の対象を照合して調整後の範囲を確定する。 */
FString FLeeMapEditorTool::CommitGripBlockSizePreview()
{
	if (!PreviewGripBlockBounds.IsSet() || !PreviewGripBlockId.IsValid())
	{
		CancelGripBlockSizePreview();
		return FString();
	}

	const FGuid TargetId = PreviewGripBlockId;
	const FBox2D TargetBounds = PreviewGripBlockBounds.GetValue();
	PreviewGripBlockId.Invalidate();
	PreviewGripBlockBounds.Reset();
	bDraggingGripBlockViewport = false;
	DragGripBlockEdgeMask = 0;

	if (TargetId != GetActiveGripBlockId())
	{
		InvalidateAllLevelViewports();
		NotifyChanged();
		return TEXT("当前活动区块已变更，已取消本次拖拽调整");
	}

	return SetActiveGripBlockBounds(TargetBounds);
}

/** @brief 範囲の向きと最小寸法を検証し、所属する面を新しい境界で切り直す。 */
FString FLeeMapEditorTool::SetActiveGripBlockBounds(const TOptional<FBox2D>& InBounds)
{
	if (InBounds.IsSet())
	{
		const FVector2D& Min = InBounds->Min;
		const FVector2D& Max = InBounds->Max;
		if (Min.ContainsNaN() || Max.ContainsNaN() || Min.X >= Max.X || Min.Y >= Max.Y
			|| (Max.X - Min.X) < LeeMapEditor::MinGripBlockSizeCm - KINDA_SMALL_NUMBER
			|| (Max.Y - Min.Y) < LeeMapEditor::MinGripBlockSizeCm - KINDA_SMALL_NUMBER
			|| Min.GetAbsMax() > HALF_WORLD_MAX || Max.GetAbsMax() > HALF_WORLD_MAX)
		{
			LastGripBlockFeedback = TEXT("调整失败：区块范围无效或小于最小尺寸（10 cm）");
			NotifyChanged();
			return LastGripBlockFeedback;
		}
	}

	ULevel* Level = GetLeeBlockEditorLevelSafe();
	const FGuid ActiveId = GetActiveGripBlockId();
	ATargetPoint* Marker = LeeClimbSurfaceBake::FindGripBlockMarker(Level, ActiveId);
	if (!Marker || !FMath::IsFinite(Marker->GetActorLocation().X))
	{
		LastGripBlockFeedback = TEXT("调整失败：请先选择一个有效的显式区块");
		NotifyChanged();
		return LastGripBlockFeedback;
	}
	if (GEditor->IsTransactionActive())
	{
		LastGripBlockFeedback = TEXT("调整失败：编辑器已在其他事务中，请先结束当前操作");
		NotifyChanged();
		return LastGripBlockFeedback;
	}

	const TOptional<FBox2D> OldBounds = LeeClimbSurfaceBake::ReadBlockBounds(Marker);
	if (!InBounds.IsSet() && !OldBounds.IsSet())
	{
		LastGripBlockFeedback = TEXT("当前区块已使用自动范围");
		NotifyChanged();
		return LastGripBlockFeedback;
	}
	if (InBounds.IsSet() && OldBounds.IsSet()
		&& InBounds->Min.Equals(OldBounds->Min, 0.01f)
		&& InBounds->Max.Equals(OldBounds->Max, 0.01f))
	{
		LastGripBlockFeedback = TEXT("区块范围未变");
		NotifyChanged();
		return LastGripBlockFeedback;
	}

	/** @brief 範囲変更の影響を受けるホールドと投影元の形状。 */
	struct FBlockMemberGeometry
	{
		/** @brief 再投影するブロック内のホールド。 */
		AActor* Hold = nullptr;
		/** @brief 範囲適用前に取得した元の三角形の頂点列。 */
		TArray<FVector> Vertices;
	};
	TArray<FBlockMemberGeometry> Members;
	for (AActor* Actor : Level->Actors)
	{
		if (!LeeClimbSurfaceBake::IsHoldActor(Actor) || LeeClimbSurfaceBake::ReadHoldBlockId(Actor) != ActiveId)
		{
			continue;
		}
		FBlockMemberGeometry& Member = Members.AddDefaulted_GetRef();
		Member.Hold = Actor;
		FString Error;
		if (!LeeClimbSurfaceBake::ClipAttachedRock(Actor, Member.Vertices, Error))
		{
			LastGripBlockFeedback = FString::Printf(TEXT("调整失败：[%s] %s"), *Actor->GetActorLabel(), *Error);
			InvalidateAllLevelViewports();
			NotifyChanged();
			return LastGripBlockFeedback;
		}
	}

	TUniquePtr<FScopedTransaction> Transaction = MakeUnique<FScopedTransaction>(
		TEXT("SplitClimbMapEditor"),
		NSLOCTEXT("SplitClimbMapEditor", "GripBlockBoundsTransaction", "SplitClimb 抓握区块 实时范围"),
		Marker);
	if (!Transaction->IsOutstanding())
	{
		LastGripBlockFeedback = TEXT("调整失败：事务开启失败");
		NotifyChanged();
		return LastGripBlockFeedback;
	}

	const double PlaneX = Marker->GetActorLocation().X;
	LeeClimbSurfaceBake::SetBlockBounds(*Marker, InBounds);
	for (const FBlockMemberGeometry& Member : Members)
	{
		Member.Hold->Modify();
		FString Message;
		if (!LeeClimbSurfaceBake::ProjectToPlane(Member.Hold, PlaneX, Member.Vertices, Message))
		{
			Transaction.Reset();
			GEditor->UndoTransaction(/*bPollForCompletion*/ false);
			LastGripBlockFeedback = FString::Printf(TEXT("调整失败：[%s] %s，已回滚本次调整"), *Member.Hold->GetActorLabel(), *Message);
			NotifyChanged();
			InvalidateAllLevelViewports();
			return LastGripBlockFeedback;
		}
	}
	Transaction.Reset();

	LastCheck = LeeMapEditor::FLeeCheckResult();
	LastNoticeMessage.Reset();
	if (InBounds.IsSet())
	{
		const FVector2D FinalSize = InBounds->GetSize();
		LastGripBlockFeedback = FString::Printf(TEXT("已设置区块 [%s] 宽 %.1f cm × 高 %.1f cm，已更新 %d 个抓点"),
			*Marker->GetActorLabel(), FinalSize.X, FinalSize.Y, Members.Num());
	}
	else
	{
		LastGripBlockFeedback = FString::Printf(TEXT("区块 [%s] 已恢复自动范围，已更新 %d 个抓点"),
			*Marker->GetActorLabel(), Members.Num());
	}
	NotifyChanged();
	InvalidateAllLevelViewports();
	return LastGripBlockFeedback;
}

/** @brief ブロックの辺、角と奥行きの操作位置に選択用の図形を描く。 */
void FLeeMapEditorTool::RenderGripBlockHandles(FPrimitiveDrawInterface* PDI)
{
	if (!PDI || !bGripPlaneVisible)
	{
		return;
	}

	const FGuid ActiveId = GetActiveGripBlockId();
	if (!ActiveId.IsValid())
	{
		return;
	}

	double PlaneX = 0.0;
	const TOptional<FBox2D> BoundsOpt = GetActiveGripBlockDisplayBounds(&PlaneX);
	if (!BoundsOpt.IsSet())
	{
		return;
	}

	const FBox2D& Bounds = BoundsOpt.GetValue();
	const double MinY = Bounds.Min.X;
	const double MaxY = Bounds.Max.X;
	const double MinZ = Bounds.Min.Y;
	const double MaxZ = Bounds.Max.Y;
	const double MidY = (MinY + MaxY) * 0.5;
	const double MidZ = (MinZ + MaxZ) * 0.5;

	/** @brief 範囲の辺や角に置く操作ハンドルの位置と動作。 */
	struct FHandleSpec
	{
		/** @brief 平面上のハンドル位置を表す YZ 座標。 */
		FVector2D PosYz;
		/** @brief ドラッグで動かす辺の組み合わせ。 */
		int32 EdgeMask;
	};
	const FHandleSpec Handles[8] = {
		{ FVector2D(MinY, MidZ), LeeMapEditor::GripBlockEdge::MinY },
		{ FVector2D(MaxY, MidZ), LeeMapEditor::GripBlockEdge::MaxY },
		{ FVector2D(MidY, MinZ), LeeMapEditor::GripBlockEdge::MinZ },
		{ FVector2D(MidY, MaxZ), LeeMapEditor::GripBlockEdge::MaxZ },
		{ FVector2D(MinY, MinZ), LeeMapEditor::GripBlockEdge::MinY | LeeMapEditor::GripBlockEdge::MinZ },
		{ FVector2D(MaxY, MinZ), LeeMapEditor::GripBlockEdge::MaxY | LeeMapEditor::GripBlockEdge::MinZ },
		{ FVector2D(MinY, MaxZ), LeeMapEditor::GripBlockEdge::MinY | LeeMapEditor::GripBlockEdge::MaxZ },
		{ FVector2D(MaxY, MaxZ), LeeMapEditor::GripBlockEdge::MaxY | LeeMapEditor::GripBlockEdge::MaxZ }
	};

	const bool bHitTesting = PDI->IsHitTesting();
	for (const FHandleSpec& Spec : Handles)
	{
		const bool bIsDragged = bDraggingGripBlockViewport && (DragGripBlockEdgeMask == Spec.EdgeMask);
		const FVector WorldPos(PlaneX, Spec.PosYz.X, Spec.PosYz.Y);
		const FLinearColor Color = bIsDragged ? FLinearColor(1.0f, 1.0f, 0.35f) : FLinearColor(1.0f, 0.80f, 0.25f);
		const float PointSize = bHitTesting ? 16.0f : (bIsDragged ? 14.0f : 11.0f);

		PDI->SetHitProxy(new HLeeGripBlockResizeProxy(ActiveId, Spec.EdgeMask));
		PDI->DrawPoint(WorldPos, Color, PointSize, SDPG_Foreground);
		PDI->SetHitProxy(nullptr);
	}

	// 世界 X 深度ハンドル（中心および -X 側オフセット点に配置し、側面・斜め視角から直接前後ドラッグできる）
	const bool bIsDepthDragged = bDraggingGripBlockViewport && (DragGripBlockEdgeMask == LeeMapEditor::GripBlockEdge::DepthX);
	const FLinearColor DepthColor = bIsDepthDragged ? FLinearColor(0.35f, 1.0f, 1.0f) : FLinearColor(0.20f, 0.90f, 1.0f);
	const FVector CenterWorld(PlaneX, MidY, MidZ);
	const FVector FrontHandleWorld(PlaneX - 35.0, MidY, MidZ);
	const FVector BackAxisEnd(PlaneX + 35.0, MidY, MidZ);
	if (!bHitTesting)
	{
		PDI->DrawLine(FrontHandleWorld, BackAxisEnd, DepthColor, SDPG_Foreground, bIsDepthDragged ? 2.5f : 1.8f);
		const FMatrix FrontArrow(FVector(-1.0, 0.0, 0.0), FVector(0.0, -1.0, 0.0), FVector(0.0, 0.0, 1.0), CenterWorld);
		const FMatrix BackArrow(FVector(1.0, 0.0, 0.0), FVector(0.0, 1.0, 0.0), FVector(0.0, 0.0, 1.0), CenterWorld);
		DrawDirectionalArrow(PDI, FrontArrow, DepthColor, 35.0f, 6.0f, SDPG_Foreground, bIsDepthDragged ? 2.2f : 1.5f);
		DrawDirectionalArrow(PDI, BackArrow, DepthColor, 35.0f, 6.0f, SDPG_Foreground, bIsDepthDragged ? 2.2f : 1.5f);
	}
	const float DepthPointSize = bHitTesting ? 18.0f : (bIsDepthDragged ? 15.0f : 12.0f);
	PDI->SetHitProxy(new HLeeGripBlockResizeProxy(ActiveId, LeeMapEditor::GripBlockEdge::DepthX));
	PDI->DrawPoint(CenterWorld, DepthColor, DepthPointSize, SDPG_Foreground);
	PDI->DrawPoint(FrontHandleWorld, DepthColor, DepthPointSize, SDPG_Foreground);
	PDI->SetHitProxy(nullptr);
}

/** @brief 編集中の平面とブロックの情報を画面上に表示する。 */
void FLeeMapEditorTool::DrawGripPlaneHUD(FEditorViewportClient* InViewportClient, FViewport* InViewport, const FSceneView* InView, FCanvas* Canvas)
{
	if (!bGripPlaneVisible || (!PreviewGripBlockBounds.IsSet() && !PreviewGripBlockPlaneX.IsSet()) || !InView || !Canvas)
	{
		return;
	}

	double PlaneX = 0.0;
	const TOptional<FBox2D> BoundsOpt = GetActiveGripBlockDisplayBounds(&PlaneX);
	if (!BoundsOpt.IsSet())
	{
		return;
	}

	const FBox2D& Bounds = BoundsOpt.GetValue();
	const FVector2D SizeYz = Bounds.GetSize();
	const FVector AnchorWorld(PlaneX, Bounds.GetCenter().X, Bounds.Max.Y);
	FVector2D Pixel;
	if (!InView->WorldToPixel(AnchorWorld, Pixel))
	{
		return;
	}

	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 10);
	const float DpiScale = FMath::Max(Canvas->GetDPIScale(), 1.0f);
	FString Label;
	FLinearColor TextColor(1.0f, 0.68f, 0.15f);
	if (PreviewGripBlockPlaneX.IsSet())
	{
		TextColor = FLinearColor(0.25f, 0.95f, 1.0f);
		Label = bDraggingGripBlockViewport
			? FString::Printf(TEXT("区块深度：世界 X = %.1f cm（松开应用，Esc 取消）"), PlaneX)
			: FString::Printf(TEXT("区块深度预览：世界 X = %.1f cm"), PlaneX);
	}
	else
	{
		Label = bDraggingGripBlockViewport
			? FString::Printf(TEXT("区块尺寸：宽 %.1f cm × 高 %.1f cm（松开应用，Esc 取消）"), SizeYz.X, SizeYz.Y)
			: FString::Printf(TEXT("区块预览：宽 %.1f cm × 高 %.1f cm"), SizeYz.X, SizeYz.Y);
	}
	FCanvasTextItem TextItem((Pixel / DpiScale) + FVector2D(0.0, -22.0), FText::FromString(Label), Font, TextColor);
	TextItem.bCentreX = true;
	TextItem.EnableShadow(FLinearColor::Black);
	Canvas->DrawItem(TextItem);
}

/** @brief ハンドルの押下と解放を判定し、調整の開始と確定を制御する。 */
bool FLeeMapEditorTool::TryHandleGripBlockViewportInputKey(FEditorViewportClient* InViewportClient, FViewport* InViewport, FKey InKey, EInputEvent InEvent)
{
	if (!InViewportClient || !InViewport || !bGripPlaneVisible)
	{
		return false;
	}

	if (InKey == EKeys::Escape && InEvent == IE_Pressed
		&& (bDraggingGripBlockViewport || PreviewGripBlockBounds.IsSet() || PreviewGripBlockPlaneX.IsSet()))
	{
		CancelGripBlockSizePreview();
		return true;
	}

	if (InKey == EKeys::LeftMouseButton)
	{
		if (InEvent == IE_Pressed)
		{
			const bool bAltHeld = InViewport->KeyState(EKeys::LeftAlt) || InViewport->KeyState(EKeys::RightAlt);
			if (bAltHeld)
			{
				return false;
			}

			const int32 MouseX = InViewport->GetMouseX();
			const int32 MouseY = InViewport->GetMouseY();
			HHitProxy* HitProxy = InViewport->GetHitProxy(MouseX, MouseY);
			if (!HitProxy || !HitProxy->IsA(HLeeGripBlockResizeProxy::StaticGetType()))
			{
				return false;
			}

			const HLeeGripBlockResizeProxy* ResizeProxy = static_cast<const HLeeGripBlockResizeProxy*>(HitProxy);
			const FGuid ActiveId = GetActiveGripBlockId();
			if (!ActiveId.IsValid() || ResizeProxy->BlockId != ActiveId)
			{
				return false;
			}

			double PlaneX = 0.0;
			const TOptional<FBox2D> StartBoundsOpt = GetActiveGripBlockDisplayBounds(&PlaneX);
			if (!StartBoundsOpt.IsSet())
			{
				return false;
			}

			const FBox2D StartBounds = StartBoundsOpt.GetValue();
			bDraggingGripBlockViewport = true;
			bSuppressNextGripBlockClick = true;
			DragGripBlockEdgeMask = ResizeProxy->EdgeMask;
			DragGripBlockPlaneX = PlaneX;
			DragGripBlockStartBounds = StartBounds;
			PreviewGripBlockId = ActiveId;

			if (ResizeProxy->EdgeMask == LeeMapEditor::GripBlockEdge::DepthX)
			{
				DragGripBlockDepthGrabOffset = 0.0;
				const FVector2D CenterYz = StartBounds.GetCenter();
				FVector RayStart = FVector::ZeroVector;
				FVector RayDir = FVector::ForwardVector;
				bool bIsOrtho = false;
				double HitX = PlaneX;
				if (ComputeViewportRay(InViewportClient, InViewport, MouseX, MouseY, RayStart, RayDir, bIsOrtho)
					&& ProjectRayOntoWorldXAxis(RayStart, RayDir, bIsOrtho, CenterYz.X, CenterYz.Y, HitX))
				{
					DragGripBlockDepthGrabOffset = HitX - PlaneX;
				}
				PreviewGripBlockPlaneX = PlaneX;
			}
			else
			{
				FVector2D HandleYz = StartBounds.GetCenter();
				if (ResizeProxy->EdgeMask & LeeMapEditor::GripBlockEdge::MinY) { HandleYz.X = StartBounds.Min.X; }
				else if (ResizeProxy->EdgeMask & LeeMapEditor::GripBlockEdge::MaxY) { HandleYz.X = StartBounds.Max.X; }
				if (ResizeProxy->EdgeMask & LeeMapEditor::GripBlockEdge::MinZ) { HandleYz.Y = StartBounds.Min.Y; }
				else if (ResizeProxy->EdgeMask & LeeMapEditor::GripBlockEdge::MaxZ) { HandleYz.Y = StartBounds.Max.Y; }

				DragGripBlockGrabOffset = FVector2D::ZeroVector;
				FVector RayStart = FVector::ZeroVector;
				FVector RayDir = FVector::ForwardVector;
				bool bIsOrtho = false;
				if (ComputeViewportRay(InViewportClient, InViewport, MouseX, MouseY, RayStart, RayDir, bIsOrtho)
					&& FMath::Abs(RayDir.X) > 1.0e-5)
				{
					const double T = (PlaneX - RayStart.X) / RayDir.X;
					if (bIsOrtho || T > 0.0)
					{
						const FVector2D HitYz(RayStart.Y + RayDir.Y * T, RayStart.Z + RayDir.Z * T);
						DragGripBlockGrabOffset = HitYz - HandleYz;
					}
				}
				PreviewGripBlockBounds = StartBounds;
			}

			InvalidateAllLevelViewports();
			NotifyChanged();
			return true;
		}

		if (InEvent == IE_Released && bDraggingGripBlockViewport)
		{
			bDraggingGripBlockViewport = false;
			bSuppressNextGripBlockClick = true;
			if (DragGripBlockEdgeMask == LeeMapEditor::GripBlockEdge::DepthX)
			{
				const bool bUnchanged = PreviewGripBlockPlaneX.IsSet()
					&& FMath::IsNearlyEqual(PreviewGripBlockPlaneX.GetValue(), DragGripBlockPlaneX, 0.01);
				if (bUnchanged)
				{
					CancelGripBlockSizePreview();
				}
				else
				{
					CommitGripBlockDepthPreview();
				}
			}
			else
			{
				const bool bUnchanged = PreviewGripBlockBounds.IsSet()
					&& PreviewGripBlockBounds->Min.Equals(DragGripBlockStartBounds.Min, 0.01f)
					&& PreviewGripBlockBounds->Max.Equals(DragGripBlockStartBounds.Max, 0.01f);
				if (bUnchanged)
				{
					CancelGripBlockSizePreview();
				}
				else
				{
					CommitGripBlockSizePreview();
				}
			}
			return true;
		}
	}

	return false;
}

/** @brief マウスを操作軸または平面へ投影し、ドラッグ対象の仮値を更新する。 */
bool FLeeMapEditorTool::HandleGripBlockViewportMouseMove(FEditorViewportClient* InViewportClient, FViewport* InViewport, int32 InMouseX, int32 InMouseY)
{
	if (!bDraggingGripBlockViewport)
	{
		return false;
	}

	FVector RayStart = FVector::ZeroVector;
	FVector RayDir = FVector::ForwardVector;
	bool bIsOrtho = false;
	if (!ComputeViewportRay(InViewportClient, InViewport, InMouseX, InMouseY, RayStart, RayDir, bIsOrtho))
	{
		return true;
	}

	if (DragGripBlockEdgeMask == LeeMapEditor::GripBlockEdge::DepthX)
	{
		if (!PreviewGripBlockPlaneX.IsSet())
		{
			return false;
		}
		const FVector2D CenterYz = DragGripBlockStartBounds.GetCenter();
		double HitX = 0.0;
		if (ProjectRayOntoWorldXAxis(RayStart, RayDir, bIsOrtho, CenterYz.X, CenterYz.Y, HitX))
		{
			const double NewX = HitX - DragGripBlockDepthGrabOffset;
			if (FMath::IsFinite(NewX) && FMath::Abs(NewX) <= HALF_WORLD_MAX)
			{
				PreviewGripBlockPlaneX = NewX;
				InvalidateAllLevelViewports();
				NotifyChanged();
			}
		}
		return true;
	}

	if (!PreviewGripBlockBounds.IsSet())
	{
		return false;
	}
	if (FMath::Abs(RayDir.X) <= 1.0e-5)
	{
		return true;
	}

	const double T = (DragGripBlockPlaneX - RayStart.X) / RayDir.X;
	if (!bIsOrtho && T <= 0.0)
	{
		return true;
	}

	const FVector2D HitYz(RayStart.Y + RayDir.Y * T, RayStart.Z + RayDir.Z * T);
	const FVector2D TargetYz = HitYz - DragGripBlockGrabOffset;

	FVector2D NewMin = DragGripBlockStartBounds.Min;
	FVector2D NewMax = DragGripBlockStartBounds.Max;
	if (DragGripBlockEdgeMask & LeeMapEditor::GripBlockEdge::MinY)
	{
		NewMin.X = FMath::Min(TargetYz.X, NewMax.X - LeeMapEditor::MinGripBlockSizeCm);
	}
	if (DragGripBlockEdgeMask & LeeMapEditor::GripBlockEdge::MaxY)
	{
		NewMax.X = FMath::Max(TargetYz.X, NewMin.X + LeeMapEditor::MinGripBlockSizeCm);
	}
	if (DragGripBlockEdgeMask & LeeMapEditor::GripBlockEdge::MinZ)
	{
		NewMin.Y = FMath::Min(TargetYz.Y, NewMax.Y - LeeMapEditor::MinGripBlockSizeCm);
	}
	if (DragGripBlockEdgeMask & LeeMapEditor::GripBlockEdge::MaxZ)
	{
		NewMax.Y = FMath::Max(TargetYz.Y, NewMin.Y + LeeMapEditor::MinGripBlockSizeCm);
	}

	if (!NewMin.ContainsNaN() && !NewMax.ContainsNaN()
		&& NewMin.X < NewMax.X && NewMin.Y < NewMax.Y
		&& NewMin.GetAbsMax() <= HALF_WORLD_MAX && NewMax.GetAbsMax() <= HALF_WORLD_MAX)
	{
		PreviewGripBlockBounds.Emplace(NewMin, NewMax);
		InvalidateAllLevelViewports();
		NotifyChanged();
	}
	return true;
}
// 2026.12.10 Lee end

/** @brief ツールの状態変化を購読中のパネルへ通知する。 */
void FLeeMapEditorTool::NotifyChanged()
{
	OnStateChanged.Broadcast();
}

/** @brief 選択された強度に対応するタグを返す。 */
FName FLeeMapEditorTool::GetCurrentHoldTag() const
{
	return (HoldType == LeeMapEditor::ELeeHoldType::Strong)
		? LeeMapEditor::HoldStrongTag
		: LeeMapEditor::HoldWeakTag;
}
// 2026.12.18 李奕勋 end
