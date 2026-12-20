// 2026.12.18 Ku start
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "KuTitleWidget.generated.h"

// 2026.12.19 李奕勋 start
class ALeeClimbGameMode;
// 2026.12.19 李奕勋 end
class UButton;
class UImage;
class UTexture2D;
class UWorld;

/** @brief 透明背景の右側に文字ロゴと3状態ボタンを配置するタイトル画面UI。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API UKuTitleWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** @brief 2人モード（開始）レベルへ遷移する。 */
	UFUNCTION(BlueprintCallable, Category = "Title|UI")
	void StartGame();

	// 2026.12.19 李奕勋 start
	// /** @brief 1人モードボタン押下時のプレースホルダ処理（現状は実処理なし）。 */
	/** @brief 一人で両手を操作するモードで登攀を開始する。 */
	// 2026.12.19 李奕勋 end
	UFUNCTION(BlueprintCallable, Category = "Title|UI")
	void StartSinglePlayer();

	/** @brief アプリケーションを終了する。 */
	UFUNCTION(BlueprintCallable, Category = "Title|UI")
	void QuitGame();

	/** @brief 初期フォーカス先となる既定ボタンを返す。 */
	UButton* GetDefaultFocusButton() const { return Btn_StartGame; }

	/** @brief 指定インデックスのボタンを選択状態（発光）へ切り替える。 */
	UFUNCTION(BlueprintCallable, Category = "Title|UI")
	void SetSelectedButtonIndex(int32 NewIndex, bool bMoveFocus = true);

protected:
	/** @brief WidgetTree が空の場合に右側レイアウトの標準UIを自動生成する。 */
	virtual TSharedRef<SWidget> RebuildWidget() override;

	/** @brief ボタンのスタイル適用とクリック・ホバーイベント購読を行う。 */
	virtual void NativeConstruct() override;

	/** @brief 破棄時にボタンのイベント購読を解除する。 */
	virtual void NativeDestruct() override;

	/** @brief ゲームパッド十字キー・スティック方向によるフォーカス移動を処理する。 */
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	/** @brief ゲームパッド左スティック上下によるフォーカス移動を処理する。 */
	virtual FReply NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent) override;

	/** @brief スティック連続入力クールダウンを更新する。 */
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** @brief 開始ボタン押下時に開くゲームレベル。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Flow")
	TSoftObjectPtr<UWorld> StartLevelAsset = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Maps/LV_ReleaseMechanicsTest.LV_ReleaseMechanicsTest")));

	// 2026.12.19 李奕勋 start
	/** @brief 一人で両手を操作する登攀モード。 */
	UPROPERTY(EditDefaultsOnly, Category = "Title|Flow")
	TSubclassOf<ALeeClimbGameMode> SinglePlayerGameMode;

	/** @brief 二人で左右の手を分担する登攀モード。 */
	UPROPERTY(EditDefaultsOnly, Category = "Title|Flow")
	TSubclassOf<ALeeClimbGameMode> TwoPlayerGameMode;
	// 2026.12.19 李奕勋 end

	/** @brief 山アイコンを除いた文字のみのタイトルロゴテクスチャ。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Visual")
	TObjectPtr<UTexture2D> LogoTexture;

	/** @brief START GAME ボタン通常時のテクスチャ。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Visual")
	TObjectPtr<UTexture2D> StartNormalTexture;

	/** @brief START GAME ボタンホバー時（枠発光）のテクスチャ。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Visual")
	TObjectPtr<UTexture2D> StartHoveredTexture;

	/** @brief 2P MODE（開始）ボタン押下時（暗転）のテクスチャ。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Visual")
	TObjectPtr<UTexture2D> StartPressedTexture;

	/** @brief 1P MODE ボタン通常時のテクスチャ。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Visual")
	TObjectPtr<UTexture2D> SinglePlayerNormalTexture;

	/** @brief 1P MODE ボタンホバー時（発光）のテクスチャ。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Visual")
	TObjectPtr<UTexture2D> SinglePlayerHoveredTexture;

	/** @brief 1P MODE ボタン押下時（暗転）のテクスチャ。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Visual")
	TObjectPtr<UTexture2D> SinglePlayerPressedTexture;

	/** @brief QUIT GAME ボタン通常時のテクスチャ。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Visual")
	TObjectPtr<UTexture2D> QuitNormalTexture;

	/** @brief QUIT GAME ボタンホバー時（枠発光）のテクスチャ。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Visual")
	TObjectPtr<UTexture2D> QuitHoveredTexture;

	/** @brief QUIT GAME ボタン押下時（暗転）のテクスチャ。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Visual")
	TObjectPtr<UTexture2D> QuitPressedTexture;

	/** @brief 右側ロゴ配置の中心アンカー座標（0..1）。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Layout")
	FVector2D LogoAnchorCenter = FVector2D(0.745f, 0.240f);

	/** @brief ロゴ表示サイズ（1920x1080基準ピクセル）。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Layout")
	FVector2D LogoDisplaySize = FVector2D(480.0f, 265.0f);

	/** @brief 2P MODE ボタン配置の中心アンカー座標（0..1）。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Layout")
	FVector2D StartButtonAnchorCenter = FVector2D(0.745f, 0.505f);

	/** @brief 1P MODE ボタン配置の中心アンカー座標（0..1）。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Layout")
	FVector2D SinglePlayerButtonAnchorCenter = FVector2D(0.745f, 0.635f);

	/** @brief QUIT ボタン配置の中心アンカー座標（0..1）。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Layout")
	FVector2D QuitButtonAnchorCenter = FVector2D(0.745f, 0.765f);

	/** @brief ボタン表示サイズ（1920x1080基準ピクセル、発光余白込み）。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Title|Layout")
	FVector2D ButtonDisplaySize = FVector2D(420.0f, 126.0f);

	/** @brief タイトルロゴ画像ウィジェット。 */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> Img_Logo;

	/** @brief 2P MODE（ゲーム開始）ボタン。 */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> Btn_StartGame;

	// 2026.12.19 李奕勋 start
	// /** @brief 1P MODE（プレースホルダ）ボタン。 */
	/** @brief 一人用の開始ボタン。 */
	// 2026.12.19 李奕勋 end
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> Btn_SinglePlayer;

	/** @brief ゲーム終了ボタン。 */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> Btn_QuitGame;

private:
	// 2026.12.19 李奕勋 start
	/**
	 * @brief 選択したゲームモードで共通ステージを開く。
	 * @param SelectedMode 起動する登攀モード。
	 */
	void OpenClimbLevel(TSubclassOf<ALeeClimbGameMode> SelectedMode);
	// 2026.12.19 李奕勋 end

	/** @brief 3状態テクスチャと選択状態からボタンスタイルを構築して適用する。 */
	void ApplyThreeStateButtonStyle(UButton* Button, UTexture2D* NormalTex, UTexture2D* HoveredTex, UTexture2D* PressedTex, bool bSelected) const;

	/** @brief 全ボタンの視覚状態（発光・通常）を現在の選択状態へ同期する。 */
	void RefreshButtonVisualStates();

	/** @brief 選択インデックスを上下に循環移動する。 */
	void MoveSelection(int32 Delta);

	/** @brief 2P MODE ボタンにマウスが乗った際に選択状態を同期する。 */
	UFUNCTION()
	void HandleStartHovered();

	/** @brief 1P MODE ボタンにマウスが乗った際に選択状態を同期する。 */
	UFUNCTION()
	void HandleSinglePlayerHovered();

	/** @brief QUIT GAME ボタンにマウスが乗った際に選択状態を同期する。 */
	UFUNCTION()
	void HandleQuitHovered();

	/** @brief デフォルトアセット参照が未設定の場合に標準テクスチャを補完ロードする。 */
	void EnsureDefaultTextures();

	/** @brief 現在フォーカス中のボタン番号（0=2P MODE, 1=1P MODE, 2=QUIT GAME）。 */
	int32 SelectedButtonIndex = 0;

	/** @brief 左スティックの連続切り替えを防ぐ残り待機時間（秒）。 */
	float StickRepeatCooldown = 0.0f;

	/** @brief 左スティックの前回方向（-1=上, 0=中立, 1=下）。 */
	int32 LastStickDirection = 0;
};
// 2026.12.18 Ku end
