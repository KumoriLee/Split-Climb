#pragma once
// 2026.12.18 李奕勋 start

#include "CoreMinimal.h"
#include "Delegates/Delegate.h"
#include "Tools/Modes.h"

class UPrimitiveComponent;
class AActor;

/** @brief ツール状態変化通知（パネル UI 同期用）。 */
DECLARE_MULTICAST_DELEGATE(FLeeToolStateChanged);

/**
 * @brief SplitClimb マップエディタ用の共通定数・列挙・構造体。
 */
namespace LeeMapEditor
{
	/** @brief 抓点の強弱種別。 */
	enum class ELeeHoldType : uint8
	{
		Strong, //!< 強（GripStrong）
		Weak    //!< 弱（GripWeak）
	};

	/** @brief ビューポートクリックで拾う対象の種別。 */
	// 2026.12.10 Lee start
	// 参照抓点の指定はリスト行の「参照」チェックへ統一したため、Reference 拾取モードを廃止する。元のコードは消さない
	//enum class ELeePickMode : uint8
	//{
	//	None,      //!< 拾取なし（通常の配置フロー）
	//	Rock,      //!< 貼り付け先の岩体コンポーネントを明示指定
	//	Hold,      //!< 編集対象の既存抓点を選択
	//	Reference  //!< 測量の指定参照抓点を選択
	//	// 2026.12.01 李奕勋 start
	//	// 2026.12.05 李奕勋 start
	//	// 路線抓握平面の「基準設定」は廃止した（平面 X はレベル内の抓点に保存済みの値から自動で決まる）。
	//	// 基準元抓点を選ぶ拾取モードは使わない。元のコードは消さない
	//	//, RouteBase //!< 路線抓握平面の基準元となる既存抓点を選択
	//	// 2026.12.05 李奕勋 end
	//	// 2026.12.01 李奕勋 end
	//};
	enum class ELeePickMode : uint8
	{
		None, //!< 拾取なし（通常の配置フロー）
		Rock, //!< 貼り付け先の岩体コンポーネントを明示指定
		Hold  //!< 編集対象の既存抓点を選択
	};

	// 検査は抓点の盒体設定＋抓握平面の ±X 往復 Climbable クエリ 1 本へ統合したため、
	// BlockPawn / IgnoreCollision の切替列挙は使用しない。元のコードは消さない
	///** @brief 検査ボックスのクエリモード。 */
	//enum class ELeeCheckMode : uint8
	//{
	//	Climbable,       //!< Climbable チャンネル（ECC_GameTraceChannel1）でクエリ
	//	BlockPawn,       //!< Pawn 阻挡応答でクエリ
	//	IgnoreCollision  //!< 衝突を無視しバウンディング箱の幾何交差のみ確認
	//};
	// 2026.12.10 Lee end

	/** @brief 測量参照の選び方。 */
	enum class ELeeRefMode : uint8
	{
		Nearest3,  //!< 自身を除く最も近い 3 つの抓点
		Specified  //!< ユーザー指定の参照抓点
	};

	// 2026.12.05 李奕勋 start
	// 2026.12.10 Lee start
	// 普通岩体の配置は Place Actors および岩壁素材ウィンドウからのドラッグ配置へ一本化したため、
	// パネル配置種別から Rock を外し、貼面ツールが必要な Hold と Decoration に絞る。元のコードは消さない
	///** @brief 配置対象の種別（抓点 / 岩体ネイティブ配置 / 装飾用モデル）。 */
	////enum class ELeePlacementKind : uint8
	////{
	////	Hold, //!< 抓点（BP_ClimbHold）
	////	Rock  //!< 岩体（LP_RocksandCliffs のメッシュ）
	////};
	//enum class ELeePlacementKind : uint8
	//{
	//	Hold,       //!< 抓点（BP_ClimbHold）
	//	Rock,       //!< 岩体（LP_RocksandCliffs のメッシュ）
	//	Decoration  //!< 装飾用モデル（衝突なし・抓点配置不可）
	//};
	/** @brief 配置対象の種別（抓点 / 装飾用モデル）。 */
	enum class ELeePlacementKind : uint8
	{
		Hold,      //!< 抓点（BP_ClimbHold）
		Decoration //!< 装飾用モデル（衝突なし・抓点配置不可）
	};

	/** @brief 抓握区块のリアルタイムドラッグ伸縮で操作する辺のビットマスク。 */
	namespace GripBlockEdge
	{
		constexpr int32 MinY   = 1 << 0; //!< -Y 辺
		constexpr int32 MaxY   = 1 << 1; //!< +Y 辺
		constexpr int32 MinZ   = 1 << 2; //!< -Z 辺
		constexpr int32 MaxZ   = 1 << 3; //!< +Z 辺
		constexpr int32 DepthX = 1 << 4; //!< 世界 X 深度ハンドル（平面中心）
	}

	/** @brief 抓握区块をドラッグ伸縮するときの最小幅・最小高さ（cm）。 */
	constexpr double MinGripBlockSizeCm = 10.0;
	// 2026.12.10 Lee end
	// 2026.12.05 李奕勋 end

	/** @brief エディタモード ID。 */
	static const FEditorModeID ModeID = FName(TEXT("EM_LeeSplitClimbMapEditor"));

	/** @brief パネルのタブ ID。 */
	static const FName TabID = FName(TEXT("LeeSplitClimbMapEditorPanel"));
	// 2026.11.25 Lee start
	/** @brief 岩壁素材タブを識別する。 */
	static const FName RockLibraryTabID(TEXT("LeeSplitClimbRockLibrary"));
	// 2026.11.25 Lee end

	/** @brief 強抓点のタグ名。 */
	static const FName HoldStrongTag = FName(TEXT("GripStrong"));

	/** @brief 弱抓点のタグ名。 */
	static const FName HoldWeakTag = FName(TEXT("GripWeak"));

	// 2026.12.05 李奕勋 start
	/** @brief 装飾用モデル（衝突なし・抓点配置不可）を識別するタグ名（アクタ・コンポーネント共通）。 */
	static const FName DecorationTag = FName(TEXT("SplitClimbDecoration"));
	// 2026.12.05 李奕勋 end

	/** @brief 強抓点の既定全寸法（幅 X × 厚さ Y × 高さ Z、cm）。 */
	static const FVector StrongPresetSize(44.0, 26.0, 56.0);

	/** @brief 弱抓点の既定全寸法（幅 X × 厚さ Y × 高さ Z、cm）。 */
	static const FVector WeakPresetSize(300.0, 40.0, 36.0);

	/** @brief BP_ClimbHold ブループリントのアセットパス。 */
	static const FString HoldBlueprintPath = TEXT("/Game/Maps/ClimbSample/BP_ClimbHold.BP_ClimbHold");

	/** @brief 実抓点クラス（BP_ClimbHold 生成クラス）のパス接頭辞。 */
	static const FString HoldClassPathPrefix = TEXT("/Game/Maps/ClimbSample/BP_ClimbHold");

	/** @brief 接線方向オフセットの既定ステップ（cm）。 */
	static const double DefaultStepCm = 1.0;

	/** @brief 法線回り回転角の既定ステップ（度）。 */
	static const double DefaultAngleStepDeg = 5.0;

	/** @brief 外側逆引きプローブを盒体から離して開始する距離（cm）。 */
	static const double ReverseProbeClearance = 100.0;

	// 2026.12.01 李奕勋 start
	/** @brief 抓握平面インジケータ（平面グリッド）の最小半辺長（cm）。 */
	static const double RoutePlaneIndicatorHalfSize = 100.0;

	// 2026.12.05 李奕勋 start
	// 路線抓握平面モード（盒体の外正面を基準 X へ揃える）は廃止した。
	// 抓点盒体は従来どおり岩面選区に追従し、掴める面（烘焙済み生成面）だけを固定 X 平面へ投影する。
	// プレビュー・適用・描画・状態表示で共有していた共通計算結果は使わない。元のコードは消さない
	///** @brief 路線抓握平面モードの共通計算結果。 */
	//struct FLeeRoutePlaneBasis
	//{
	//	FVector Center = FVector::ZeroVector;      //!< 盒体中心（ワールド）
	//	FVector TargetPoint = FVector::ZeroVector; //!< 目標点（岩面選点＋接線オフセット。横 Y・高さ Z を保持）
	//	FVector FaceCenter = FVector::ZeroVector;  //!< 外正面（局所 +Y 面）中心（ワールド）
	//	FVector AxisN = FVector::XAxisVector;      //!< 平面法線＝盒体局所 +Y（常に世界 -X）
	//	FVector AxisU2 = FVector::YAxisVector;     //!< 面内横軸（回転角適用後）
	//	FVector AxisV2 = FVector::ZAxisVector;     //!< 面内縦軸（回転角適用後）
	//	bool bValid = false;                       //!< 有効フラグ
	//};

	/**
	 * @brief 抓握平面の移行／再烘焙における抓点 1 件分の結果（パネル表示・ログ用）。
	 */
	struct FLeeGripPlaneMigrateItem
	{
		TWeakObjectPtr<AActor> Hold; //!< 対象抓点（失効時は nullptr）
		FString Label;               //!< アクタラベル
		FString Message;             //!< 結果の説明文
		bool bChanged = false;       //!< レベルへ変更を加えたか
		bool bOk = false;            //!< 処理成立（空結果の確定を含む）
	};

	/**
	 * @brief 抓握平面の移行／再烘焙のレベル単位の集計。
	 *        変更の有無は呼び出し側がトランザクションと保存判断に使う。
	 */
	struct FLeeGripPlaneMigrateResult
	{
		bool bPlaneXResolved = false;  //!< レベルの平面 X が確定したか
		double PlaneX = 0.0;           //!< 確定した平面の世界 X（cm）
		FString PlaneSource;           //!< 平面 X の由来説明
		int32 ChangedCount = 0;        //!< 変更を加えた抓点数
		int32 FailedCount = 0;         //!< 失敗（拒否）した抓点数
		int32 SkippedCount = 0;        //!< 変更不要と判断した抓点数
		TArray<FLeeGripPlaneMigrateItem> Items; //!< 逐点の結果
	};
	// 2026.12.05 李奕勋 end
	// 2026.12.01 李奕勋 end

	/**
	 * @brief 岩面の錨（アンカー）情報。ヒットコンポーネント上の点・法線と接線座標系を持つ。
	 */
	struct FLeeSurfaceAnchor
	{
		TWeakObjectPtr<UPrimitiveComponent> Component; //!< 貼り付け先のヒットコンポーネント
		FVector Point = FVector::ZeroVector;           //!< 面上の基準点（ワールド）
		FVector Normal = FVector::ZAxisVector;         //!< 面法線（ワールド・外向き）
		FVector AxisU = FVector::XAxisVector;          //!< 接線・横方向（面内）
		FVector AxisV = FVector::YAxisVector;          //!< 接線・縦方向（面内・上向き基準）
		bool bValid = false;                           //!< 有効フラグ

		// 2026.11.27 李奕勋 start
		/**
		 * @brief 法線から接線座標系（AxisU / AxisV）を再計算する。
		 *        bForHoldPlacement = true のときは抓点用：床・天井に近い面（|N・世界Up| >= 0.999）でも
		 *        V = normalize(世界X × N)、U = N × V の右手系基底を採る。
		 *        行を (U, N, V) の順で並べたとき U × N = V が恒等的に成り立つため、
		 *        抓点盒体の +Y は面法線へ正確に一致し、負スケール（鏡像）も発生しない。
		 *        ±Z いずれの法線、X/Y いずれ方向への傾きでも右手系を保つ。
		 *        bForHoldPlacement = false のときは岩体配置用に従来アルゴリズムを維持する。
		 * @param bForHoldPlacement 抓点の配置・編集フローからの呼び出しかどうか。
		 */
		//void RecomputeAxes()
		void RecomputeAxes(bool bForHoldPlacement)
		{
			const FVector Up = FVector::ZAxisVector;
			const double DotNUp = FVector::DotProduct(Normal, Up);
			/** @brief 法線が鉛直に近いと上方向の面内射影がほぼゼロになるため、別の軸を基準にする。 */
			if (FMath::Abs(DotNUp) < 0.999)
			{
				// 鉛直成分を含む面：縦軸を世界アップの面内射影から採る
				AxisV = (Up - Normal * DotNUp).GetSafeNormal();
				AxisU = FVector::CrossProduct(Normal, AxisV);
			}
			// 2026.11.27 李奕勋 start
			else if (bForHoldPlacement)
			{
				// 抓点の床・天井面：旧方式（U = 世界X、V = N × U）は U × N = −V で
				// 行 (U, N, V) の行列式が負（鏡像）になり、N が X 方向に傾くと U·N ≠ 0 で
				// +Y が法線からずれていた。V = 世界X × N、U = N × V なら
				// U ⊥ N と右手系が恒等的に保証される。この分岐では N はほぼ ±Z のため
				// 世界X × N が縮退することはない
				AxisV = FVector::CrossProduct(FVector::XAxisVector, Normal).GetSafeNormal();
				AxisU = FVector::CrossProduct(Normal, AxisV);
			}
			// 2026.11.27 李奕勋 end
			else
			{
				// 床・天井面：横軸を世界 X から採る
				AxisU = FVector::XAxisVector;
				AxisV = FVector::CrossProduct(Normal, AxisU).GetSafeNormal();
			}
			// Component は任意（懸空抓点も面データだけでプレビュー可能）
			bValid = !Normal.IsNearlyZero() && !AxisU.IsNearlyZero() && !AxisV.IsNearlyZero();
		}
		// 2026.11.27 李奕勋 end

		/** @brief アンカーを無効化する。 */
		void Reset()
		{
			Component = nullptr;
			Point = FVector::ZeroVector;
			Normal = FVector::ZAxisVector;
			AxisU = FVector::XAxisVector;
			AxisV = FVector::YAxisVector;
			bValid = false;
		}
	};

	/**
	 * @brief 測量結果 1 件分（距離と符号付き高低差）。
	 */
	struct FLeeMeasureEntry
	{
		TWeakObjectPtr<AActor> Target; //!< 参照先アクタ
		double Distance = 0.0;         //!< 盒体中心間距離（cm）
		double DeltaZ = 0.0;           //!< 符号付き高低差（プレビュー基準、cm）
		bool bSpecified = false;       //!< ユーザー指定参照かどうか
	};

	/**
	 * @brief 検査ボックスの実行結果。
	 */
	struct FLeeCheckResult
	{
		bool bRan = false;             //!< 実行済みか
		bool bSuccess = false;         //!< 意図した設定と一致したか
		int32 HitCount = 0;            //!< ヒット件数
		FString FirstHitName;          //!< 先頭ヒットの表示名
		bool bSelfHit = false;         //!< 自身（抓点の箱）が命中したか
		FString Detail;                //!< 複数行の詳細テキスト
	};

}

/**
 * @brief 原生配置カテゴリのエントリ（岩体アセット）。グローバル名前空間で定義する。
 */
struct FLeeRockAssetEntry
{
	FText CategoryLabel; //!< カテゴリ表示名（崖壁・平台・小岩・岩板）
	FString AssetPath;   //!< メッシュのソフト参照パス
	FString MeshName;    //!< 表示用メッシュ名（アセット名）
	bool bMissing = false; //!< アセット欠損フラグ（読み込み時点で未判定の可能性あり）
};
// 2026.12.18 李奕勋 end
