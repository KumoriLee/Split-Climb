// 2026.12.18 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Lee/Interface/LeeClimbHoldInterface.h"
#include "LeeFerrisWheelHold.generated.h"

class UBoxComponent;

/** @brief 世界 X 軸を中心に回転する鉱山の吊り輪。 */
UCLASS()
class SPLITCLIMB_API ALeeFerrisWheelHold : public AActor, public ILeeClimbHoldInterface
{
	GENERATED_BODY()

public:
	/** @brief 回転部と中心部の表示メッシュを掴み判定から分離する。 */
	ALeeFerrisWheelHold();
	/**
	 * @brief 指定数のグリップと表示用ハンドルを円周上に配置する。
	 * @param Transform アクタに適用するワールド変換。
	 */
	virtual void OnConstruction(const FTransform& Transform) override;
	/**
	 * @brief 全輪の接触点を同じフレームで更新し、両手の移動をキャラクターに反映する。
	 * @param DeltaSeconds 前回の更新からの経過秒数。
	 */
	virtual void Tick(float DeltaSeconds) override;
	/**
	 * @brief 手の接触位置に対応するグリップを記録する。
	 * @param Hand 掴み状態が変わった手。
	 */
	virtual void OnHandGrabbed_Implementation(UHandComponent* Hand) override;
	/**
	 * @brief 離した手とグリップの対応を解除する。
	 * @param Hand 掴み状態が変わった手。
	 */
	virtual void OnHandReleased_Implementation(UHandComponent* Hand) override;
	/**
	 * @brief 回転軸の角速度と接触点の半径ベクトルから接線速度を求める。
	 * @param WorldLocation 速度を求めるワールド座標。
	 * @return 接触点のワールド速度（cm/s）。
	 */
	virtual FVector GetHoldLinearVelocity_Implementation(FVector WorldLocation) const override;

	/** @brief 回転軸からグリップ中心までの距離（cm）。 */
	UPROPERTY(EditAnywhere, Category="Wheel", meta=(ClampMin="40"))
	float WheelRadius = 145.f;
	/** @brief 円周上に等間隔で配置するグリップ数。 */
	UPROPERTY(EditAnywhere, Category="Wheel", meta=(ClampMin="1", ClampMax="24"))
	int32 HoldCount = 4;
	/** @brief 符号で回転方向を指定する角速度（度/秒）。 */
	UPROPERTY(EditAnywhere, Category="Wheel")
	float AngularSpeedDegPerSec = 30.f;
	/** @brief 配置時とプレイ開始時の回転角（度）。 */
	UPROPERTY(EditAnywhere, Category="Wheel")
	float InitialAngleDeg = 0.f;
	/** @brief 公転中も各グリップの姿勢を直立に保つか。 */
	UPROPERTY(EditAnywhere, Category="Wheel")
	bool bKeepHoldsUpright = true;
	/** @brief 接触点の移動に合わせて手とキャラクターを追従させるか。 */
	UPROPERTY(EditAnywhere, Category="Wheel")
	bool bEnableNonInvasiveFollow = true;
	/** @brief グリップごとに表示するハンドルのメッシュ。 */
	UPROPERTY(EditAnywhere, Category="Wheel")
	TObjectPtr<UStaticMesh> HandleMesh;
	/** @brief 角度に合わせて回転する外輪。 */
	UPROPERTY(VisibleAnywhere, Category="Wheel")
	TObjectPtr<UStaticMeshComponent> Rotor;
	/** @brief 回転中心を示す固定部。 */
	UPROPERTY(VisibleAnywhere, Category="Wheel")
	TObjectPtr<UStaticMeshComponent> Hub;
	/** @brief 円周上の掴み判定を位相順に保持する配列。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Wheel")
	TArray<TObjectPtr<UBoxComponent>> Grips;
// 2026.12.20 李奕勋 start
	/** @brief 各グリップに紐づく表示用ハンドルのメッシュ配列。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Wheel")
	TArray<TObjectPtr<UStaticMeshComponent>> Bars;
// 2026.12.20 李奕勋 end

private:
	/** @brief 開始角度に合わせて回転部と各グリップを同期する。 */
	virtual void BeginPlay() override;
// 2026.12.20 李奕勋 start
	/** @brief クック済みマップで欠落した表示用ハンドルを各グリップへ補完する。 */
	void EnsureHandleBars();
// 2026.12.20 李奕勋 end
	/** @brief 中心からの半径と各位相を使ってグリップの姿勢を更新する。 */
	void ApplyPose();
	/**
	 * @brief 各グリップのローカル空間で接触点を探す。
	 * @param Point 接触点のワールド座標。
	 * @return 点を含むグリップの添字。該当しなければ INDEX_NONE。
	 */
	int32 Locate(const FVector& Point) const;
	/** @brief 掴んでいる手と対応するグリップの添字。 */
	TMap<TWeakObjectPtr<UHandComponent>, int32> Attached;
	/** @brief 現在の回転角（度）。 */
	float Angle = 0;
	/** @brief 複数の輪を一括更新した最後のフレーム番号。 */
	uint64 UpdatedFrame = MAX_uint64;
};
// 2026.12.18 李奕勋 end
