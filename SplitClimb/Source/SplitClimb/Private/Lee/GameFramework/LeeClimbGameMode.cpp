// 2026.12.18 李奕勋 start
#include "Lee/GameFramework/LeeClimbGameMode.h"

#include "Blueprint/UserWidget.h"
#include "CoreGlobals.h"
#include "Engine/DataTable.h"
// 2026.12.16 Tanimura start------------------------------------------------
// 2P のローカルプレイヤー判定に使う
#include "Engine/LocalPlayer.h"
// 2026.12.16 Tanimura end--------------------------------------------------
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Lee/Actor/LeeClimbCheckpoint.h"
#include "Lee/Actor/LeeClimbTriggerVolume.h"
#include "Lee/Component/LeeBgmComponent.h"
#include "Lee/Component/LeeNarrativeComponent.h"
#include "Lee/UI/LeeMainHUDWidget.h"
#include "Lee/UI/LeeResultWidget.h"
// 2026.12.19 李奕勋 start
#include "Kismet/GameplayStatics.h"
#include "Lee/GameFramework/LeeResultGameMode.h"
#include "Misc/PackageName.h"
// 2026.12.19 李奕勋 end
#include "Tanimura/Actor/ClimbCharacter.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogLeeClimbGameMode, Log, All);

namespace
{
	/** @brief 登攀時間を画面に反映する間隔（秒）。 */
	constexpr float HUDRefreshInterval = 0.1f;

	/**
	 * @brief 無効なチェックポイントも比較できるように順番を取得する。
	 * @param Checkpoint 対象のチェックポイント。
	 * @return 有効な地点の順番。無効なら INDEX_NONE。
	 */
	int32 GetOrder(const ALeeClimbCheckpoint* Checkpoint)
	{
		return IsValid(Checkpoint) ? Checkpoint->GetCheckpointOrder() : INDEX_NONE;
	}
}

/** @brief 登攀用のポーンと楽曲・台詞の管理コンポーネントを設定する。 */
ALeeClimbGameMode::ALeeClimbGameMode()
{
	DefaultPawnClass = AClimbCharacter::StaticClass();
	// 2026.12.11 李奕勋 start
	/** @brief HUD とリザルトの Widget Blueprint は GameMode Blueprint の既定値で指定する。 */
	// MainHUDClass = ULeeMainHUDWidget::StaticClass();
	// ResultWidgetClass = ULeeResultWidget::StaticClass();
	// 2026.12.11 李奕勋 end
	BgmComponent = CreateDefaultSubobject<ULeeBgmComponent>(TEXT("StageBgm"));
	NarrativeComponent = CreateDefaultSubobject<ULeeNarrativeComponent>(TEXT("StageNarrative"));
}

// 2026.12.16 Tanimura start------------------------------------------------
// 2P 以降のローカルプレイヤーは 1P のキャラクターを共有するため Pawn をスポーンしない
/** @brief 追加のローカルプレイヤーによるポーンの重複生成を防ぐ。 */
UClass* ALeeClimbGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	if (const APlayerController* PlayerController = Cast<APlayerController>(InController)) {
		if (const ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer()) {
			if (LocalPlayer->GetControllerId() != 0) {
				return nullptr;
			}
		}
	}
	return Super::GetDefaultPawnClassForController_Implementation(InController);
}
// 2026.12.16 Tanimura end--------------------------------------------------

/** @brief ローカルプレイヤーの操作開始に合わせて初回開始と再開を振り分ける。 */
void ALeeClimbGameMode::FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation)
{
	Super::FinishRestartPlayer(NewPlayer, StartRotation);

	APlayerController* PlayerController = Cast<APlayerController>(NewPlayer);
	ACharacter* Character = PlayerController ? Cast<ACharacter>(PlayerController->GetPawn()) : nullptr;
	if (!IsValid(Character) || !PlayerController->IsLocalController())
	{
		return;
	}

	if (MatchPhase == ELeeMatchPhase::WaitingToStart)
	{
		ActiveController = PlayerController;
		ObserveCharacter(Character);
		StartClimb(*PlayerController);
	}
	else if (MatchPhase == ELeeMatchPhase::Climbing && ActiveController.Get() == PlayerController && ActiveCharacter.Get() != Character)
	{
		ObserveCharacter(Character);
		ALeeClimbTriggerVolume::RefreshForCharacter(Character);
	}
}

/** @brief 復帰予約と計時更新を止め、画面上のウィジェットを取り除く。 */
void ALeeClimbGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(RespawnTimer);
	GetWorldTimerManager().ClearTimer(HUDTimer);
	// 2026.12.19 李奕勋 start
	GetWorldTimerManager().ClearTimer(ResultTimer);
	// 2026.12.19 李奕勋 end
	ObserveCharacter(nullptr);
	if (MainHUD)
	{
		MainHUD->RemoveFromParent();
	}
	if (ResultWidget)
	{
		ResultWidget->RemoveFromParent();
	}
	Super::EndPlay(EndPlayReason);
}

/** @brief 計時、画面表示、台詞と楽曲を開始し、開始位置の領域を再評価する。 */
void ALeeClimbGameMode::StartClimb(APlayerController& PlayerController)
{
	// 2026.12.18 李奕勋 start
	/** @brief タイトルの UI 専用設定を解除し、共用ビューポートで両プレイヤーのゲーム入力を受け付ける。 */
	PlayerController.bShowMouseCursor = false;
	PlayerController.SetInputMode(FInputModeGameOnly());
	// 2026.12.18 李奕勋 end

	ClimbStartTime = GetWorld()->GetTimeSeconds();
	MatchPhase = ELeeMatchPhase::Climbing;
	BgmComponent->Configure(StageAudioConfig.Get());
	NarrativeComponent->Configure(NarrativeTable.Get(), StageAudioConfig ? StageAudioConfig->GlobalNarrativeMinInterval : 2.0f);
	NarrativeComponent->OnVoiceActiveChanged.AddUObject(BgmComponent.Get(), &ULeeBgmComponent::SetVoiceActive);

	if (MainHUDClass)
	{
		MainHUD = CreateWidget<ULeeMainHUDWidget>(&PlayerController, MainHUDClass);
		if (MainHUD)
		{
			MainHUD->AddToViewport();
			NarrativeComponent->OnSubtitleUpdated.AddUObject(MainHUD.Get(), &ULeeMainHUDWidget::ShowSubtitle);
			NarrativeComponent->OnSubtitleCleared.AddUObject(MainHUD.Get(), &ULeeMainHUDWidget::ClearSubtitle);
			RefreshMainHUDTime();
			GetWorldTimerManager().SetTimer(HUDTimer, this, &ALeeClimbGameMode::RefreshMainHUDTime, HUDRefreshInterval, true);
		}
	}

	if (StageAudioConfig)
	{
		PlayBgm(StageAudioConfig->DefaultStageBgm.Get());
	}
	UE_LOG(LogLeeClimbGameMode, Log, TEXT("Climb started with %s."), *GetNameSafe(ActiveCharacter.Get()));
	TriggerNarrative(ELeeNarrativeTriggerType::StageStart);
	ALeeClimbTriggerVolume::RefreshForCharacter(ActiveCharacter.Get());
}

/** @brief 登攀中の操作対象と実際に所有されているポーンが一致するか確認する。 */
bool ALeeClimbGameMode::CanAcceptTrigger(const ACharacter* Character) const
{
	const APlayerController* PlayerController = ActiveController.Get();
	return MatchPhase == ELeeMatchPhase::Climbing && IsValid(Character) && Character == ActiveCharacter.Get()
		&& PlayerController && Character == PlayerController->GetPawn();
}

/** @brief 初訪問と再訪問を区別し、先の地点に進んだ時だけ復帰先を更新する。 */
void ALeeClimbGameMode::NotifyCheckpointActivated(ACharacter* Character, ALeeClimbCheckpoint* Checkpoint)
{
	if (!CanAcceptTrigger(Character) || !IsValid(Checkpoint) || Checkpoint->GetWorld() != GetWorld())
	{
		return;
	}

	const int32 PreviousOrder = GetOrder(CurrentCheckpoint.Get());
	const int32 ActivatedOrder = Checkpoint->GetCheckpointOrder();
	const TWeakObjectPtr<ALeeClimbCheckpoint> Visit(Checkpoint);
	const bool bFirstVisit = !VisitedCheckpoints.Contains(Visit);
	VisitedCheckpoints.Add(Visit);
	HighestCheckpointOrder = FMath::Max(HighestCheckpointOrder, ActivatedOrder);

	if (!IsValid(CurrentCheckpoint.Get()) || ActivatedOrder > PreviousOrder)
	{
		CurrentCheckpoint = Checkpoint;
		PlayBgm(Checkpoint->GetCheckpointBgmOverride());
	}

	UE_LOG(LogLeeClimbGameMode, Log, TEXT("Checkpoint %s (order %d, first visit: %s); active checkpoint: %s, highest order: %d."),
		*GetNameSafe(Checkpoint), ActivatedOrder, bFirstVisit ? TEXT("true") : TEXT("false"),
		*GetNameSafe(CurrentCheckpoint.Get()), HighestCheckpointOrder);
	TriggerNarrative(bFirstVisit ? ELeeNarrativeTriggerType::CheckpointFirstReach : ELeeNarrativeTriggerType::CheckpointRevisit,
		Checkpoint->GetCheckpointId(), PreviousOrder);
}

/** @brief 重複した落下通知を防ぐため復帰中に切り替えて処理を予約する。 */
void ALeeClimbGameMode::RequestFallRespawn(ACharacter* Character, ALeeClimbCheckpoint* OverrideTarget, FName FallTag)
{
	if (!CanAcceptTrigger(Character))
	{
		return;
	}

	PendingRespawn = {Character, OverrideTarget, FallTag, GFrameCounter};
	MatchPhase = ELeeMatchPhase::Respawning;
	RespawnTimer = GetWorldTimerManager().SetTimerForNextTick(this, &ALeeClimbGameMode::ProcessPendingRespawn);
}

/** @brief 指定地点、現在地、開始地点の順に復帰を試し、成功した地点で進行を確定する。 */
void ALeeClimbGameMode::ProcessPendingRespawn()
{
	if (MatchPhase != ELeeMatchPhase::Respawning)
	{
		return;
	}
	if (PendingRespawn.RequestFrame == GFrameCounter)
	{
		/** @brief 同じフレーム内でタイマーが発火した場合は次回へ延期する。 */
		RespawnTimer = GetWorldTimerManager().SetTimerForNextTick(this, &ALeeClimbGameMode::ProcessPendingRespawn);
		return;
	}
	const FPendingRespawn Request = PendingRespawn;
	PendingRespawn = {};

	APlayerController* PlayerController = ActiveController.Get();
	ACharacter* PreviousCharacter = Request.Character.Get();
	if (!PreviousCharacter || !PlayerController || PreviousCharacter != PlayerController->GetPawn())
	{
		MatchPhase = ELeeMatchPhase::Climbing;
		UE_LOG(LogLeeClimbGameMode, Warning, TEXT("Respawn canceled because the falling character is no longer possessed."));
		return;
	}

	const int32 PreviousOrder = GetOrder(CurrentCheckpoint.Get());
	/** @brief 有効な下位指定を先に試し、現在地でも復帰できなければ開始地点まで候補を広げる。 */
	TArray<ALeeClimbCheckpoint*, TInlineAllocator<2>> Candidates;
	if (ALeeClimbCheckpoint* OverrideTarget = Request.OverrideTarget.Get(); OverrideTarget
		&& OverrideTarget->GetWorld() == GetWorld() && OverrideTarget->GetCheckpointOrder() < PreviousOrder)
	{
		Candidates.Add(OverrideTarget);
	}
	if (IsValid(CurrentCheckpoint.Get()))
	{
		Candidates.AddUnique(CurrentCheckpoint.Get());
	}

	ACharacter* NewCharacter = nullptr;
	ALeeClimbCheckpoint* ResolvedCheckpoint = nullptr;
	for (ALeeClimbCheckpoint* Candidate : Candidates)
	{
		NewCharacter = TryRespawnAt(*PlayerController, *PreviousCharacter, Candidate->GetSpawnTransform());
		if (NewCharacter)
		{
			ResolvedCheckpoint = Candidate;
			break;
		}
	}
	if (!NewCharacter)
	{
		if (const APlayerStart* PlayerStart = Cast<APlayerStart>(FindPlayerStart(PlayerController)))
		{
			NewCharacter = TryRespawnAt(*PlayerController, *PreviousCharacter, PlayerStart->GetActorTransform());
		}
	}
	if (!NewCharacter)
	{
		MatchPhase = ELeeMatchPhase::Climbing;
		UE_LOG(LogLeeClimbGameMode, Warning, TEXT("All respawn candidates failed for %s; keeping the current character and progress."),
			*GetNameSafe(PreviousCharacter));
		return;
	}

	ObserveCharacter(NewCharacter);
	PreviousCharacter->Destroy();
	CurrentCheckpoint = ResolvedCheckpoint;
	++TotalFallCount;
	MatchPhase = ELeeMatchPhase::Climbing;

	const bool bRolledBack = GetOrder(ResolvedCheckpoint) < PreviousOrder;
	if (!ResolvedCheckpoint)
	{
		LastRespawnOutcome = ELeeRespawnOutcome::ReturnedToPlayerStart;
	}
	else
	{
		LastRespawnOutcome = bRolledBack ? ELeeRespawnOutcome::RolledBackToLowerCheckpoint : ELeeRespawnOutcome::ReturnedToCurrentCheckpoint;
	}
	if (bRolledBack && StageAudioConfig && StageAudioConfig->bUpdateBgmOnRollback)
	{
		USoundBase* CheckpointBgm = ResolvedCheckpoint ? ResolvedCheckpoint->GetCheckpointBgmOverride() : nullptr;
		PlayBgm(CheckpointBgm ? CheckpointBgm : StageAudioConfig->DefaultStageBgm.Get());
	}

	ELeeNarrativeTriggerType TriggerType = bRolledBack ? ELeeNarrativeTriggerType::FallRollbackLowerCheckpoint
		: ELeeNarrativeTriggerType::FallRespawnSameCheckpoint;
	if (FallCountMilestones.Contains(TotalFallCount))
	{
		TriggerType = ELeeNarrativeTriggerType::FallCountMilestone;
	}
	const FName TargetId = !Request.FallTag.IsNone() ? Request.FallTag : (ResolvedCheckpoint ? ResolvedCheckpoint->GetCheckpointId() : NAME_None);
	UE_LOG(LogLeeClimbGameMode, Log, TEXT("Respawn %d succeeded at %s (order %d -> %d) with %s."), TotalFallCount,
		ResolvedCheckpoint ? *GetNameSafe(ResolvedCheckpoint) : TEXT("PlayerStart"), PreviousOrder, GetOrder(ResolvedCheckpoint),
		*GetNameSafe(NewCharacter));
	TriggerNarrative(TriggerType, TargetId, PreviousOrder);
	ALeeClimbTriggerVolume::RefreshForCharacter(NewCharacter, ResolvedCheckpoint);
}

/** @brief 新しいポーンへの操作移行に成功してから以前のキャラクターを破棄する。 */
ACharacter* ALeeClimbGameMode::TryRespawnAt(APlayerController& PlayerController, ACharacter& PreviousCharacter, const FTransform& Transform)
{
	if (!IsValid(&PreviousCharacter) || PlayerController.GetPawn() != &PreviousCharacter)
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
	ACharacter* NewCharacter = GetWorld()->SpawnActor<ACharacter>(PreviousCharacter.GetClass(), Transform, SpawnParameters);
	if (!IsValid(NewCharacter))
	{
		UE_LOG(LogLeeClimbGameMode, Verbose, TEXT("Respawn location blocked at %s."), *Transform.GetLocation().ToString());
		return nullptr;
	}

	/** @brief 操作権の移行に失敗した時に戻せるよう、ここでは元のポーンを残しておく。 */
	PlayerController.Possess(NewCharacter);
	if (PlayerController.GetPawn() != NewCharacter || !IsValid(NewCharacter))
	{
		if (!PlayerController.GetPawn() && IsValid(&PreviousCharacter))
		{
			PlayerController.Possess(&PreviousCharacter);
		}
		if (IsValid(NewCharacter))
		{
			NewCharacter->Destroy();
		}
		return nullptr;
	}

	PlayerController.SetControlRotation(NewCharacter->GetActorRotation());
	SetPlayerDefaults(NewCharacter);
	return NewCharacter;
}

/** @brief 以前の移動監視を解除し、操作対象と落下開始高度を更新する。 */
void ALeeClimbGameMode::ObserveCharacter(ACharacter* Character)
{
	if (ACharacter* PreviousCharacter = ActiveCharacter.Get())
	{
		PreviousCharacter->MovementModeChangedDelegate.RemoveDynamic(this, &ALeeClimbGameMode::OnCharacterMovementModeChanged);
	}
	ActiveCharacter = Character;
	ActiveFallStartZ.Reset();
	if (Character)
	{
		Character->MovementModeChangedDelegate.AddUniqueDynamic(this, &ALeeClimbGameMode::OnCharacterMovementModeChanged);
		if (Character->GetCharacterMovement()->IsFalling())
		{
			ActiveFallStartZ = Character->GetActorLocation().Z;
		}
	}
}

/** @brief 落下開始と終了を検出し、ステージの規則に応じて着地を処理する。 */
void ALeeClimbGameMode::OnCharacterMovementModeChanged(ACharacter* Character, EMovementMode PreviousMovementMode, uint8)
{
	if (!CanAcceptTrigger(Character))
	{
		return;
	}

	const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	if (Movement->IsFalling())
	{
		ActiveFallStartZ = Character->GetActorLocation().Z;
	}
	else if (PreviousMovementMode == MOVE_Falling && ActiveFallStartZ.IsSet())
	{
		const double FallDistance = ActiveFallStartZ.GetValue() - Character->GetActorLocation().Z;
		ActiveFallStartZ.Reset();
		// 2026.12.14 李奕勋 start
		if (bPhysicalTowerFalls)
		{
			/** @brief 空中で掴み直した場合は着地として数えない。 */
			if (Movement->IsMovingOnGround()) ResolveTowerLanding(*Character, FallDistance);
			return;
		}
		// 2026.12.14 李奕勋 end
		if ((Movement->IsMovingOnGround() || Movement->MovementMode == MOVE_None) && FallDistance > HardFallNotifyDistanceCm)
		{
			UE_LOG(LogLeeClimbGameMode, Log, TEXT("Recovered from a %.1f cm fall without respawning."), FallDistance);
			TriggerNarrative(ELeeNarrativeTriggerType::HardFallRecovered);
		}
	}
}

// 2026.12.14 李奕勋 start
/** @brief 着地した段の音楽に戻す。最高到達点と既訪問の履歴は保持する。 */
void ALeeClimbGameMode::ResolveTowerLanding(ACharacter& Character, double Distance)
{
	const double Height = Character.GetActorLocation().Z;
	const int32 Previous = GetOrder(CurrentCheckpoint.Get());
	ALeeClimbCheckpoint* Landing = nullptr;
	for (const auto& Visit : VisitedCheckpoints)
	{
		ALeeClimbCheckpoint* Point = Visit.Get();
		if (Point && Point->GetSpawnTransform().GetLocation().Z <= Height + 35.0 && GetOrder(Point) > GetOrder(Landing))
		{
			Landing = Point;
		}
	}
	const bool bRollback = GetOrder(Landing) < Previous;
	if (bRollback)
	{
		CurrentCheckpoint = Landing;
		USoundBase* Track = Landing ? Landing->GetCheckpointBgmOverride() : nullptr;
		PlayBgm(Track ? Track : (StageAudioConfig ? StageAudioConfig->DefaultStageBgm.Get() : nullptr));
	}
	const bool bReturn = Height < 150.0 && (bRollback || Height + Distance >= 690.0);
	if (Distance > 600.0 || bReturn)
	{
		++HardFallCount;
		TriggerNarrative(ELeeNarrativeTriggerType::HardFallRecovered,
			Height < 150.0 ? FName(TEXT("TowerBase")) : FName(TEXT("LowerShelf")), Previous);
	}
	else if (Distance >= 300.0)
	{
		TriggerNarrative(ELeeNarrativeTriggerType::CustomTag, TEXT("MediumFall"), Previous);
	}
	UE_LOG(LogLeeClimbGameMode, Log, TEXT("Tower landing Z=%.1f drop=%.1f order=%d->%d hard=%d"),
		Height, Distance, Previous, GetOrder(CurrentCheckpoint.Get()), HardFallCount);
}
// 2026.12.14 李奕勋 end

/** @brief 経過時間を確定してクリア演出とリザルト表示へ移る。 */
void ALeeClimbGameMode::NotifyGoalReached(ACharacter* Character)
{
	if (!CanAcceptTrigger(Character))
	{
		return;
	}

	/** @brief クリア後の時刻取得は確定値を参照するため、進行状態を変更する前に計時を止める。 */
	ClearedTime = GetElapsedClimbSeconds();
	MatchPhase = ELeeMatchPhase::StageCleared;
	GetWorldTimerManager().ClearTimer(HUDTimer);
	RefreshMainHUDTime();
	if (StageAudioConfig)
	{
		PlayBgm(StageAudioConfig->StageClearBgm.Get());
	}
	TriggerNarrative(ELeeNarrativeTriggerType::StageClear);
	UE_LOG(LogLeeClimbGameMode, Log, TEXT("Climb cleared in %.2f seconds after %d respawns."), ClearedTime, TotalFallCount);

	APlayerController* PlayerController = ActiveController.Get();
	Character->DisableInput(PlayerController);
	Character->SetActorTickEnabled(false);
	Character->GetCharacterMovement()->DisableMovement();
	// 2026.12.19 李奕勋 start
	if (!ResultLevelAsset.IsNull())
	{
		if (FPackageName::DoesPackageExist(ResultLevelAsset.ToSoftObjectPath().GetLongPackageName()))
		{
			GetWorldTimerManager().SetTimer(ResultTimer, this, &ThisClass::OpenResultWhenReady, 0.1f, true);
			return;
		}
		UE_LOG(LogLeeClimbGameMode, Warning, TEXT("Missing result map %s. Using the local result widget."), *ResultLevelAsset.ToString());
	}
	// 2026.12.19 李奕勋 end
	if (ResultWidgetClass)
	{
		ResultWidget = CreateWidget<ULeeResultWidget>(PlayerController, ResultWidgetClass);
		if (ResultWidget)
		{
			// 2026.12.14 李奕勋 start
			// ResultWidget->SetResult(ClearedTime, TotalFallCount);
			ResultWidget->SetResult(ClearedTime, bPhysicalTowerFalls ? HardFallCount : TotalFallCount);
			// 2026.12.14 李奕勋 end
			ResultWidget->AddToViewport(10);
			PlayerController->bShowMouseCursor = true;
			FInputModeUIOnly InputMode;
			InputMode.SetWidgetToFocus(ResultWidget->TakeWidget());
			PlayerController->SetInputMode(InputMode);
		}
	}
}

// 2026.12.19 李奕勋 start
/** @brief 音声が停止しない場合でもリザルトへ進めるよう待ち時間に上限を設ける。 */
void ALeeClimbGameMode::OpenResultWhenReady()
{
	constexpr double MaxWaitSeconds = 10.0;
	if (NarrativeComponent->HasPendingPlayback() && GetWorld()->GetTimeSeconds() - ClimbStartTime - ClearedTime < MaxWaitSeconds)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(ResultTimer);
	/** @brief 共用キャラクターに参加した右手専用プレイヤーだけを外す。 */
	if (APlayerController* Second = UGameplayStatics::GetPlayerController(this, 1);
		Second && Second->IsLocalController() && !Second->GetPawn())
	{
		UGameplayStatics::RemovePlayer(Second, false);
	}
	const FString Options = ALeeResultGameMode::MakeOptions(ClearedTime, bPhysicalTowerFalls ? HardFallCount : TotalFallCount, bPhysicalTowerFalls);
	UGameplayStatics::OpenLevelBySoftObjectPtr(this, ResultLevelAsset, true, Options);
}
// 2026.12.19 李奕勋 end

/** @brief 有効な操作対象からの空でない演出タグを受け付ける。 */
void ALeeClimbGameMode::NotifyNarrativeTrigger(ACharacter* Character, FName Tag)
{
	if (CanAcceptTrigger(Character) && !Tag.IsNone())
	{
		TriggerNarrative(ELeeNarrativeTriggerType::CustomTag, Tag);
	}
}

/** @brief 登攀中と復帰中は開始時刻との差、それ以外は確定値を返す。 */
float ALeeClimbGameMode::GetElapsedClimbSeconds() const
{
	const UWorld* World = GetWorld();
	if (World && (MatchPhase == ELeeMatchPhase::Climbing || MatchPhase == ELeeMatchPhase::Respawning))
	{
		return static_cast<float>(World->GetTimeSeconds() - ClimbStartTime);
	}
	return ClearedTime;
}

/** @brief 計測した経過秒数を登攀画面に送る。 */
void ALeeClimbGameMode::RefreshMainHUDTime()
{
	if (MainHUD)
	{
		MainHUD->SetClimbTime(GetElapsedClimbSeconds());
	}
}

/** @brief 指定された曲へステージ設定の時間で切り替える。 */
void ALeeClimbGameMode::PlayBgm(USoundBase* Sound)
{
	if (Sound)
	{
		BgmComponent->TransitionToBgm(Sound, StageAudioConfig ? StageAudioConfig->DefaultCrossfadeSeconds : 1.5f);
	}
}

/** @brief 地点の前後関係と落下回数を演出の選択条件にまとめる。 */
void ALeeClimbGameMode::TriggerNarrative(ELeeNarrativeTriggerType TriggerType, FName TargetId, int32 PreviousOrder)
{
	FLeeNarrativeEventContext Context;
	Context.TriggerType = TriggerType;
	Context.TargetId = TargetId;
	Context.TotalFallCount = TotalFallCount;
	Context.CurrentCheckpointOrder = GetOrder(CurrentCheckpoint.Get());
	Context.PreviousCheckpointOrder = PreviousOrder;
	NarrativeComponent->Trigger(Context);
}
// 2026.12.18 李奕勋 end
