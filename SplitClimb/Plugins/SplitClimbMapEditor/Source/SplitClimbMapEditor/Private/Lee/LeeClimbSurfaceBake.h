#pragma once

#include "CoreMinimal.h"

class AActor;
class UPrimitiveComponent;
class UStaticMeshComponent;

/**
 * @brief 抓点（Hold）の盒体局所空間で岩体メッシュの LOD0 三角形を六面クリップし、
 *        盒体外向き（局所 +Y）の岩面だけを原生ランタイム衝突コンポーネントへ焼き込む静的ユーティリティ。
 *
 *        - 出力は抓点に Instance Component（RF_Transactional）として追加される非表示の
 *          UProceduralMeshComponent。bUseComplexAsSimpleCollision = true、Query Only、
 *          Climbable（ECC_GameTraceChannel1）のみ Block、他チャンネルはすべて Ignore（Pawn も非阻挡）。
 *        - 頂点は盒体局所座標で保持し、コンポーネントは盒体へ同一変換でアタッチするため、
 *          岩体・抓点の移動に追従する。セクションデータは UPROPERTY で保存され、
 *          再読込後は登録時に衝突が再生成される。
 *        - トランザクションは呼び出し側が管理する（このクラス内では開かない）。
 *          変更対象には各所で Modify() を呼び、undo を可能にする。
 *        - 岩面の判定は三角形の「UE 正面向き規約」（頂点順 A,B,C の外向き法線 = (C-A)×(B-A)）に基づき、
 *          変換後の頂点位置から直接外積を計算するため、岩体側の負スケール（鏡像）も自動的に反映される。
 */
class LeeClimbSurfaceBake
{
public:
	/** @brief 焼き込み結果コンポーネントを識別するタグ名（FindSurface の検索キー）。 */
	static const FName SurfaceTag;

	/**
	 * @brief 指定抓点の盒体局所六面で岩体メッシュをクリップし、外向き（局所 +Y）岩面を焼き込む。
	 *        焼き込み済み面が既にある場合は同じコンポーネントを再利用して再生成する。
	 *        裁切結果が空の場合は旧面を ClearAllMeshSections で消す。
	 *        盒体は常に抓握を担わないため、成功時・空結果時のいずれも
	 *        盒体の Climbable 応答を Block から Ignore へ変更する（他の衝突設定は変更しない）。
	 * @param Hold 対象抓点アクタ（ルート優先で UBoxComponent を使用）。
	 * @param Rock 貼り付け先の静的メッシュコンポーネント（LOD0 MeshDescription を使用）。
	 * @param OutMessage 結果の説明文（パネル表示用）。
	 * @return 処理完了で true（空結果のクリアを含む）。入力不正・MeshDescription 不備・
	 *         PIE 等のゲームワールドでの呼び出しは false。
	 */
	static bool Bake(AActor* Hold, UStaticMeshComponent* Rock, FString& OutMessage);

	/**
	 * @brief 抓点に焼き込み済みの面コンポーネントを探す。
	 * @param Hold 対象抓点アクタ。
	 * @return 見つかった焼き込み面（SurfaceTag 付き UProceduralMeshComponent）。
	 *         未焼き込み・参照失効時は nullptr。
	 */
	static UPrimitiveComponent* FindSurface(AActor* Hold);
};
