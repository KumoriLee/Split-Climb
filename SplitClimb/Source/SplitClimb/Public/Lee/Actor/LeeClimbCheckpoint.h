// 2026.12.18 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "Lee/Actor/LeeClimbTriggerVolume.h"
#include "LeeClimbCheckpoint.generated.h"

class UArrowComponent;
class USceneComponent;
class USoundBase;

/** @brief 足場の到達判定と復帰位置を設定するチェックポイント。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API ALeeClimbCheckpoint : public ALeeClimbTriggerVolume
{
	GENERATED_BODY()

public:
	/** @brief 復帰位置とエディタ用の向き表示を判定箱に取り付ける。 */
	ALeeClimbCheckpoint();

	/// @brief 演出や編集時に使う地点の識別子を取得する。
	/** @return このチェックポイントを識別する名前。 */
	FName GetCheckpointId() const { return CheckpointId; }

	/// @brief ルート上の前後関係を判定する順番を取得する。
	/** @return ルート上でのチェックポイントの順番。 */
	int32 GetCheckpointOrder() const { return CheckpointOrder; }

	/// @brief 地点到達時の楽曲指定を取得する。
	/** @return この区間に設定された BGM。 */
	USoundBase* GetCheckpointBgmOverride() const { return CheckpointBgmOverride; }

	/// @brief 復帰地点の位置と回転だけを取り出す。
	/** @return 復帰時に使うワールド座標と向き。 */
	FTransform GetSpawnTransform() const;

protected:
	/**
	 * @brief チェックポイントの接地条件を判定する。
	 * @param Character 判定対象の登攀キャラクター。
	 * @return 接地不要または地上移動中なら true。
	 */
	virtual bool MeetsActivationCondition(const ACharacter& Character) const override;
	/**
	 * @brief 到達したキャラクターとこの地点をゲームモードに通知する。
	 * @param Character 判定対象の登攀キャラクター。
	 * @param GameMode 進行を管理するゲームモード。
	 */
	virtual void Activate(ACharacter& Character, ALeeClimbGameMode& GameMode) override;
	/** @brief 復帰位置を点で、復帰時の正面を矢印で描く。 */
	virtual void DrawExtraDebug() const override;

private:
	/** @brief チェックポイントごとに一意の名前。 */
	UPROPERTY(EditAnywhere, Category = "Checkpoint")
	FName CheckpointId;

	/** @brief 高い区間ほど大きい値を設定する。 */
	UPROPERTY(EditAnywhere, Category = "Checkpoint", meta = (ClampMin = "0"))
	int32 CheckpointOrder = 0;

	/** @brief 到達時に切り替える地点専用の楽曲。 */
	UPROPERTY(EditAnywhere, Category = "Checkpoint")
	TObjectPtr<USoundBase> CheckpointBgmOverride;

	/** @brief 地上移動中のキャラクターだけを到達扱いにするか。 */
	UPROPERTY(EditAnywhere, Category = "Checkpoint")
	bool bRequireGrounded = true;

	/** @brief 復帰時の位置と向きを指定する基準点。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Checkpoint", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> SpawnPoint;

#if WITH_EDITORONLY_DATA
	/** @brief 編集時に復帰後の正面を示す矢印。 */
	UPROPERTY()
	TObjectPtr<UArrowComponent> SpawnArrow;
#endif
};
// 2026.12.18 李奕勋 end
