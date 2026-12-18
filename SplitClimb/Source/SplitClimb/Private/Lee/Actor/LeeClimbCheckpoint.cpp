// 2026.12.18 李奕勋 start
#include "Lee/Actor/LeeClimbCheckpoint.h"

#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/Character.h"
#include "Lee/GameFramework/LeeClimbGameMode.h"

/** @brief 復帰位置とエディタ用の向き表示を判定箱に取り付ける。 */
ALeeClimbCheckpoint::ALeeClimbCheckpoint()
	: ALeeClimbTriggerVolume(TEXT("TriggerBox"), FColor::Cyan)
{
	SpawnPoint = CreateDefaultSubobject<USceneComponent>(TEXT("SpawnPoint"));
	SpawnPoint->SetupAttachment(TriggerVolume);

#if WITH_EDITORONLY_DATA
	SpawnArrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("SpawnArrow"));
	if (SpawnArrow)
	{
		SpawnArrow->SetupAttachment(SpawnPoint);
		SpawnArrow->SetArrowColor(FLinearColor::Green);
		SpawnArrow->SetHiddenInGame(true);
	}
#endif
}

/** @brief 復帰地点の位置と回転だけを取り出す。 */
FTransform ALeeClimbCheckpoint::GetSpawnTransform() const
{
	return FTransform(SpawnPoint->GetComponentQuat(), SpawnPoint->GetComponentLocation());
}

/** @brief チェックポイントの接地条件を判定する。 */
bool ALeeClimbCheckpoint::MeetsActivationCondition(const ACharacter& Character) const
{
	return !bRequireGrounded || Character.GetCharacterMovement()->IsMovingOnGround();
}

/** @brief 到達したキャラクターとこの地点をゲームモードに通知する。 */
void ALeeClimbCheckpoint::Activate(ACharacter& Character, ALeeClimbGameMode& GameMode)
{
	GameMode.NotifyCheckpointActivated(&Character, this);
}

/** @brief 復帰位置を点で、復帰時の正面を矢印で描く。 */
void ALeeClimbCheckpoint::DrawExtraDebug() const
{
#if WITH_EDITOR && ENABLE_DRAW_DEBUG
	const FVector Position = SpawnPoint->GetComponentLocation();
	const FVector ArrowTip = Position + SpawnPoint->GetForwardVector() * 65.0;
	DrawDebugPoint(GetWorld(), Position, 11.0f, FColor::Green, false, 0.0f);
	DrawDebugDirectionalArrow(GetWorld(), Position, ArrowTip, 18.0f, FColor::Green, false, 0.0f, 0, 2.0f);
#endif
}
// 2026.12.18 李奕勋 end
