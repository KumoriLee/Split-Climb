// 2026.12.18 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
// 2026.12.11 李奕勋 start
// #include "Templates/SubclassOf.h"
// 2026.12.11 李奕勋 end
#include "LeeMainHUDWidget.generated.h"

class ULeeSubtitleWidget;
class UTextBlock;

/** @brief ゲームから受け取った経過時間と字幕を登攀中に表示する。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API ULeeMainHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/**
	 * @brief 経過時間の表示を更新する。
	 * @param Seconds ゲームモードが計測した秒数。
	 */
	UFUNCTION(BlueprintCallable, Category = "Climb|HUD")
	void SetClimbTime(float Seconds);

	/**
	 * @brief 字幕ウィジェットに新しい字幕を渡す。
	 * @param SpeakerName 話者名。
	 * @param SubtitleText 現在の字幕。
	 */
	UFUNCTION(BlueprintCallable, Category = "Climb|HUD")
	void ShowSubtitle(const FText& SpeakerName, const FText& SubtitleText);

	/** @brief 現在の字幕を閉じる。 */
	UFUNCTION(BlueprintCallable, Category = "Climb|HUD")
	void ClearSubtitle();

	// 2026.12.20 李奕勋 start
	/** @return タイトルへ戻る長押しの進捗。未入力ならゼロ。 */
	float GetReturnProgress() const { return ReturnProgress; }
	// 2026.12.20 李奕勋 end

protected:
	// 2026.12.20 李奕勋 start
	/** @brief 各ローカルプレイヤーの長押しを個別に確認する。 */
	virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;

	/** @brief 既存の HUD の上に長押し中だけ確認バーを描画する。 */
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullRect,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	// 2026.12.20 李奕勋 end
	// 2026.12.11 李奕勋 start
	// virtual TSharedRef<SWidget> RebuildWidget() override;
	// 2026.12.11 李奕勋 end
	/** @brief HUD を入力に干渉しない状態にして保持中の時間を反映する。 */
	virtual void NativeConstruct() override;

	/**
	 * @brief 経過時間の変更をブループリント側の表示処理へ通知する。
	 * @param Seconds 登攀開始からの経過秒数。
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Climb|HUD")
	void BP_OnClimbTimeUpdated(float Seconds);

	// 2026.12.11 李奕勋 start
	// UPROPERTY(meta = (BindWidgetOptional))
	/** @brief 分と秒に整形した経過時間の表示欄。 */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_ClimbTime;
	// 2026.12.11 李奕勋 end

	// 2026.12.11 李奕勋 start
	// UPROPERTY(meta = (BindWidgetOptional))
	/** @brief 台詞の表示と終了を受け取る子ウィジェット。 */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<ULeeSubtitleWidget> SubtitleWidget;
	// 2026.12.11 李奕勋 end

private:
	// 2026.12.20 李奕勋 start
	/** @brief 1 に到達したフレームでのみ遷移する。 */
	float ReturnProgress = 0.f;
	// 2026.12.20 李奕勋 end
	/** @brief 既定レイアウトに挿入する字幕ウィジェットのクラス。 */
	// 2026.12.11 李奕勋 start
	// UPROPERTY(EditDefaultsOnly, Category = "Climb|HUD")
	// TSubclassOf<ULeeSubtitleWidget> SubtitleWidgetClass;
	// 2026.12.11 李奕勋 end

	/** @brief 画面再構築後にも反映する経過秒数。 */
	float ClimbTimeSeconds = 0.0f;
};
// 2026.12.18 李奕勋 end
