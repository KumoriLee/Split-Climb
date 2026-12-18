// 2026.12.18 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LeeExoBeaconComponent.generated.h"

class UHandComponent;
class UMaterialInstanceDynamic;

/** @brief 左右の掌の公開状態を読み、外骨格の発光表示だけを更新する。 */
UCLASS(ClassGroup=(Climb), meta=(BlueprintSpawnableComponent))
class SPLITCLIMB_API ULeeExoBeaconComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** @brief 左右の発光表示を更新できるようにする。 */
	ULeeExoBeaconComponent();

protected:
	/** @brief 左右の発光用スロットを探し、使用できる側だけ動的マテリアルを作る。 */
	virtual void BeginPlay() override;
	/**
	 * @brief 左右の手の掴み状態と表示済みの信号を比較する。
	 * @param DeltaTime 前回の更新からの経過秒数。
	 * @param TickType このフレームの更新種別。
	 * @param ThisTickFunction 更新を呼び出したティック関数。
	 */
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	/**
	 * @brief 動的マテリアルへの参照と左右の信号履歴をクリアする。
	 * @param EndPlayReason プレイが終了した理由。
	 */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** @brief 発光表示の状態。未設定、待機、掴み成功、空振りを区別する。 */
	enum class ESignal : uint8 { Unset, Idle, Grabbed, Missed };

	/** @brief 掴みの成立をボタンの押下より優先し、遷移時のみ描画パラメータを書き込む。
	 * @param Hand 監視する掌。
	 * @param Material 片腕専用の発光マテリアル。
	 * @param Previous 前回反映した表示。
	 */
	static void UpdateSignal(const UHandComponent* Hand, UMaterialInstanceDynamic* Material, ESignal& Previous);

	/** @brief 左手側の発光色と点滅を制御する素材。 */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LeftMaterial;

	/** @brief 右手側の発光色と点滅を制御する素材。 */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RightMaterial;

	/** @brief 左側に最後に反映した状態。 */
	ESignal LeftSignal = ESignal::Unset;
	/** @brief 右側に最後に反映した状態。 */
	ESignal RightSignal = ESignal::Unset;
};
// 2026.12.18 李奕勋 end
