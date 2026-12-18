// 2026.12.18 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "LeeTowerStage.generated.h"

// 2026.12.15 李奕勋 start
class USoundBase;

/** @brief 足場の当たり判定と独立した左右の折り戸。 */
struct FLeeLedgeShutters
{
	/**
	 * @brief 足場の子から折り戸を集め、収納先と並び順を決める。
	 * @param InDeck 折り戸を取り付けた足場。
	 */
	explicit FLeeLedgeShutters(AActor* InDeck);
	/**
	 * @brief 足元の高さと着地に合わせて折り戸の開閉と衝撃を更新する。
	 * @param bOpen 折り戸を開く場合は true。
	 * @param bLanded このフレームに足場へ着地したか。
	 * @param DeltaSeconds 前回の更新からの経過秒数。
	 * @param Sound 折り戸の衝撃音。
	 * @param FootPosition キャラクターの足元のワールド座標。
	 */
	void Update(bool bOpen, bool bLanded, float DeltaSeconds, USoundBase* Sound, const FVector& FootPosition);

	/** @brief 折り戸の位置と接地判定の基準となる足場。 */
	TWeakObjectPtr<AActor> Deck;
	/** @brief ワールド Y 座標順に並べた折り戸の部品。 */
	TArray<TWeakObjectPtr<AActor>> Panels;
	/** @brief 左の支柱側へ収納するパネル数。 */
	int32 LeftPanelCount = 0;
	/** @brief 開き具合。未初期化は負値、全閉は 0、全開は 1。 */
	float Progress = -1.f;
	/** @brief 閉じた直後の跳ね返りの残り秒数。 */
	float ImpactTime = 0.f;
};
// 2026.12.15 李奕勋 end

/** @brief 縦長ステージ専用の追従カメラと下から通り抜けられる足場。 */
UCLASS()
class SPLITCLIMB_API ALeeTowerStage : public ACameraActor
{
	GENERATED_BODY()

public:
	/** @brief 縦スクロール用カメラと毎フレームの追従処理を用意する。 */
	ALeeTowerStage();
	/**
	 * @brief 足元と接地先から折り戸を動かし、カメラの横移動を範囲内に収める。
	 * @param DeltaSeconds 前回の更新からの経過秒数。
	 */
	virtual void Tick(float DeltaSeconds) override;
	/** @brief ステージ上の足場を登録し、吊り橋の表示設定を適用する。 */
	virtual void BeginPlay() override;

	/** @brief ステージの吊り橋を表示するか。 */
	UPROPERTY(EditAnywhere, Category="Tower")
	bool bShowSwingBridge = true;
	/** @brief カメラをワールド X 軸の負方向へ離す距離（cm）。 */
	UPROPERTY(EditAnywhere, Category="Tower")
	float CameraDistance = 900.f;

private:
	// 2026.12.15 李奕勋 start
	// TArray<TWeakObjectPtr<AActor>> Ledges;
	/** @brief 足場ごとの折り戸の開閉状態。 */
	TArray<FLeeLedgeShutters> Ledges;
	/** @brief 着地した瞬間を識別するための前フレームの床。 */
	TWeakObjectPtr<AActor> PreviousFloor;

	/** @brief 近くで折り戸が閉じた時の効果音。 */
	UPROPERTY(EditInstanceOnly, Category="Tower")
	TObjectPtr<USoundBase> ShutterSound;
	// 2026.12.15 李奕勋 end
};
// 2026.12.18 李奕勋 end
