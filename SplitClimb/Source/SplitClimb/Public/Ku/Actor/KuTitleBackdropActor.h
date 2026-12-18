// 2026.12.18 Ku start
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KuTitleBackdropActor.generated.h"

class ACameraActor;
class UMaterialInterface;
class UStaticMeshComponent;

/** @brief タイトル画面の固定カメラに対して背景画像プレートを自動整列するアクタ。 */
UCLASS(Blueprintable)
class SPLITCLIMB_API AKuTitleBackdropActor : public AActor
{
	GENERATED_BODY()

public:
	/** @brief 背景プレート用のコンポーネントと初期値を構成する。 */
	AKuTitleBackdropActor();

	/** @brief 指定カメラの視野角と距離から背景プレートの位置・向き・拡縮を合わせる。 */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Title|Backdrop")
	void AlignToTargetCamera();

	/** @brief 背景プレートを描画する静的メッシュコンポーネントを返す。 */
	UStaticMeshComponent* GetBackdropMeshComponent() const { return BackdropMesh; }

protected:
	/** @brief エディタ配置やパラメータ変更時に背景プレートをカメラへ自動整列する。 */
	virtual void OnConstruction(const FTransform& Transform) override;

	/** @brief ゲーム開始時に対象カメラへ背景プレートを再整列する。 */
	virtual void BeginPlay() override;

	/** @brief アタッチ用のルートシーンコンポーネント。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Title|Backdrop")
	TObjectPtr<USceneComponent> SceneRoot;

	/** @brief 背景画像マテリアルを貼り付ける平面メッシュ。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Title|Backdrop")
	TObjectPtr<UStaticMeshComponent> BackdropMesh;

	/** @brief 整列基準となる固定カメラ。未指定時はタグでレベル内を検索する。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title|Backdrop")
	TObjectPtr<ACameraActor> TargetCamera;

	/** @brief TargetCamera 未指定時に検索するカメラアクタのタグ。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title|Backdrop")
	FName CameraTag = TEXT("TitleCamera");

	/** @brief カメラから背景プレートまでの距離（cm）。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title|Backdrop", meta = (ClampMin = "100.0"))
	float DistanceFromCamera = 2000.0f;

	/** @brief カメラ側でアスペクト比固定が無効な場合に使用する縦横比。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title|Backdrop", meta = (ClampMin = "0.5"))
	float FallbackAspectRatio = 16.0f / 9.0f;

	/** @brief 画面端の隙間を防ぐための拡縮余裕倍率。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title|Backdrop", meta = (ClampMin = "1.0", ClampMax = "1.5"))
	float OverscanScale = 1.02f;

	/** @brief 構築時および開始時に自動整列を実行するかどうか。 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title|Backdrop")
	bool bAutoAlignToCamera = true;

private:
	/** @brief 参照先またはタグ一致するタイトル用カメラを解決する。 */
	ACameraActor* ResolveTargetCamera() const;
};
// 2026.12.18 Ku end
