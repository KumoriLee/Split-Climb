// 2026.12.18 Ku start
#include "Ku/UI/KuTitleWidget.h"

// 2026.12.19 李奕勋 start
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Lee/GameFramework/LeeClimbGameMode.h"
// 2026.12.19 李奕勋 end

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "Types/SlateEnums.h"

namespace
{
	// 2026.12.19 李奕勋 start
	/**
	 * @brief 登攀中に右手を担当したポーンなしの追加プレイヤーを外す。
	 * @param Instance タイトルを表示中のゲームインスタンス。
	 * @return 主プレイヤーだけが残っていれば true。
	 */
	bool PrepareSoloPlayer(UGameInstance* Instance)
	{
		if (!Instance)
		{
			return false;
		}
		if (Instance->GetNumLocalPlayers() == 2)
		{
			ULocalPlayer* Second = Instance->GetLocalPlayerByIndex(1);
			APlayerController* Controller = Second->GetPlayerController(Instance->GetWorld());
			if (!Controller || !Controller->GetPawn())
			{
				Instance->RemoveLocalPlayer(Second);
			}
		}
		return Instance->GetNumLocalPlayers() == 1;
	}
	// 2026.12.19 李奕勋 end

	/** @brief 指定パスの UI テクスチャを未設定時のみ読み込む。 */
	UTexture2D* LoadTitleTextureIfNull(TObjectPtr<UTexture2D>& Slot, const TCHAR* AssetPath)
	{
		if (!Slot)
		{
			Slot = LoadObject<UTexture2D>(nullptr, AssetPath);
		}
		return Slot.Get();
	}

	/** @brief 画像描画用の SlateBrush を生成する。 */
	FSlateBrush MakeImageBrush(UTexture2D* Texture, const FVector2D& Size)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.SetResourceObject(Texture);
		Brush.ImageSize = Size;
		Brush.TintColor = FSlateColor(FLinearColor::White);
		return Brush;
	}
}

/** @brief 既定のロゴ・3状態ボタンテクスチャを補完する。 */
void UKuTitleWidget::EnsureDefaultTextures()
{
	LoadTitleTextureIfNull(LogoTexture, TEXT("/Game/Image/T_SplitClimb_Logo_TextOnly.T_SplitClimb_Logo_TextOnly"));
	LoadTitleTextureIfNull(StartNormalTexture, TEXT("/Game/Image/TitleButtons/T_Btn_StartGame_Normal.T_Btn_StartGame_Normal"));
	LoadTitleTextureIfNull(StartHoveredTexture, TEXT("/Game/Image/TitleButtons/T_Btn_StartGame_Glow.T_Btn_StartGame_Glow"));
	LoadTitleTextureIfNull(StartPressedTexture, TEXT("/Game/Image/TitleButtons/T_Btn_StartGame_Dim.T_Btn_StartGame_Dim"));
	LoadTitleTextureIfNull(SinglePlayerNormalTexture, TEXT("/Game/Image/TitleButtons/T_Btn_SinglePlayer_Normal.T_Btn_SinglePlayer_Normal"));
	LoadTitleTextureIfNull(SinglePlayerHoveredTexture, TEXT("/Game/Image/TitleButtons/T_Btn_SinglePlayer_Glow.T_Btn_SinglePlayer_Glow"));
	LoadTitleTextureIfNull(SinglePlayerPressedTexture, TEXT("/Game/Image/TitleButtons/T_Btn_SinglePlayer_Dim.T_Btn_SinglePlayer_Dim"));
	LoadTitleTextureIfNull(QuitNormalTexture, TEXT("/Game/Image/TitleButtons/T_Btn_QuitGame_Normal.T_Btn_QuitGame_Normal"));
	LoadTitleTextureIfNull(QuitHoveredTexture, TEXT("/Game/Image/TitleButtons/T_Btn_QuitGame_Glow.T_Btn_QuitGame_Glow"));
	LoadTitleTextureIfNull(QuitPressedTexture, TEXT("/Game/Image/TitleButtons/T_Btn_QuitGame_Dim.T_Btn_QuitGame_Dim"));
}

/** @brief デザイナー側が空の場合、右側ロゴと縦積み2ボタンを自動構成する。 */
TSharedRef<SWidget> UKuTitleWidget::RebuildWidget()
{
	EnsureDefaultTextures();

	const UCanvasPanel* ExistingCanvas = WidgetTree ? Cast<UCanvasPanel>(WidgetTree->RootWidget) : nullptr;
	if (WidgetTree && (!WidgetTree->RootWidget || (ExistingCanvas && ExistingCanvas->GetChildrenCount() == 0)))
	{
		UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		WidgetTree->RootWidget = RootCanvas;

		Img_Logo = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Img_Logo"));
		if (LogoTexture)
		{
			Img_Logo->SetBrushFromTexture(LogoTexture, false);
		}
		if (UCanvasPanelSlot* LogoSlot = RootCanvas->AddChildToCanvas(Img_Logo))
		{
			LogoSlot->SetAnchors(FAnchors(LogoAnchorCenter.X, LogoAnchorCenter.Y, LogoAnchorCenter.X, LogoAnchorCenter.Y));
			LogoSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			LogoSlot->SetPosition(FVector2D::ZeroVector);
			LogoSlot->SetSize(LogoDisplaySize);
		}

		Btn_StartGame = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Btn_StartGame"));
		ApplyThreeStateButtonStyle(Btn_StartGame, StartNormalTexture, StartHoveredTexture, StartPressedTexture, true);
		if (UCanvasPanelSlot* StartSlot = RootCanvas->AddChildToCanvas(Btn_StartGame))
		{
			StartSlot->SetAnchors(FAnchors(StartButtonAnchorCenter.X, StartButtonAnchorCenter.Y, StartButtonAnchorCenter.X, StartButtonAnchorCenter.Y));
			StartSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			StartSlot->SetPosition(FVector2D::ZeroVector);
			StartSlot->SetSize(ButtonDisplaySize);
		}

		Btn_SinglePlayer = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Btn_SinglePlayer"));
		ApplyThreeStateButtonStyle(Btn_SinglePlayer, SinglePlayerNormalTexture, SinglePlayerHoveredTexture, SinglePlayerPressedTexture, false);
		if (UCanvasPanelSlot* SingleSlot = RootCanvas->AddChildToCanvas(Btn_SinglePlayer))
		{
			SingleSlot->SetAnchors(FAnchors(SinglePlayerButtonAnchorCenter.X, SinglePlayerButtonAnchorCenter.Y, SinglePlayerButtonAnchorCenter.X, SinglePlayerButtonAnchorCenter.Y));
			SingleSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			SingleSlot->SetPosition(FVector2D::ZeroVector);
			SingleSlot->SetSize(ButtonDisplaySize);
		}

		Btn_QuitGame = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Btn_QuitGame"));
		ApplyThreeStateButtonStyle(Btn_QuitGame, QuitNormalTexture, QuitHoveredTexture, QuitPressedTexture, false);
		if (UCanvasPanelSlot* QuitSlot = RootCanvas->AddChildToCanvas(Btn_QuitGame))
		{
			QuitSlot->SetAnchors(FAnchors(QuitButtonAnchorCenter.X, QuitButtonAnchorCenter.Y, QuitButtonAnchorCenter.X, QuitButtonAnchorCenter.Y));
			QuitSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			QuitSlot->SetPosition(FVector2D::ZeroVector);
			QuitSlot->SetSize(ButtonDisplaySize);
		}
	}

	return Super::RebuildWidget();
}

/** @brief 実行時にテクスチャとクリックイベントを確実にバインドする。 */
void UKuTitleWidget::NativeConstruct()
{
	Super::NativeConstruct();
	// 2026.12.19 李奕勋 start
	/** @brief マップ読込時のプレイヤー列挙が完了した後、タイトルで人数を戻す。 */
	PrepareSoloPlayer(GetGameInstance());
	// 2026.12.19 李奕勋 end
	EnsureDefaultTextures();

	if (Img_Logo && LogoTexture)
	{
		Img_Logo->SetBrushFromTexture(LogoTexture, false);
	}

	SetIsFocusable(true);

	if (Btn_StartGame)
	{
		Btn_StartGame->OnClicked.AddUniqueDynamic(this, &ThisClass::StartGame);
		Btn_StartGame->OnHovered.AddUniqueDynamic(this, &ThisClass::HandleStartHovered);
		SetDesiredFocusWidget(Btn_StartGame);
	}

	if (Btn_SinglePlayer)
	{
		Btn_SinglePlayer->OnClicked.AddUniqueDynamic(this, &ThisClass::StartSinglePlayer);
		Btn_SinglePlayer->OnHovered.AddUniqueDynamic(this, &ThisClass::HandleSinglePlayerHovered);
	}

	if (Btn_QuitGame)
	{
		Btn_QuitGame->OnClicked.AddUniqueDynamic(this, &ThisClass::QuitGame);
		Btn_QuitGame->OnHovered.AddUniqueDynamic(this, &ThisClass::HandleQuitHovered);
	}

	// 明示的な上下循環ナビゲーションを設定し左右へのフォーカス逸脱を防止する
	if (Btn_StartGame && Btn_SinglePlayer && Btn_QuitGame)
	{
		Btn_StartGame->SetNavigationRuleExplicit(EUINavigation::Up, Btn_QuitGame);
		Btn_StartGame->SetNavigationRuleExplicit(EUINavigation::Down, Btn_SinglePlayer);
		Btn_StartGame->SetNavigationRuleBase(EUINavigation::Left, EUINavigationRule::Stop);
		Btn_StartGame->SetNavigationRuleBase(EUINavigation::Right, EUINavigationRule::Stop);

		Btn_SinglePlayer->SetNavigationRuleExplicit(EUINavigation::Up, Btn_StartGame);
		Btn_SinglePlayer->SetNavigationRuleExplicit(EUINavigation::Down, Btn_QuitGame);
		Btn_SinglePlayer->SetNavigationRuleBase(EUINavigation::Left, EUINavigationRule::Stop);
		Btn_SinglePlayer->SetNavigationRuleBase(EUINavigation::Right, EUINavigationRule::Stop);

		Btn_QuitGame->SetNavigationRuleExplicit(EUINavigation::Up, Btn_SinglePlayer);
		Btn_QuitGame->SetNavigationRuleExplicit(EUINavigation::Down, Btn_StartGame);
		Btn_QuitGame->SetNavigationRuleBase(EUINavigation::Left, EUINavigationRule::Stop);
		Btn_QuitGame->SetNavigationRuleBase(EUINavigation::Right, EUINavigationRule::Stop);
	}

	StickRepeatCooldown = 0.0f;
	LastStickDirection = 0;
	SetSelectedButtonIndex(0, true);
}

/** @brief ウィジェット破棄時にクリック・ホバー購読を解除する。 */
void UKuTitleWidget::NativeDestruct()
{
	if (Btn_StartGame)
	{
		Btn_StartGame->OnClicked.RemoveDynamic(this, &ThisClass::StartGame);
		Btn_StartGame->OnHovered.RemoveDynamic(this, &ThisClass::HandleStartHovered);
	}
	if (Btn_SinglePlayer)
	{
		Btn_SinglePlayer->OnClicked.RemoveDynamic(this, &ThisClass::StartSinglePlayer);
		Btn_SinglePlayer->OnHovered.RemoveDynamic(this, &ThisClass::HandleSinglePlayerHovered);
	}
	if (Btn_QuitGame)
	{
		Btn_QuitGame->OnClicked.RemoveDynamic(this, &ThisClass::QuitGame);
		Btn_QuitGame->OnHovered.RemoveDynamic(this, &ThisClass::HandleQuitHovered);
	}
	Super::NativeDestruct();
}

/** @brief ゲームパッドおよびキーボードの上下移動を処理する。決定入力はフォーカス中ボタンのネイティブ押下/クリックへ委譲する。 */
FReply UKuTitleWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();

	if (Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Up || Key == EKeys::W)
	{
		MoveSelection(-1);
		return FReply::Handled();
	}

	if (Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down || Key == EKeys::Down || Key == EKeys::S)
	{
		MoveSelection(1);
		return FReply::Handled();
	}

	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

/** @brief 左スティックの傾きから上下選択を切り替え、連続入力を制御する。 */
FReply UKuTitleWidget::NativeOnAnalogValueChanged(const FGeometry& InGeometry, const FAnalogInputEvent& InAnalogEvent)
{
	if (InAnalogEvent.GetKey() == EKeys::Gamepad_LeftY)
	{
		const float Value = InAnalogEvent.GetAnalogValue();
		constexpr float ActivateThreshold = 0.55f;
		constexpr float ReleaseThreshold = 0.25f;
		constexpr float RepeatDelaySeconds = 0.24f;

		if (FMath::Abs(Value) < ReleaseThreshold)
		{
			LastStickDirection = 0;
			StickRepeatCooldown = 0.0f;
			return FReply::Handled();
		}

		// UE の左スティック Y は上が正、下が負
		const int32 DesiredDir = (Value > ActivateThreshold) ? -1 : ((Value < -ActivateThreshold) ? 1 : 0);
		if (DesiredDir != 0 && (DesiredDir != LastStickDirection || StickRepeatCooldown <= 0.0f))
		{
			MoveSelection(DesiredDir);
			LastStickDirection = DesiredDir;
			StickRepeatCooldown = RepeatDelaySeconds;
			return FReply::Handled();
		}
	}

	return Super::NativeOnAnalogValueChanged(InGeometry, InAnalogEvent);
}

/** @brief スティックの連続選択クールダウンとフォーカス喪失時の自動復帰を更新する。 */
void UKuTitleWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (StickRepeatCooldown > 0.0f)
	{
		StickRepeatCooldown = FMath::Max(0.0f, StickRepeatCooldown - InDeltaTime);
	}

	// 背景クリック等でフォーカスが外れた場合もゲームパッド操作を継続できるよう復帰する
	if (!HasAnyUserFocus())
	{
		SetSelectedButtonIndex(SelectedButtonIndex, true);
	}
}

/** @brief 選択インデックスを循環させてフォーカスと発光状態を更新する。 */
void UKuTitleWidget::MoveSelection(int32 Delta)
{
	constexpr int32 ButtonCount = 3;
	const int32 NextIndex = (SelectedButtonIndex + Delta % ButtonCount + ButtonCount) % ButtonCount;
	SetSelectedButtonIndex(NextIndex, true);
}

/** @brief 選択インデックスを反映し、必要に応じて対象ボタンへフォーカスを移す。 */
void UKuTitleWidget::SetSelectedButtonIndex(int32 NewIndex, bool bMoveFocus)
{
	SelectedButtonIndex = FMath::Clamp(NewIndex, 0, 2);
	RefreshButtonVisualStates();

	if (!bMoveFocus)
	{
		return;
	}

	UButton* TargetButton = nullptr;
	switch (SelectedButtonIndex)
	{
	case 0:
		TargetButton = Btn_StartGame;
		break;
	case 1:
		TargetButton = Btn_SinglePlayer;
		break;
	case 2:
		TargetButton = Btn_QuitGame;
		break;
	default:
		break;
	}

	if (TargetButton)
	{
		TargetButton->SetKeyboardFocus();
	}
}

/** @brief 全ボタンへ選択発光・通常・押下暗転スタイルを一括適用する。 */
void UKuTitleWidget::RefreshButtonVisualStates()
{
	ApplyThreeStateButtonStyle(Btn_StartGame, StartNormalTexture, StartHoveredTexture, StartPressedTexture, SelectedButtonIndex == 0);
	ApplyThreeStateButtonStyle(Btn_SinglePlayer, SinglePlayerNormalTexture, SinglePlayerHoveredTexture, SinglePlayerPressedTexture, SelectedButtonIndex == 1);
	ApplyThreeStateButtonStyle(Btn_QuitGame, QuitNormalTexture, QuitHoveredTexture, QuitPressedTexture, SelectedButtonIndex == 2);
}

/** @brief 2P MODE ボタンのホバーを選択状態へ同期する。 */
void UKuTitleWidget::HandleStartHovered()
{
	SetSelectedButtonIndex(0, true);
}

/** @brief 1P MODE ボタンのホバーを選択状態へ同期する。 */
void UKuTitleWidget::HandleSinglePlayerHovered()
{
	SetSelectedButtonIndex(1, true);
}

/** @brief QUIT GAME ボタンのホバーを選択状態へ同期する。 */
void UKuTitleWidget::HandleQuitHovered()
{
	SetSelectedButtonIndex(2, true);
}

/** @brief 通常・選択発光・押下暗転の3状態スタイルをボタンへ適用する。 */
void UKuTitleWidget::ApplyThreeStateButtonStyle(UButton* Button, UTexture2D* NormalTex, UTexture2D* HoveredTex, UTexture2D* PressedTex, bool bSelected) const
{
	if (!Button || !NormalTex)
	{
		return;
	}

	UTexture2D* GlowTex = HoveredTex ? HoveredTex : NormalTex;
	UTexture2D* DimTex = PressedTex ? PressedTex : NormalTex;

	FButtonStyle Style = Button->GetStyle();
	Style.Normal = MakeImageBrush(bSelected ? GlowTex : NormalTex, ButtonDisplaySize);
	Style.Hovered = MakeImageBrush(GlowTex, ButtonDisplaySize);
	Style.Pressed = MakeImageBrush(DimTex, ButtonDisplaySize);
	Style.Disabled = MakeImageBrush(DimTex, ButtonDisplaySize);
	Style.NormalPadding = FMargin(0.0f);
	Style.PressedPadding = FMargin(0.0f, 2.0f, 0.0f, 0.0f);
	Button->SetStyle(Style);
	Button->SetBackgroundColor(FLinearColor::White);
}

/** @brief 2人モード（開始）対象レベルを開く。 */
void UKuTitleWidget::StartGame()
{
	// 2026.12.19 李奕勋 start
	/** @brief クラス設定のない従来のタイトルでは、マップ既定の二人用モードを使用する。 */
	// if (!StartLevelAsset.IsNull())
	if (!TwoPlayerGameMode && !StartLevelAsset.IsNull())
	{
		UGameplayStatics::OpenLevelBySoftObjectPtr(this, StartLevelAsset);
		return;
	}
	OpenClimbLevel(TwoPlayerGameMode);
	// 2026.12.19 李奕勋 end
}

// 2026.12.19 李奕勋 start
// /** @brief 1人モードボタンのプレースホルダ。現状は遷移や終了を行わない。 */
/** @brief 二人用の入力が残っていないことを確認して一人用を開始する。 */
void UKuTitleWidget::StartSinglePlayer()
{
	if (!PrepareSoloPlayer(GetGameInstance()))
	{
		UE_LOG(LogTemp, Error, TEXT("Cannot start solo climb with an unexpected local player count."));
		return;
	}
	OpenClimbLevel(SinglePlayerGameMode);
}

/** @brief 前回の遷移オプションを引き継がず、選択されたクラスを指定する。 */
void UKuTitleWidget::OpenClimbLevel(TSubclassOf<ALeeClimbGameMode> SelectedMode)
{
	if (StartLevelAsset.IsNull() || !SelectedMode)
	{
		UE_LOG(LogTemp, Error, TEXT("Missing climb map or GameMode on %s."), *GetNameSafe(GetClass()));
		return;
	}
	const FString Options = FString::Printf(TEXT("game=%s"), *SelectedMode->GetPathName());
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, StartLevelAsset, true, Options);
}
// 2026.12.19 李奕勋 end

/** @brief ゲームを終了する。 */
void UKuTitleWidget::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}
// 2026.12.18 Ku end
