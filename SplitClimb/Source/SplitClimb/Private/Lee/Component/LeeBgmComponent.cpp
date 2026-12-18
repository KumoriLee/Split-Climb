// 2026.12.18 李奕勋 start
#include "Lee/Component/LeeBgmComponent.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Lee/Data/LeeClimbTypes.h"
#include "Sound/SoundBase.h"

namespace
{
	/** @brief フェード開始時に再生を維持するための最小音量。 */
	constexpr float MinPlayingVolume = 0.001f;
}

/** @brief 二つの再生枠を確保し、音量が変化するまで更新を休止する。 */
ULeeBgmComponent::ULeeBgmComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	AudioSlots.SetNum(SlotCount);
	VoiceVolume.Begin(1.0f, 0.0f);
}

/** @brief 音声再生時の減衰率と切替秒数を有効範囲に収める。 */
void ULeeBgmComponent::Configure(const ULeeStageAudioConfig* Config)
{
	if (Config)
	{
		DuckMultiplier = FMath::Clamp(Config->VoiceDuckingMultiplier, 0.0f, 1.0f);
		DuckFadeSeconds = FMath::Max(Config->VoiceDuckFadeSeconds, 0.0f);
	}
}

/** @brief 同じ曲の再生位置を保ち、空きがなければ音量の小さい枠を再利用する。 */
void ULeeBgmComponent::TransitionToBgm(USoundBase* NewBgm, float FadeSeconds)
{
	int32 NextSlot = INDEX_NONE;
	if (NewBgm)
	{
		const UWorld* World = GetWorld();
		if (!World || !World->AllowAudioPlayback() || World->GetNetMode() == NM_DedicatedServer || !World->GetAudioDeviceRaw())
		{
			return;
		}

		NextSlot = FindSlotForSound(NewBgm);
		if (NextSlot != INDEX_NONE && NextSlot == ActiveSlot)
		{
			return;
		}

		if (NextSlot == INDEX_NONE)
		{
			for (int32 SlotIndex = 0; SlotIndex < SlotCount; ++SlotIndex)
			{
				if (!AudioSlots[SlotIndex] || !AudioSlots[SlotIndex]->IsPlaying())
				{
					NextSlot = SlotIndex;
					break;
				}
			}

			if (NextSlot == INDEX_NONE)
			{
				/** @brief 切替途中にさらに別の曲が来た場合は、音量の大きい方を残す。 */
				NextSlot = SlotVolumes[0].Current < SlotVolumes[1].Current ? 0 : 1;
			}

			UAudioComponent* NewSlot = GetOrCreateSlot(NextSlot);
			if (!NewSlot)
			{
				return;
			}

			NewSlot->Stop();
			SlotVolumes[NextSlot] = FVolumeRamp{};
			NewSlot->SetSound(NewBgm);
			NewSlot->SetVolumeMultiplier(MinPlayingVolume);
			NewSlot->Play();
			if (!NewSlot->IsPlaying())
			{
				return;
			}
		}
	}

	ActiveSlot = NextSlot;
	for (int32 SlotIndex = 0; SlotIndex < SlotCount; ++SlotIndex)
	{
		SlotVolumes[SlotIndex].Begin(SlotIndex == ActiveSlot ? 1.0f : 0.0f, FadeSeconds);
	}
	ApplyVolumes();
}

/** @brief 台詞の開始と終了に合わせて全曲共通の音量補正を切り替える。 */
void ULeeBgmComponent::SetVoiceActive(bool bActive)
{
	if (bVoiceActive != bActive)
	{
		bVoiceActive = bActive;
		VoiceVolume.Begin(bActive ? DuckMultiplier : 1.0f, DuckFadeSeconds);
		ApplyVolumes();
	}
}

/** @brief 各曲のフェードと台詞による減衰を別々に進める。 */
void ULeeBgmComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	VoiceVolume.Advance(DeltaTime);
	for (FVolumeRamp& Volume : SlotVolumes)
	{
		Volume.Advance(DeltaTime);
	}
	ApplyVolumes();
}

/** @brief 更新を止めて両方の再生コンポーネントを破棄する。 */
void ULeeBgmComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetComponentTickEnabled(false);
	for (TObjectPtr<UAudioComponent>& Audio : AudioSlots)
	{
		if (Audio)
		{
			Audio->Stop();
			Audio->DestroyComponent();
			Audio = nullptr;
		}
	}
	Super::EndPlay(EndPlayReason);
}

/** @brief 指定枠の非空間音源を初回だけ生成して登録する。 */
UAudioComponent* ULeeBgmComponent::GetOrCreateSlot(int32 SlotIndex)
{
	TObjectPtr<UAudioComponent>& Audio = AudioSlots[SlotIndex];
	if (!Audio && GetOwner())
	{
		Audio = NewObject<UAudioComponent>(GetOwner());
		Audio->bAllowSpatialization = false;
		Audio->bAutoActivate = false;
		Audio->bAutoDestroy = false;
		Audio->bStopWhenOwnerDestroyed = true;
		Audio->RegisterComponent();
	}
	return Audio.Get();
}

/** @brief 同じ曲を再生中の枠を探す。 */
int32 ULeeBgmComponent::FindSlotForSound(USoundBase* Sound) const
{
	for (int32 SlotIndex = 0; SlotIndex < SlotCount; ++SlotIndex)
	{
		if (UAudioComponent* Audio = AudioSlots[SlotIndex].Get(); Audio && Audio->GetSound() == Sound && Audio->IsPlaying())
		{
			return SlotIndex;
		}
	}
	return INDEX_NONE;
}

/** @brief 曲ごとの音量に共通の減衰率を掛け、無音になった枠を停止する。 */
void ULeeBgmComponent::ApplyVolumes()
{
	bool bKeepTicking = VoiceVolume.IsChanging();
	for (int32 SlotIndex = 0; SlotIndex < SlotCount; ++SlotIndex)
	{
		UAudioComponent* Audio = AudioSlots[SlotIndex].Get();
		const FVolumeRamp& Volume = SlotVolumes[SlotIndex];
		if (!Audio || !Audio->IsPlaying())
		{
			continue;
		}

		if (SlotIndex != ActiveSlot && !Volume.IsChanging() && Volume.Current <= 0.0f)
		{
			Audio->Stop();
		}
		else
		{
			const float SlotVolume = SlotIndex == ActiveSlot ? FMath::Max(Volume.Current, MinPlayingVolume) : Volume.Current;
			Audio->SetVolumeMultiplier(SlotVolume * VoiceVolume.Current);
			bKeepTicking |= Volume.IsChanging();
		}
	}
	SetComponentTickEnabled(bKeepTicking);
}

/** @brief 現在値から新たな補間を開始し、時間がなければ即座に目標値を適用する。 */
void ULeeBgmComponent::FVolumeRamp::Begin(float NewTarget, float Seconds)
{
	Start = Current;
	Target = NewTarget;
	Elapsed = 0.0f;
	Duration = FMath::Max(Seconds, 0.0f);
	if (!IsChanging())
	{
		Current = Target;
	}
}

/** @brief 経過時間に応じて音量を目標値まで線形補間する。 */
void ULeeBgmComponent::FVolumeRamp::Advance(float DeltaSeconds)
{
	if (IsChanging())
	{
		Elapsed = FMath::Min(Duration, Elapsed + DeltaSeconds);
		Current = FMath::Lerp(Start, Target, Elapsed / Duration);
	}
}

/** @brief 音量補間を次のフレームも続ける必要があるか調べる。 */
bool ULeeBgmComponent::FVolumeRamp::IsChanging() const
{
	return Elapsed < Duration && Start != Target;
}
// 2026.12.18 李奕勋 end
