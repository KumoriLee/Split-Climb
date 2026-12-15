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
	ULeeExoBeaconComponent();

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	enum class ESignal : uint8 { Unset, Idle, Grabbed, Missed };

	/** @brief 掴みの成立をボタンの押下より優先し、遷移時のみ描画パラメータを書き込む。
	 * @param Hand 監視する掌。
	 * @param Material 片腕専用の発光マテリアル。
	 * @param Previous 前回反映した表示。
	 */
	static void UpdateSignal(const UHandComponent* Hand, UMaterialInstanceDynamic* Material, ESignal& Previous);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LeftMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RightMaterial;

	ESignal LeftSignal = ESignal::Unset;
	ESignal RightSignal = ESignal::Unset;
};
