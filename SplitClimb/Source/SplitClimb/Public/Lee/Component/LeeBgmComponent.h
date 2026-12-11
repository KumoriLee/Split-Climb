#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LeeBgmComponent.generated.h"

class UAudioComponent;
class ULeeStageAudioConfig;
class USoundBase;

/** @brief 二つの再生スロットで楽曲を切り替え、台詞に合わせて音量を調節する。 */
UCLASS()
class SPLITCLIMB_API ULeeBgmComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULeeBgmComponent();

	/** @brief 台詞の再生中に使用する楽曲の音量を設定する。
	 * @param Config ステージの音響設定。
	 */
	void Configure(const ULeeStageAudioConfig* Config);

	/** @brief 楽曲をクロスフェードで切り替える。
	 * @param NewBgm 次の楽曲。未指定なら無音に移行する。
	 * @param FadeSeconds 切り替えに使う秒数。
	 */
	void TransitionToBgm(USoundBase* NewBgm, float FadeSeconds);

	/** @brief 台詞の再生状態に合わせて楽曲の音量を調節する。
	 * @param bActive 台詞音声を再生中かどうか。
	 */
	void SetVoiceActive(bool bActive);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FVolumeRamp
	{
		float Current = 0.0f;
		float Start = 0.0f;
		float Target = 0.0f;
		float Elapsed = 0.0f;
		float Duration = 0.0f;

		void Begin(float NewTarget, float Seconds);
		void Advance(float DeltaSeconds);
		bool IsChanging() const;
	};

	static constexpr int32 SlotCount = 2;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAudioComponent>> AudioSlots;

	FVolumeRamp SlotVolumes[SlotCount];
	FVolumeRamp VoiceVolume;
	int32 ActiveSlot = INDEX_NONE;
	float DuckMultiplier = 0.35f;
	float DuckFadeSeconds = 0.25f;
	bool bVoiceActive = false;

	UAudioComponent* GetOrCreateSlot(int32 SlotIndex);
	int32 FindSlotForSound(USoundBase* Sound) const;
	void ApplyVolumes();
};
