#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "LeeClimbHoldInterface.generated.h"

class UHandComponent;

UINTERFACE(BlueprintType)
class SPLITCLIMB_API ULeeClimbHoldInterface : public UInterface
{
	GENERATED_BODY()
};

/** @brief 掌の着脱通知と離脱速度の取得に用いる共通契約。 */
class SPLITCLIMB_API ILeeClimbHoldInterface
{
	GENERATED_BODY()

public:
	/** @brief 掴み成功後に通知する。 @param Hand 掴んだ掌。 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Climb|Hold")
	void OnHandGrabbed(UHandComponent* Hand);

	/** @brief 離脱時に通知する。 @param Hand 離した掌。 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Climb|Hold")
	void OnHandReleased(UHandComponent* Hand);

	/** @param WorldLocation 掴み位置。 @return ワールド空間での速度（cm/s）。 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Climb|Hold")
	FVector GetHoldLinearVelocity(FVector WorldLocation) const;
};
