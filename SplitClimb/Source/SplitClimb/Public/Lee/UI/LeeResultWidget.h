// 2026.12.18 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LeeResultWidget.generated.h"

class UButton;
class UTextBlock;
class UWorld;

/** @brief クリア時間と復帰回数を表示し、タイトル画面へ戻る。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API ULeeResultWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/**
	 * @brief クリア時点の値を保持し、結果を表示する。
	 * @param Seconds クリア時間の秒数。
	 * @param FallCount 落下後に復帰した回数。
	 */
	UFUNCTION(BlueprintCallable, Category = "Climb|Result")
	void SetResult(float Seconds, int32 FallCount);

	/**
	 * @brief 秒数を分と秒の表示に変換する。
	 * @param Seconds 表示したい秒数。
	 * @return 分と秒をゼロ埋めで表した文字列。
	 */
	UFUNCTION(BlueprintPure, Category = "Climb|Result")
	static FText FormatTimeMMSS(float Seconds);

	// 2026.12.19 李奕勋 start
	/**
	 * @brief 既存のリザルト画面に記録欄だけを加える。
	 * @param Screen レベルが生成した画面。
	 * @param Back 記録欄の下に配置する既存の戻るボタン。
	 * @param Seconds 確定した秒数。
	 * @param Count 表示する回数。
	 * @param bHardFalls 大落下の回数を表示する場合は true。
	 */
	static void AddResultStats(UUserWidget& Screen, UButton& Back, int32 Seconds, int32 Count, bool bHardFalls);
	// 2026.12.19 李奕勋 end

	/** @brief 設定されたタイトル画面を開く。 */
	UFUNCTION(BlueprintCallable, Category = "Climb|Result")
	void ReturnToTitle();

protected:
	// 2026.12.11 李奕勋 start
	// virtual TSharedRef<SWidget> RebuildWidget() override;
	// 2026.12.11 李奕勋 end
	/** @brief タイトルボタンに操作とフォーカスを設定して結果を再表示する。 */
	virtual void NativeConstruct() override;
	/** @brief 画面を閉じる際にタイトルボタンの購読を解除する。 */
	virtual void NativeDestruct() override;

	/** @brief タイトルに戻る際に開くレベルのソフト参照。 */
	UPROPERTY(EditDefaultsOnly, Category = "Climb|Result")
	// 2026.12.19 李奕勋 start
	// TSoftObjectPtr<UWorld> TitleLevelAsset = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/LV_Title.LV_Title")));
	TSoftObjectPtr<UWorld> TitleLevelAsset = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/LV_Title_3D.LV_Title_3D")));
	// 2026.12.19 李奕勋 end

	// 2026.12.11 李奕勋 start
	// UPROPERTY(meta = (BindWidgetOptional))
	/** @brief 確定したクリア時間の表示欄。 */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_ResultTime;
	// 2026.12.11 李奕勋 end

	// 2026.12.11 李奕勋 start
	// UPROPERTY(meta = (BindWidgetOptional))
	/** @brief 結果に含まれる落下回数の表示欄。 */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_FallCount;
	// 2026.12.11 李奕勋 end

	// 2026.12.11 李奕勋 start
	// UPROPERTY(meta = (BindWidgetOptional))
	/** @brief タイトルへ戻る操作を受け付けるボタン。 */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> Btn_ReturnToTitle;
	// 2026.12.11 李奕勋 end

private:
	/** @brief 画面を再構築しても保持するクリア秒数。 */
	float ResultSeconds = 0.0f;
	/** @brief 表示用に負数を除いた落下回数。 */
	int32 ResultFallCount = 0;
};
// 2026.12.18 李奕勋 end
