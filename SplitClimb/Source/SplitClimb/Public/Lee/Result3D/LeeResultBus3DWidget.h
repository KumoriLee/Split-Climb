// 2026.12.20 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LeeResultBus3DWidget.generated.h"

class UBorder;
class UButton;
class UTextBlock;
class UTexture2D;
class UWorld;

/** @brief 3D バス車内の視界を遮らずに成績とタイトル復帰操作を提供する透明リザルト UI。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API ULeeResultBus3DWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/**
	 * @brief 確定したクリア時間とステージ規則に応じた回数を設定する。
	 * @param Seconds クリアまでの確定秒数。
	 * @param Count 落下回数または復帰回数。
	 * @param bHardFalls 垂直塔の落下回数として表示する場合は true。
	 */
	UFUNCTION(BlueprintCallable, Category = "ResultBus3D|UI")
	void SetResultData(int32 Seconds, int32 Count, bool bHardFalls);

	/** @brief 初期フォーカス先となる戻るボタンを返す。 */
	UButton* GetBackButton() const { return Button_BackToTitle; }

	/** @brief 3D タイトル画面へ戻る。 */
	UFUNCTION(BlueprintCallable, Category = "ResultBus3D|UI")
	void ReturnToTitle();

protected:
	/** @brief ルートキャンバス上に透明背景の右側リザルトカードと戻るボタンを構築する。 */
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** @brief ボタンのイベント購読、三状態テクスチャ適用、初期フォーカスを設定する。 */
	virtual void NativeConstruct() override;

	/** @brief 破棄時にイベント購読を解除する。 */
	virtual void NativeDestruct() override;

	/** @brief 入場アニメーションの補間とフォーカス喪失時の自動復帰を更新する。 */
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** @brief ゲームパッドやキーボードの決定キーを確実に戻るボタンへ伝える。 */
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	/** @brief タイトルへ戻る際の遷移先レベル。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "ResultBus3D|Flow")
	TSoftObjectPtr<UWorld> TitleLevelAsset = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/LV_Title_3D.LV_Title_3D")));

	/** @brief 戻るボタン通常状態のテクスチャ。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "ResultBus3D|Visual")
	TObjectPtr<UTexture2D> BackNormalTexture;

	/** @brief 戻るボタン選択・ホバー時の発光テクスチャ。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "ResultBus3D|Visual")
	TObjectPtr<UTexture2D> BackHoveredTexture;

	/** @brief 戻るボタン押下時の暗転テクスチャ。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "ResultBus3D|Visual")
	TObjectPtr<UTexture2D> BackPressedTexture;

	/** @brief 戻るボタンの表示サイズ（1920x1080 基準）。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "ResultBus3D|Layout")
	FVector2D BackButtonDisplaySize = FVector2D(360.0f, 108.0f);

private:
	/** @brief 未設定のボタンテクスチャを既定アセットから補完する。 */
	void EnsureDefaultTextures();

	/** @brief 選択状態に合わせて三状態ボタンスタイルを更新する。 */
	void ApplyBackButtonStyle(bool bSelected);

	/** @brief 保持中の成績値を各テキスト欄へ反映する。 */
	void RefreshResultTexts();

	/** @brief マウスホバー時にボタンへフォーカスを同期する。 */
	UFUNCTION()
	void HandleBackHovered();

	/** @brief 右上の登頂見出しバナー。 */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> BannerPanel;

	/** @brief 右下の半透明成績カード（自動検証用の名称 ResultStats を維持）。 */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> ResultStats;

	/** @brief タイトルへ戻るボタン（既存契約の名称 Button_BackToTitle を維持）。 */
	UPROPERTY(Transient)
	TObjectPtr<UButton> Button_BackToTitle;

	/** @brief クリアタイムの見出しラベル。 */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Txt_ResultTimeLabel;

	/** @brief クリアタイムの数値欄。 */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Txt_ResultTime;

	/** @brief 落下回数または復帰回数の見出しラベル。 */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Txt_FallCountLabel;

	/** @brief 回数の数値欄。 */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Txt_FallCount;

	/** @brief 表示する確定秒数。 */
	int32 CachedSeconds = 522;

	/** @brief 表示する確定回数。 */
	int32 CachedCount = 4;

	/** @brief 垂直塔の落下回数として表示するか。 */
	bool bCachedHardFalls = true;

	/** @brief 入場演出の経過秒数。 */
	float IntroElapsed = 0.0f;
};
// 2026.12.20 李奕勋 end
