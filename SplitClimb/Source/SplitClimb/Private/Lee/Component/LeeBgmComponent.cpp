#include "Lee/Component/LeeBgmComponent.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Lee/Data/LeeClimbTypes.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr float MinPlayingVolume = 0.001f;
}

ULeeBgmComponent::ULeeBgmComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	AudioSlots.SetNum(SlotCount);
	VoiceVolume.Begin(1.0f, 0.0f);
}

void ULeeBgmComponent::Configure(const ULeeStageAudioConfig* Config)
{
	if (Config)
	{
		DuckMultiplier = FMath::Clamp(Config->VoiceDuckingMultiplier, 0.0f, 1.0f);
		DuckFadeSeconds = FMath::Max(Config->VoiceDuckFadeSeconds, 0.0f);
	}
}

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

void ULeeBgmComponent::SetVoiceActive(bool bActive)
{
	if (bVoiceActive != bActive)
	{
		bVoiceActive = bActive;
		VoiceVolume.Begin(bActive ? DuckMultiplier : 1.0f, DuckFadeSeconds);
		ApplyVolumes();
	}
}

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

void ULeeBgmComponent::FVolumeRamp::Advance(float DeltaSeconds)
{
	if (IsChanging())
	{
		Elapsed = FMath::Min(Duration, Elapsed + DeltaSeconds);
		Current = FMath::Lerp(Start, Target, Elapsed / Duration);
	}
}

bool ULeeBgmComponent::FVolumeRamp::IsChanging() const
{
	return Elapsed < Duration && Start != Target;
}
