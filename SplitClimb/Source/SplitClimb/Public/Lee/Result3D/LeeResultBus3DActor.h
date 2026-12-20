// 2026.12.20 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LeeResultBus3DActor.generated.h"

class UAnimSequence;
class UMaterialInstanceDynamic;
class USceneComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/** @brief 3D バス車内、坐姿アニメーション付き車椅子キャラクター、揺れる吊り革、2D パララックス雪山背景を駆動するリザルト演出アクタ。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API ALeeResultBus3DActor : public AActor
{
	GENERATED_BODY()

public:
	/** @brief 車内モデル・吊り革・キャラクター・窓外パララックス背景のコンポーネント群を構成する。 */
	ALeeResultBus3DActor();

	/** @brief エディタ配置時およびパラメータ調整時にアセット参照と初期姿勢を反映する。 */
	virtual void OnConstruction(const FTransform& Transform) override;

	/** @brief 動的背景マテリアルと 12 秒ループの乗客アニメーションを準備して走行演出を開始する。 */
	virtual void BeginPlay() override;

	/**
	 * @brief 毎フレームの走行振動・吊り革揺れ・窓外パララックス移動を更新する。
	 * @param DeltaSeconds 前フレームからの経過秒数。
	 */
	virtual void Tick(float DeltaSeconds) override;

	/**
	 * @brief 任意の演出時刻へ直接進め、静止画・連番検証でも骨格アニメーション込みで同一姿勢を再現する。
	 * @param InSeconds 開始からの経過秒数。
	 */
	UFUNCTION(BlueprintCallable, Category = "ResultBus3D|Motion")
	void SetSimulationTime(float InSeconds);

	/** @brief 現在の演出経過秒数を返す。 */
	UFUNCTION(BlueprintPure, Category = "ResultBus3D|Motion")
	float GetSimulationTime() const { return SimulationTime; }

	/** @brief 骨格アニメーションが有効かどうかを返す。 */
	UFUNCTION(BlueprintPure, Category = "ResultBus3D|Hero")
	bool IsUsingSkeletalPassengerAnimation() const { return bUsingSkeletalAnim; }

	/** @brief 車内モデルとキャラクターを載せる固定ルート。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ResultBus3D|Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** @brief サスペンションの上下揺れと微細なロール・ピッチを適用する車体ルート。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ResultBus3D|Components")
	TObjectPtr<USceneComponent> BusRigRoot;

	/** @brief バス車体の床・壁・窓枠・天井・手すりメッシュ。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ResultBus3D|Components")
	TObjectPtr<UStaticMeshComponent> BusCabinMesh;

	/** @brief 車椅子固定スペースの床レールと固定具メッシュ。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ResultBus3D|Components")
	TObjectPtr<UStaticMeshComponent> WheelchairDockMesh;

	/** @brief 車椅子キャラクターの基準マウント。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ResultBus3D|Components")
	TObjectPtr<USceneComponent> HeroMount;

	/** @brief 車内に乗車する既存の車椅子外骨格キャラクター（343 骨・12 秒坐姿ループ）。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ResultBus3D|Components")
	TObjectPtr<USkeletalMeshComponent> HeroMesh;

	/** @brief 骨格アニメ未利用時に切り替える静的坐姿メッシュ。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ResultBus3D|Components")
	TObjectPtr<UStaticMeshComponent> SeatedHeroFallbackMesh;

	/** @brief タイトルと同一の雪山背景を平行スクロールさせる窓外遠景ルート。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ResultBus3D|Components")
	TObjectPtr<USceneComponent> BackdropRoot;

	/** @brief 2D スタイル雪山背景のシームレススクロール用メッシュ。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ResultBus3D|Components")
	TObjectPtr<UStaticMeshComponent> MountainBackdropMesh;

	/** @brief 窓すぐ外を高速に流れる 2D スタイルの雪松・ガードレール近景ルート。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ResultBus3D|Components")
	TObjectPtr<USceneComponent> RoadsideRoot;

	/** @brief 乗客の 12 秒ループ骨格アニメーション。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ResultBus3D|Hero")
	TObjectPtr<UAnimSequence> PassengerAnim;

	/** @brief 遠景の雪山背景が横へ流れる速度（UV/秒。12 秒周期で 2.0 進み完全シームレスループ）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ResultBus3D|Motion")
	float MountainScrollSpeed = 2.0f / 12.0f;

	/** @brief 窓外の近景レイヤーが横へ流れる速度（cm/秒。12 秒で 3 タイル完全ループ）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ResultBus3D|Motion")
	float RoadsideScrollSpeedCmPerSec = 225.0f;

	/** @brief バスの主サスペンション上下揺れの振幅（cm）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ResultBus3D|Motion")
	float BobAmplitudeCm = 1.35f;

	/** @brief バスの主サスペンション上下揺れの周波数（Hz。12 秒でちょうど 9 周期）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ResultBus3D|Motion")
	float BobFrequencyHz = 0.75f;

	/** @brief 路面の細かな段差を模す副次振動の振幅（cm）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ResultBus3D|Motion")
	float SecondaryBobAmplitudeCm = 0.48f;

	/** @brief バスの左右微揺れ（Roll）の最大角度（度）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ResultBus3D|Motion")
	float RollAmplitudeDeg = 0.42f;

	/** @brief バスの前後微揺れ（Pitch）の最大角度（度）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ResultBus3D|Motion")
	float PitchAmplitudeDeg = 0.24f;

	/** @brief 天井吊り革の振り子最大角度（度）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ResultBus3D|Motion")
	float StrapSwingAmplitudeDeg = 7.2f;

	/** @brief 遠景雪山へ与える逆向き上下パララックス倍率。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ResultBus3D|Motion")
	float BackdropCounterBobScale = 2.8f;

	/** @brief 遠景雪山マテリアルの明るさ倍率。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ResultBus3D|Visual")
	float BackdropBrightness = 1.05f;

	/** @brief 車椅子キャラクターの車内配置位置（cm）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ResultBus3D|Hero")
	FVector HeroRelativeLocation = FVector(8.0f, -85.0f, 0.01f);

	/** @brief 車椅子キャラクターの車内向き（度）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ResultBus3D|Hero")
	FRotator HeroRelativeRotation = FRotator(0.0f, 18.0f, 0.0f);

	/** @brief 車椅子キャラクターの表示倍率。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ResultBus3D|Hero")
	float HeroScale = 1.0f;

private:
	/** @brief 生成・インポート済みメッシュと乗客アニメーションを各コンポーネントへ割り当てる。 */
	void ApplyDefaultAssets();

	/** @brief 骨格アニメーションまたは静的坐姿フォールバックを有効化する。 */
	void ConfigureHeroAnimation();

	/** @brief 現在の SimulationTime から全要素のトランスフォーム・骨格ポーズ・背景 UV を更新する。 */
	void EvaluateMotion(bool bForceScrubAnim);

	/** @brief 客席メッシュ一覧。 */
	UPROPERTY(VisibleAnywhere, Category = "ResultBus3D|Components")
	TArray<TObjectPtr<UStaticMeshComponent>> SeatMeshes;

	/** @brief 天井からぶら下がる吊り革の回転支点一覧。 */
	UPROPERTY(VisibleAnywhere, Category = "ResultBus3D|Components")
	TArray<TObjectPtr<USceneComponent>> StrapPivots;

	/** @brief 吊り革のメッシュ一覧。 */
	UPROPERTY(VisibleAnywhere, Category = "ResultBus3D|Components")
	TArray<TObjectPtr<UStaticMeshComponent>> StrapMeshes;

	/** @brief 窓外をループ移動する近景タイル一覧。 */
	UPROPERTY(VisibleAnywhere, Category = "ResultBus3D|Components")
	TArray<TObjectPtr<UStaticMeshComponent>> RoadsideTiles;

	/** @brief 雪山背景スクロール制御用の動的マテリアルインスタンス。 */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MountainBackdropMID;

	/** @brief 近景タイルの 1 枚あたり幅（cm）。 */
	float RoadsideTileSpanCm = 900.0f;

	/** @brief 現在の走行演出時刻（秒）。 */
	float SimulationTime = 0.0f;

	/** @brief 骨格アニメーションが正常適用されているか。 */
	bool bUsingSkeletalAnim = false;
};
// 2026.12.20 李奕勋 end
