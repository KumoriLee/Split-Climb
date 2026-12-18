// 2026.12.18 李奕勋 start
#pragma once

#include "CoreMinimal.h"

class AActor;
class ULevel;

// 2026.12.17 Lee start
/** @brief 垂直ルートの固定岩、崩落岩、回転輪の配置データ。 */
namespace LeeTowerHolds
{
	/** @brief 配置できる固定岩、時間制限付きの岩、回転輪の区分。 */
	enum class EKind : uint8 { Fixed, Timed, Wheel };

	/** @brief 配置と既存アクタの編集で共有する値と入力制約。 */
	struct FSettings
	{
		/** @brief 使用する設定項目を決めるホールドの種類。 */
		EKind Kind = EKind::Fixed;
		/** @brief 岩の正面の幅と高さ（cm）。 */
		FVector2D Size{50, 45};
		/** @brief 片手で掴んでから崩落までの秒数。 */
		float Lifetime = 2.5f;
		/** @brief 両手で掴んだ時の損傷速度の倍率。 */
		float DualMultiplier = 1.6f;
		/** @brief 崩落から掴める状態へ戻るまでの秒数。 */
		float RespawnDelay = 5.f;
		/** @brief 輪の中心からグリップまでの半径（cm）。 */
		float Radius = 145.f;
		/** @brief 方向を除いた回転速度（度/秒）。 */
		float Speed = 30.f;
		/** @brief 配置時の初期回転角（度）。 */
		float Angle = 0.f;
		/** @brief 円周上のグリップ数。 */
		int32 Count = 4;
		/** @brief プレイヤーから見て時計回りにするか。 */
		bool bClockwise = true;
		/** @brief 回転中もグリップを直立させるか。 */
		bool bUpright = true;

		/// @return 回転方向を含む角速度（度/秒）。
		/** @brief プレイヤー側からの時計回りを正のロールとする。 */
		float SignedSpeed() const { return bClockwise ? Speed : -Speed; }
		/**
		 * @brief 種類に応じて寸法、時間、回転速度と個数の範囲を検証する。
		 * @return 配置や更新に使える設定なら true。
		 */
		bool IsValidInput() const;
		/** @brief 読み込み後に外部から値が変わっていないか全項目で比較する。 */
		bool operator==(const FSettings&) const = default;
	};

	/** @brief 配置時だけ参照する外見と所属。既存アクタの編集には用いない。 */
	struct FPreset
	{
		/** @brief プリセットの表示名。 */
		const TCHAR* Label;
		/** @brief 新規配置の初期値。 */
		FSettings Settings;
		/** @brief 固定岩が所属するブロックの識別名。 */
		const TCHAR* Block = nullptr;
		/** @brief 固定岩に適用するマテリアル名。 */
		const TCHAR* Material = nullptr;
		/** @brief 橋用の配置を使用するか。 */
		bool bBridge = false;
		/** @brief リング部品を追加するか。 */
		bool bRing = false;
		/** @brief 新しい固定岩ブロックの基準となるワールド X 座標（cm）。 */
		double PlaneX = 0;
	};

	/**
	 * @brief 対象の種類に対応する標準設定を選ぶ。
	 * @param Kind 操作対象のホールド種別。
	 * @return 指定種類のプリセットを参照する配列ビュー。
	 */
	TConstArrayView<FPreset> Presets(EKind Kind);
	/**
	 * @brief 固定型はホールド判定、動的な型はクラスで照合する。
	 * @param Actor 編集対象のアクタ。
	 * @param Kind 操作対象のホールド種別。
	 * @return 対象が指定した種類なら true。
	 */
	bool Matches(AActor* Actor, EKind Kind);
	/**
	 * @brief 指定種類の動的ホールドから編集可能な値を読み出す。
	 * @param Actor 編集対象のアクタ。
	 * @param Out 読み出す種類を指定し、取得した値を受け取る設定。
	 * @return 必要なプロパティを取得できれば true。
	 */
	bool Read(AActor* Actor, FSettings& Out);
	/**
	 * @brief 編集権と入力値を検証して既存の動的ホールドを更新する。
	 * @param Actor 編集対象のアクタ。
	 * @param Settings 適用するホールドのパラメータ。
	 * @param Error 失敗時に呼び出し元へ返す理由。
	 * @return 変更を反映できれば true。
	 */
	bool Update(AActor& Actor, const FSettings& Settings, FString& Error);
	/**
	 * @brief 必要な素材を先に確認し、ホールドと付属物を一つの操作として配置する。
	 * @param Level 操作対象のレベル。
	 * @param Preset 配置時の外観と所属を決めるプリセット。
	 * @param Settings 適用するホールドのパラメータ。
	 * @param PlanePoint 配置基準となる平面上のワールド座標。
	 * @param FixedClass 固定型を配置する場合のホールドクラス。
	 * @param Error 失敗時に呼び出し元へ返す理由。
	 * @return 配置したホールド。途中で失敗した場合は nullptr。
	 */
	AActor* Place(ULevel& Level, const FPreset& Preset, const FSettings& Settings,
		FVector PlanePoint, UClass* FixedClass, FString& Error);
}
// 2026.12.17 Lee end
// 2026.12.18 李奕勋 end
