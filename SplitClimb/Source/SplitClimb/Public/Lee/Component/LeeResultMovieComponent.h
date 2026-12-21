// 2026.12.20 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Widgets/Layout/Anchors.h"
#include "LeeResultMovieComponent.generated.h"

class UImage;
class UMediaPlayer;
class UMediaTexture;
class UUserWidget;
class UWidget;

/** @brief 結果画面の試写中だけ動画を再生し、乗車券の表示と同期する。 */
UCLASS()
class SPLITCLIMB_API ULeeResultMovieComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULeeResultMovieComponent();

	/**
	 * @brief 既存の背景と乗車券を使用して試写を始める。
	 * @param Screen 成績設定済みの画面。
	 */
	void StartPreview(UUserWidget& Screen);

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTick) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	/** @brief 映像を開けなかった場合は元の画面に戻す。 */
	void RestoreStill();

	UPROPERTY(Transient)
	TObjectPtr<UMediaPlayer> Player;

	UPROPERTY(Transient)
	TObjectPtr<UMediaTexture> Movie;

	UPROPERTY(Transient)
	TObjectPtr<UObject> Still;

	// 2026.12.21 李奕勋 start
	/** @brief 動画再生前および再生失敗時に復元する背景色。 */
	FLinearColor StillColor = FLinearColor(0.015f, 0.025f, 0.035f, 1.f);
	// 2026.12.21 李奕勋 end

	TWeakObjectPtr<UImage> Background;
	TWeakObjectPtr<UWidget> Placement;
	FAnchors StillAnchors;
	float WaitSeconds = 0.f;
	float IntroSeconds = 0.f;
	bool bShowingMovie = false;
};
// 2026.12.20 李奕勋 end
