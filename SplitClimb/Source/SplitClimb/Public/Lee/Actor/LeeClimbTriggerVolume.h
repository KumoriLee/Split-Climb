// 2026.12.18 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "LeeClimbTriggerVolume.generated.h"

class ACharacter;
class ALeeClimbGameMode;
class UBoxComponent;
class UPrimitiveComponent;

/** @brief プレイヤーのカプセルが領域に滞在している間だけ判定を行う基底クラス。 */
UCLASS(Abstract)
class SPLITCLIMB_API ALeeClimbTriggerVolume : public AActor
{
	GENERATED_BODY()

public:
	/** @brief ポーンのカプセルを検出するトリガーを初期化する。 */
	ALeeClimbTriggerVolume();

	/**
	 * @brief 操作開始時にキャラクターと各領域の重なりを確認する。
	 * @param Character 操作を開始したキャラクター。
	 * @param SuppressedTrigger 今回の滞在で通知を省略する復帰先。
	 */
	static void RefreshForCharacter(ACharacter* Character, const ALeeClimbTriggerVolume* SuppressedTrigger = nullptr);

	/**
	 * @brief 指定したキャラクターのカプセルと判定箱の重なりを調べる。
	 * @param Character 検査対象のキャラクター。
	 * @return カプセルが判定箱の内側と重なっていれば true。
	 */
	bool IsCharacterInTrigger(const ACharacter* Character) const;

protected:
	/**
	 * @brief ポーンのカプセルを検出するトリガーを初期化する。
	 * @param BoxName 判定箱のサブオブジェクト名。
	 * @param DebugColor デバッグ描画色。透明なら非表示。
	 */
	ALeeClimbTriggerVolume(FName BoxName, FColor DebugColor = FColor::Transparent);
	/** @brief 権限を持つ側で領域内のキャラクターを監視し始める。 */
	virtual void BeginPlay() override;
	/**
	 * @brief 滞在中のキャラクターから移動状態の監視を解除する。
	 * @param EndPlayReason プレイが終了した理由。
	 */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	/**
	 * @brief 滞在中の再判定とデバッグ描画を必要に応じて行う。
	 * @param DeltaSeconds 前回の更新からの経過秒数。
	 */
	virtual void Tick(float DeltaSeconds) override;

	/**
	 * @brief 派生クラスが追加の発動条件を指定するための判定口。
	 * @param Character 判定対象の登攀キャラクター。
	 * @return 基底実装では常に true。
	 */
	virtual bool MeetsActivationCondition(const ACharacter& Character) const;
	/**
	 * @brief 移動モードが変わらない間も再判定するか調べる。
	 * @return 基底実装では false。
	 */
	virtual bool PollsMovementWhileOccupied() const;
	/**
	 * @brief 派生クラスで領域ごとの発動処理を定義する。
	 * @param Character 判定対象の登攀キャラクター。
	 * @param GameMode 進行を管理するゲームモード。
	 */
	virtual void Activate(ACharacter& Character, ALeeClimbGameMode& GameMode);
	/** @brief 判定箱以外の補助表示を派生クラスで追加する。 */
	virtual void DrawExtraDebug() const;

	/** @brief ポーンとの重なりを検出する判定箱。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Trigger")
	TObjectPtr<UBoxComponent> TriggerVolume;

private:
	/**
	 * @brief カプセルの進入だけを監視開始の対象にする。
	 * @param Component 重なりを検出した判定箱。
	 * @param OtherActor 判定箱と重なった相手。
	 * @param OtherComponent 相手側の衝突判定部品。
	 * @param OtherBodyIndex 相手側の物理ボディの添字。
	 * @param bFromSweep 移動時のスイープによって開始した重なりか。
	 * @param SweepResult スイープで得た接触情報。
	 */
	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* Component, AActor* OtherActor, UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/**
	 * @brief カプセルが退出したら発動履歴と移動監視を解除する。
	 * @param Component 重なりを検出した判定箱。
	 * @param OtherActor 判定箱と重なった相手。
	 * @param OtherComponent 相手側の衝突判定部品。
	 * @param OtherBodyIndex 相手側の物理ボディの添字。
	 */
	UFUNCTION()
	void HandleEndOverlap(UPrimitiveComponent* Component, AActor* OtherActor, UPrimitiveComponent* OtherComponent,
		int32 OtherBodyIndex);

	/**
	 * @brief 着地などで移動モードが変わった時に発動条件を再判定する。
	 * @param Character 判定対象の登攀キャラクター。
	 * @param PreviousMode 変更前の移動モード。
	 * @param PreviousCustomMode 変更前のカスタム移動モード番号。
	 */
	UFUNCTION()
	void HandleMovementModeChanged(ACharacter* Character, EMovementMode PreviousMode, uint8 PreviousCustomMode);

	/**
	 * @brief 滞在中の発動済みフラグを維持しながら移動監視を登録する。
	 * @param Character 判定対象の登攀キャラクター。
	 * @param bSuppressActivation 今回の滞在を発動済みとして扱うか。
	 */
	void ObserveCharacter(ACharacter* Character, bool bSuppressActivation = false);
	/**
	 * @brief 操作権と発動条件を確認し、同じ滞在中は一度だけ通知する。
	 * @param Character 判定対象の登攀キャラクター。
	 */
	void EvaluateCharacter(ACharacter* Character);
	/** @brief 再判定待ちの滞在者とデバッグ描画の有無から更新の要否を決める。 */
	void UpdateTickEnabled();
	/**
	 * @brief 現在のワールドで判定領域を可視化できるか調べる。
	 * @return 描画対応ビルドの PIE で表示色が有効なら true。
	 */
	bool DrawsDebugInThisWorld() const;

	/** @brief 領域内のキャラクターと今回の滞在で発動済みかどうかの対応。 */
	TMap<TWeakObjectPtr<ACharacter>, bool> Occupants;
	/** @brief PIE での判定箱の色。透明なら描画しない。 */
	FColor DebugColor = FColor::Transparent;
};
// 2026.12.18 李奕勋 end
