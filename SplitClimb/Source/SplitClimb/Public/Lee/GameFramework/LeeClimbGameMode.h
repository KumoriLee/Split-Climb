// 2026.12.18 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/GameModeBase.h"
#include "Lee/Data/LeeClimbTypes.h"
#include "Misc/Optional.h"
#include "LeeClimbGameMode.generated.h"

class ACharacter;
class ALeeClimbCheckpoint;
class APlayerController;
class UDataTable;
class ULeeBgmComponent;
class ULeeMainHUDWidget;
class ULeeNarrativeComponent;
class ULeeResultWidget;
class USoundBase;

/** @brief 登攀の進行、復帰、計時、演出を管理するゲームモード。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API ALeeClimbGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	/** @brief 登攀用のポーンと楽曲・台詞の管理コンポーネントを設定する。 */
	ALeeClimbGameMode();

	/**
	 * @brief チェックポイントへの到達を登録する。
	 * @param Character 到達した登攀キャラクター。
	 * @param Checkpoint 到達したチェックポイント。
	 */
	void NotifyCheckpointActivated(ACharacter* Character, ALeeClimbCheckpoint* Checkpoint);

	/**
	 * @brief 落下からの復帰を次のフレームに予約する。
	 * @param Character 落下した登攀キャラクター。
	 * @param OverrideTarget 優先する下位チェックポイント。未指定の場合は nullptr。
	 * @param FallTag 落下エリアに割り当てた演出タグ。
	 */
	void RequestFallRespawn(ACharacter* Character, ALeeClimbCheckpoint* OverrideTarget, FName FallTag);

	/**
	 * @brief 登攀を完了し、リザルトを表示する。
	 * @param Character ゴールに到達した登攀キャラクター。
	 */
	void NotifyGoalReached(ACharacter* Character);

	/**
	 * @brief 登攀中のタグ付き演出を要求する。
	 * @param Character 演出エリアに入った登攀キャラクター。
	 * @param Tag 演出の識別タグ。
	 */
	void NotifyNarrativeTrigger(ACharacter* Character, FName Tag);

	/**
	 * @brief 判定領域が通知を送れるキャラクターか調べる。
	 * @param Character 判定領域内のキャラクター。
	 * @return 登攀中で現在操作されているキャラクターなら true。
	 */
	bool CanAcceptTrigger(const ACharacter* Character) const;

	/// @brief 登攀中と復帰中は開始時刻との差、それ以外は確定値を返す。
	/** @return 登攀開始からの経過秒数。クリア後は確定した値。 */
	UFUNCTION(BlueprintPure, Category = "Climb|Progress")
	float GetElapsedClimbSeconds() const;

	// 2026.12.10 李奕勋 start
	/// @brief ステージ編集画面から音響設定を参照する。
	/** @return このゲームモードに割り当てられた音響設定。 */
	ULeeStageAudioConfig* GetStageAudioConfig() const { return StageAudioConfig.Get(); }

	/// @brief ステージ編集画面から台詞テーブルを参照する。
	/** @return このゲームモードに割り当てられた台詞テーブル。 */
	UDataTable* GetNarrativeTable() const { return NarrativeTable.Get(); }
	// 2026.12.10 李奕勋 end

	/** @brief 領域通知の受付と計時を制御する進行状態。 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Climb|Progress", Transient)
	ELeeMatchPhase MatchPhase = ELeeMatchPhase::WaitingToStart;

	/** @brief 次の復帰先となるチェックポイント。 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Climb|Progress", Transient)
	TObjectPtr<ALeeClimbCheckpoint> CurrentCheckpoint;

	/** @brief 下位に戻った後も保持する最高到達順。 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Climb|Progress", Transient)
	int32 HighestCheckpointOrder = INDEX_NONE;

	/** @brief 復帰処理で記録した累計落下回数。 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Climb|Progress", Transient)
	int32 TotalFallCount = 0;

	// 2026.12.14 李奕勋 start
	/** @brief 物理落下のうち、大落下だけを集計する。 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Climb|Progress")
	int32 HardFallCount = 0;

	/** @brief 旧ステージの復帰規則を維持するため、新ステージのみ有効にする。 */
	UPROPERTY(EditDefaultsOnly, Category="Climb|Progress")
	bool bPhysicalTowerFalls = false;
	// 2026.12.14 李奕勋 end

	/** @brief 直近の復帰で実際に選ばれた地点の種別。 */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Climb|Progress", Transient)
	ELeeRespawnOutcome LastRespawnOutcome = ELeeRespawnOutcome::None;

protected:
	/**
	 * @brief ローカルプレイヤーの操作開始に合わせて初回開始と再開を振り分ける。
	 * @param NewPlayer 再開したプレイヤーのコントローラー。
	 * @param StartRotation 再開時に使用する向き。
	 */
	virtual void FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation) override;
	/**
	 * @brief 復帰予約と計時更新を止め、画面上のウィジェットを取り除く。
	 * @param EndPlayReason プレイが終了した理由。
	 */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	// 2026.12.16 Tanimura start------------------------------------------------
	// 2P 以降のコントローラには別キャラをスポーンさせない
	/**
	 * @brief 追加のローカルプレイヤーによるポーンの重複生成を防ぐ。
	 * @param InController ポーンの生成を要求したコントローラー。
	 * @return 追加プレイヤーは nullptr、それ以外は親の選択結果。
	 */
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	// 2026.12.16 Tanimura end--------------------------------------------------

	/** @brief ステージの楽曲と音量調整の設定。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Climb|Audio")
	TObjectPtr<ULeeStageAudioConfig> StageAudioConfig;

	/** @brief イベントから再生する台詞を選ぶためのデータテーブル。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Climb|Narrative")
	TObjectPtr<UDataTable> NarrativeTable;

	/** @brief 専用の台詞を要求する累計落下回数の一覧。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Climb|Narrative")
	TArray<int32> FallCountMilestones = {3, 5, 10};

	/** @brief 通常ステージで大落下を通知する落差のしきい値（cm）。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Climb|Narrative", meta = (ClampMin = "0.0", Units = "cm"))
	float HardFallNotifyDistanceCm = 350.0f;

	/** @brief 登攀時の時間と字幕を表示する画面クラス。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Climb|UI")
	TSubclassOf<ULeeMainHUDWidget> MainHUDClass;

	/** @brief クリア時に生成する結果画面のクラス。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Climb|UI")
	TSubclassOf<ULeeResultWidget> ResultWidgetClass;

	// 2026.12.19 李奕勋 start
	/** @brief クリア後の移動先。未指定の場合は従来の画面を現在のレベルで表示する。 */
	UPROPERTY(EditDefaultsOnly, Category = "Climb|UI")
	TSoftObjectPtr<UWorld> ResultLevelAsset{FSoftObjectPath(TEXT("/Game/Maps/LV_Result.LV_Result"))};
	// 2026.12.19 李奕勋 end

private:
	/** @brief 重なり通知から次フレームへ持ち越す復帰要求。 */
	struct FPendingRespawn
	{
		/** @brief 要求を発行した時点の操作キャラクター。 */
		TWeakObjectPtr<ACharacter> Character;
		/** @brief 優先的に試す下位の復帰地点。 */
		TWeakObjectPtr<ALeeClimbCheckpoint> OverrideTarget;
		/** @brief 落下領域から受け取った演出用のタグ。 */
		FName FallTag;
		/** @brief 同じフレームでの復帰実行を防ぐ要求時の番号。 */
		uint64 RequestFrame = 0;
	};

	/**
	 * @brief 計時、画面表示、台詞と楽曲を開始し、開始位置の領域を再評価する。
	 * @param PlayerController 登攀を操作するプレイヤーのコントローラー。
	 */
	void StartClimb(APlayerController& PlayerController);
	/**
	 * @brief 以前の移動監視を解除し、操作対象と落下開始高度を更新する。
	 * @param Character 判定対象の登攀キャラクター。
	 */
	void ObserveCharacter(ACharacter* Character);
	/** @brief 計測した経過秒数を登攀画面に送る。 */
	void RefreshMainHUDTime();
	/** @brief 指定地点、現在地、開始地点の順に復帰を試し、成功した地点で進行を確定する。 */
	void ProcessPendingRespawn();
	/**
	 * @brief 新しいポーンへの操作移行に成功してから以前のキャラクターを破棄する。
	 * @param PlayerController 登攀を操作するプレイヤーのコントローラー。
	 * @param PreviousCharacter 復帰前の操作キャラクター。
	 * @param Transform アクタに適用するワールド変換。
	 * @return 操作を引き継いだキャラクター。失敗時は nullptr。
	 */
	ACharacter* TryRespawnAt(APlayerController& PlayerController, ACharacter& PreviousCharacter, const FTransform& Transform);
	/**
	 * @brief 指定された曲へステージ設定の時間で切り替える。
	 * @param Sound 再生対象の音源。
	 */
	void PlayBgm(USoundBase* Sound);
	/**
	 * @brief 地点の前後関係と落下回数を演出の選択条件にまとめる。
	 * @param TriggerType 今回発生した演出イベント。
	 * @param TargetId 演出対象の地点またはタグ。
	 * @param PreviousOrder 進行更新前のチェックポイント順。
	 */
	void TriggerNarrative(ELeeNarrativeTriggerType TriggerType, FName TargetId = NAME_None, int32 PreviousOrder = INDEX_NONE);

	/**
	 * @brief 落下開始と終了を検出し、ステージの規則に応じて着地を処理する。
	 * @param Character 判定対象の登攀キャラクター。
	 * @param PreviousMovementMode 変更前の移動モード。
	 * @param PreviousCustomMode 変更前のカスタム移動モード番号。
	 */
	UFUNCTION()
	void OnCharacterMovementModeChanged(ACharacter* Character, EMovementMode PreviousMovementMode, uint8 PreviousCustomMode);

	/** @brief 楽曲の切替と台詞中の減衰を担うコンポーネント。 */
	UPROPERTY(VisibleAnywhere, Category = "Climb|Audio")
	TObjectPtr<ULeeBgmComponent> BgmComponent;

	/** @brief 台詞の選択、再生、字幕送りを担うコンポーネント。 */
	UPROPERTY(VisibleAnywhere, Category = "Climb|Narrative")
	TObjectPtr<ULeeNarrativeComponent> NarrativeComponent;

	/** @brief 経過時間と字幕の表示先。 */
	UPROPERTY(Transient)
	TObjectPtr<ULeeMainHUDWidget> MainHUD;

	/** @brief クリア時に生成された結果画面。 */
	UPROPERTY(Transient)
	TObjectPtr<ULeeResultWidget> ResultWidget;

	/** @brief 登攀を操作しているローカルコントローラー。 */
	TWeakObjectPtr<APlayerController> ActiveController;
	/** @brief 移動状態の変化を監視しているキャラクター。 */
	TWeakObjectPtr<ACharacter> ActiveCharacter;
	/** @brief 初回到達の判定と着地先の検索に使う訪問履歴。 */
	TSet<TWeakObjectPtr<ALeeClimbCheckpoint>> VisitedCheckpoints;
	/** @brief 次回の復帰処理で消費する要求。 */
	FPendingRespawn PendingRespawn;
	/** @brief 復帰処理を次のフレームへ送るタイマー。 */
	FTimerHandle RespawnTimer;
	/** @brief 経過時間の表示更新を駆動するタイマー。 */
	FTimerHandle HUDTimer;
	// 2026.12.19 李奕勋 start
	/** @brief クリア台詞の終了を待つ間だけ使用するタイマー。 */
	FTimerHandle ResultTimer;
	/** @brief クリア台詞が終わるか制限時間を過ぎたら確定値を渡して移動する。 */
	void OpenResultWhenReady();
	// 2026.12.19 李奕勋 end
	/** @brief 落下開始時のワールド Z 座標（cm）。落下していない時は未設定。 */
	TOptional<double> ActiveFallStartZ;
	// 2026.12.14 李奕勋 start
	/**
	 * @brief 着地高度に対応する訪問済みの地点へ進行を戻し、落差に応じた演出を選ぶ。
	 * @param Character 判定対象の登攀キャラクター。
	 * @param Distance 落下開始位置からの落差（cm）。
	 */
	void ResolveTowerLanding(ACharacter& Character, double Distance);
	// 2026.12.14 李奕勋 end
	/** @brief 計時を開始したワールド時刻（秒）。 */
	double ClimbStartTime = 0.0;
	/** @brief クリアした瞬間に確定した所要秒数。 */
	float ClearedTime = 0.0f;
};
// 2026.12.18 李奕勋 end
