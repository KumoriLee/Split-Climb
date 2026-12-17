#pragma once

#include "CoreMinimal.h"

class AActor;
class ULevel;

// 2026.12.17 Lee start
/** @brief 垂直ルートの固定岩、崩落岩、回転輪の配置データ。 */
namespace LeeTowerHolds
{
	enum class EKind : uint8 { Fixed, Timed, Wheel };

	struct FSettings
	{
		EKind Kind = EKind::Fixed;
		FVector2D Size{50, 45};
		float Lifetime = 2.5f;
		float DualMultiplier = 1.6f;
		float RespawnDelay = 5.f;
		float Radius = 145.f;
		float Speed = 30.f;
		float Angle = 0.f;
		int32 Count = 4;
		bool bClockwise = true;
		bool bUpright = true;

		/** @brief プレイヤー側からの時計回りを正のロールとする。 */
		float SignedSpeed() const { return bClockwise ? Speed : -Speed; }
		bool IsValidInput() const;
		bool operator==(const FSettings&) const = default;
	};

	/** @brief 配置時だけ参照する外見と所属。既存アクタの編集には用いない。 */
	struct FPreset
	{
		const TCHAR* Label;
		FSettings Settings;
		const TCHAR* Block = nullptr;
		const TCHAR* Material = nullptr;
		bool bBridge = false;
		bool bRing = false;
		double PlaneX = 0;
	};

	TConstArrayView<FPreset> Presets(EKind Kind);
	bool Matches(AActor* Actor, EKind Kind);
	bool Read(AActor* Actor, FSettings& Out);
	bool Update(AActor& Actor, const FSettings& Settings, FString& Error);
	AActor* Place(ULevel& Level, const FPreset& Preset, const FSettings& Settings,
		FVector PlanePoint, UClass* FixedClass, FString& Error);
}
// 2026.12.17 Lee end
