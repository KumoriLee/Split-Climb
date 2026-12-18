// 2026.12.18 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Lee/Interface/LeeClimbHoldInterface.h"
#include "LeeTimedClimbHold.generated.h"

class UBoxComponent;

/** @brief 時間制限付きホールドの崩落と復元の段階。 */
UENUM(BlueprintType)
enum class ELeeRockState : uint8
{
	/** @brief 左から健全、崩れ始め、崩落済み、復元待ちの順。 */
	Intact, Crumbling, Broken, Respawning
};

/** @brief 荷重に応じて崩落し、一定時間後に復元する足掛かり。 */
UCLASS()
class SPLITCLIMB_API ALeeTimedClimbHold : public AActor, public ILeeClimbHoldInterface
{
	GENERATED_BODY()

public:
	/** @brief 掴み判定用の箱と衝突しない岩の外観を作成する。 */
	ALeeTimedClimbHold();
	/**
	 * @brief 手の数に応じて損傷を進め、崩落後は待ち時間を経て判定と外観を戻す。
	 * @param DeltaSeconds 前回の更新からの経過秒数。
	 */
	virtual void Tick(float DeltaSeconds) override;
	/**
	 * @brief 正面寸法に合わせて判定箱と岩の表示倍率を調整する。
	 * @param Transform アクタに適用するワールド変換。
	 */
	virtual void OnConstruction(const FTransform& Transform) override;
	/**
	 * @brief 判定が有効な間に掴んだ手を荷重の計算対象に加える。
	 * @param Hand 掴み状態が変わった手。
	 */
	virtual void OnHandGrabbed_Implementation(UHandComponent* Hand) override;
	/**
	 * @brief 離れた手を荷重の計算対象から外す。
	 * @param Hand 掴み状態が変わった手。
	 */
	virtual void OnHandReleased_Implementation(UHandComponent* Hand) override;
	/**
	 * @brief 固定された岩の接触点速度を返す。
	 * @param WorldLocation 速度を求めるワールド座標。
	 * @return 常にゼロベクトル。
	 */
	virtual FVector GetHoldLinearVelocity_Implementation(FVector WorldLocation) const override { return FVector::ZeroVector; }

	/** @brief 掴める間だけ有効な判定箱。 */
	UPROPERTY(VisibleAnywhere, Category="Hold")
	TObjectPtr<UBoxComponent> Grip;
	/** @brief 亀裂と崩落を表示する岩のメッシュ。 */
	UPROPERTY(VisibleAnywhere, Category="Hold")
	TObjectPtr<UStaticMeshComponent> Rock;
	/** @brief 崩落中も位置を示す半透明表示用の素材。 */
	UPROPERTY(EditAnywhere, Category="Hold")
	TObjectPtr<UMaterialInterface> GhostMaterial;
	/** @brief 判定面の幅と高さ（cm）。判定箱には半分の値を渡す。 */
	UPROPERTY(EditAnywhere, Category="Hold")
	FVector2D FaceSize = FVector2D(55,45);
	/** @brief 片手で掴み続けた場合に崩落するまでの秒数。 */
	UPROPERTY(EditAnywhere, Category="Hold", meta=(ClampMin="0.1"))
	float Lifetime = 2.5f;
	/** @brief 二つ以上の手が掴んだ時の損傷速度の倍率。 */
	UPROPERTY(EditAnywhere, Category="Hold", meta=(ClampMin="1"))
	float DualMultiplier = 1.6f;
	/** @brief 崩落から掴み判定を再開するまでの秒数。 */
	UPROPERTY(EditAnywhere, Category="Hold", meta=(ClampMin="0.1"))
	float RespawnDelay = 5.f;
	/** @brief 現在の崩落・復元段階。 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Hold")
	ELeeRockState State = ELeeRockState::Intact;
	/** @brief 蓄積した損傷の割合。1 に達すると崩落する。 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Hold")
	float DamageRatio = 0.f;

private:
	/** @brief 復元用のマテリアルを保存して亀裂表現を準備する。 */
	virtual void BeginPlay() override;
	/** @brief 掴み判定を止め、接触中の手を解放して復元待ちに移る。 */
	void Collapse();
	/**
	 * @brief 破片を使い回し、当たり判定を持たない放物運動だけを描画する。
	 * @param Age 崩落後の経過秒数。
	 */
	void ShowChips(float Age);
	/** @brief 現在判定箱の中を掴んでいる手の集合。 */
	TSet<TWeakObjectPtr<UHandComponent>> Hands;
	/** @brief 直近の崩落からの経過秒数。 */
	float AgeSinceBreak = 0.f;
	/** @brief 崩落時に再利用する破片の表示部品。 */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Chips;
	/** @brief 復元時に戻す元のマテリアル一覧。 */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> Original;
	/** @brief 損傷率を亀裂の見た目に反映する動的マテリアル。 */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Fissure;
};
// 2026.12.18 李奕勋 end
