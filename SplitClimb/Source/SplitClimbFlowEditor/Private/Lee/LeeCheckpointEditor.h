// 2026.12.18 李奕勋 start
#pragma once

#include "CoreMinimal.h"

class AActor;
class ALeeClimbCheckpoint;
class ALeeClimbFallZone;
class AGameModeBase;
class USceneComponent;
class UWorld;

/** @brief 現在の編集ワールドに対するチェックポイント操作。 */
namespace LeeCheckpointEditor
{
	/** @brief クリックで配置する対象。チェックポイント、台詞領域、ゴールを区別する。 */
	enum class EPlacementKind : uint8 { Checkpoint, Narrative, Goal };

	/**
	 * @brief 現在編集中のワールドをエディタから取得する。
	 * @return 編集中のワールド。取得できなければ nullptr。
	 */
	UWorld* GetWorld();
	/**
	 * @brief マップの指定を優先し、未指定ならプロジェクト既定のゲームモードを解決する。
	 * @param World 対象マップのワールド。
	 * @return 対象クラスの既定オブジェクト。解決できなければ nullptr。
	 */
	const AGameModeBase* GetGameMode(UWorld& World);
	/**
	 * @brief 編集中のマップへの所属、PIE の停止、レベルのロック状態を確認する。
	 * @param Actor 編集対象のアクタ。
	 * @return アクタを変更できる場合は true。
	 */
	bool CanEdit(const AActor* Actor);
	/**
	 * @brief エディタ上の選択を対象アクタと指定部品に合わせる。
	 * @param Actor 編集対象のアクタ。
	 * @param Component 対象のシーンコンポーネント。
	 */
	void Select(AActor& Actor, USceneComponent* Component = nullptr);
	/**
	 * @brief チェックポイントの復帰位置を示す部品をリフレクション経由で取得する。
	 * @param Checkpoint 対象のチェックポイント。
	 * @return 復帰基準のシーン部品。未設定なら nullptr。
	 */
	USceneComponent* GetSpawnPoint(ALeeClimbCheckpoint& Checkpoint);
	/**
	 * @brief 変更履歴に記録できる形でチェックポイントの通過順を書き込む。
	 * @param Checkpoint 対象のチェックポイント。
	 * @param Order 変更後の通過順。
	 */
	void SetOrder(ALeeClimbCheckpoint& Checkpoint, int32 Order);
	/**
	 * @brief 落下領域が優先する復帰先を読み取る。
	 * @param Zone 復帰先を設定する落下領域。
	 * @return 明示的な復帰先。既定の規則を使う時は nullptr。
	 */
	ALeeClimbCheckpoint* GetFallTarget(ALeeClimbFallZone& Zone);
	/**
	 * @brief 落下領域の復帰先を変更し、エディタに通知する。
	 * @param Zone 復帰先を設定する落下領域。
	 * @param Target 優先して復帰する地点。既定の規則に戻す時は nullptr。
	 */
	void SetFallTarget(ALeeClimbFallZone& Zone, ALeeClimbCheckpoint* Target);
	/**
	 * @brief 歩行可能な面でカプセルの収まりを確認し、一意の識別子と次の順番で配置する。
	 * @param World 対象マップのワールド。
	 * @param Origin ビューから伸ばすレイの始点。
	 * @param Direction 配置面を探すレイの方向。
	 * @param Result 配置の成否と理由を伝えるメッセージ。
	 * @return 作成したチェックポイント。配置できなければ nullptr。
	 */
	ALeeClimbCheckpoint* Place(UWorld& World, const FVector& Origin, const FVector& Direction, FText& Result);
	/**
	 * @brief クリックした面に合わせて台詞領域またはゴールを配置する。
	 * @param World 対象マップのワールド。
	 * @param Kind 配置するオブジェクトの種類。
	 * @param Origin ビューから伸ばすレイの始点。
	 * @param Direction 配置面を探すレイの方向。
	 * @param Result 配置の成否と理由を伝えるメッセージ。
	 * @return 生成した領域。配置できなければ nullptr。
	 */
	AActor* PlaceZone(UWorld& World, EPlacementKind Kind, const FVector& Origin, const FVector& Direction, FText& Result);
}
// 2026.12.18 李奕勋 end
