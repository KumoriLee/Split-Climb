// 2026.12.18 李奕勋 start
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
	/** @brief 二つの再生枠を確保し、音量が変化するまで更新を休止する。 */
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
	/**
	 * @brief 更新を止めて両方の再生コンポーネントを破棄する。
	 * @param EndPlayReason プレイが終了した理由。
	 */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	/**
	 * @brief 各曲のフェードと台詞による減衰を別々に進める。
	 * @param DeltaTime 前回の更新からの経過秒数。
	 * @param TickType このフレームの更新種別。
	 * @param ThisTickFunction 更新を呼び出したティック関数。
	 */
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** @brief フェード途中でも現在値から再設定できる音量補間。 */
	struct FVolumeRamp
	{
		/** @brief 現在適用する音量倍率。 */
		float Current = 0.0f;
		/** @brief 補間開始時に保存した倍率。 */
		float Start = 0.0f;
		/** @brief 補間終了時の倍率。 */
		float Target = 0.0f;
		/** @brief 補間開始からの経過秒数。 */
		float Elapsed = 0.0f;
		/** @brief 目標値に到達するまでの総秒数。 */
		float Duration = 0.0f;

		/**
		 * @brief 現在値から新たな補間を開始し、時間がなければ即座に目標値を適用する。
		 * @param NewTarget 補間後の音量倍率。
		 * @param Seconds 目標値までの補間秒数。
		 */
		void Begin(float NewTarget, float Seconds);
		/**
		 * @brief 経過時間に応じて音量を目標値まで線形補間する。
		 * @param DeltaSeconds 前回の更新からの経過秒数。
		 */
		void Advance(float DeltaSeconds);
		/**
		 * @brief 音量補間を次のフレームも続ける必要があるか調べる。
		 * @return 補間中なら true。
		 */
		bool IsChanging() const;
	};

	/** @brief 切替前後の曲を同時に再生するための枠数。 */
	static constexpr int32 SlotCount = 2;

	/** @brief 曲を入れ替えて再利用する非空間音源。 */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAudioComponent>> AudioSlots;

	/** @brief 曲ごとに独立したフェード状態。 */
	FVolumeRamp SlotVolumes[SlotCount];
	/** @brief 台詞の有無に応じて両枠に掛ける共通の補正。 */
	FVolumeRamp VoiceVolume;
	/** @brief フェードイン先の枠。無音への移行時は INDEX_NONE。 */
	int32 ActiveSlot = INDEX_NONE;
	/** @brief 台詞再生中に楽曲へ掛ける音量倍率。 */
	float DuckMultiplier = 0.35f;
	/** @brief 台詞開始・終了時に音量を切り替える秒数。 */
	float DuckFadeSeconds = 0.25f;
	/** @brief 直前に反映した台詞音声の再生状態。 */
	bool bVoiceActive = false;

	/**
	 * @brief 指定枠の非空間音源を初回だけ生成して登録する。
	 * @param SlotIndex 使用する再生枠の添字。
	 * @return 再利用できる音源。生成できなければ nullptr。
	 */
	UAudioComponent* GetOrCreateSlot(int32 SlotIndex);
	/**
	 * @brief 同じ曲を再生中の枠を探す。
	 * @param Sound 再生対象の音源。
	 * @return 一致する枠の添字。未再生なら INDEX_NONE。
	 */
	int32 FindSlotForSound(USoundBase* Sound) const;
	/** @brief 曲ごとの音量に共通の減衰率を掛け、無音になった枠を停止する。 */
	void ApplyVolumes();
};
// 2026.12.18 李奕勋 end
