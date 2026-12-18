// 2026.12.18 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "Delegates/Delegate.h"
#include "UObject/SoftObjectPath.h"

class AActor;
class AStaticMeshActor;
class UWorld;

/**
 * @brief 配置静的メッシュの 4 分類（平台 / 岩壁 / 抓点 / 装飾）と
 *        プレイヤー（Pawn）衝突関係を一元管理するエディタ専用ユーティリティ。
 */
namespace LeeMeshKind
{
	/** @brief 配置メッシュの分類。 */
	enum class EKind : uint8
	{
		Platform = 0, //!< 平台（プレイヤーが立てる足場）
		Wall = 1,     //!< 岩壁（主攀爬壁・側面岩体）
		Hold = 2,     //!< 抓点（支点外観の小岩塊メッシュ。実際の掴み判定は BP_ClimbHold 烘焙面が担当）
		Decoration = 3, //!< 装飾（既定で衝突なし・抓点貼附および烘焙不可）
		None = 4      //!< 未分類
	};

	/** @brief プレイヤー（Pawn チャンネル）との衝突関係。 */
	enum class EPawnCollision : uint8
	{
		Block = 0,       //!< 阻挡（Pawn=Block）
		Ignore = 1,      //!< 穿透（Pawn=Ignore、他チャンネルは維持し抓点ツールからの拾取が可能）
		NoCollision = 2, //!< 無衝突（コンポーネント・アクタともに衝突無効）
		Other = 3        //!< その他（Overlap 等、詳細パネルでの個別設定）
	};

	/** @brief アクタ選択集合の分類・衝突集計結果（パネル表示用）。 */
	struct FSelectionSummary
	{
		int32 TotalManaged = 0;        //!< 管理対象の静的メッシュアクタ数
		int32 SkippedNonManaged = 0;   //!< スキップされた非対象アクタ数（BP_ClimbHold 等）
		/** @brief 分類と衝突応答は別々に集計するため、各配列の合計はそれぞれ管理対象数に対応する。 */
		int32 KindCounts[5] = { 0, 0, 0, 0, 0 };    //!< EKind 順の件数
		int32 CollisionCounts[4] = { 0, 0, 0, 0 };  //!< EPawnCollision 順の件数
		bool bHasNonDecorNoCollision = false;       //!< 装飾以外で「無衝突」のアクタが含まれるか
	};

	/** @brief 分類タグの接頭辞（例: SplitClimbKind=Wall）。 */
	extern const FString KindTagPrefix;

	/**
	 * @brief 分類列挙を INI・タグ保存用の英語トークンへ変換する。
	 * @param Kind 対象の分類
	 * @return トークン文字列（None の場合は "None"）
	 */
	const TCHAR* KindToToken(EKind Kind);

	/**
	 * @brief 英語トークンから分類列挙を解析する。
	 * @param Token 解析対象の文字列
	 * @param OutKind 解析結果の出力先
	 * @return 有効な分類（Platform / Wall / Hold / Decoration）であれば true
	 */
	bool TryParseKindToken(const FString& Token, EKind& OutKind);

	/**
	 * @brief 分類のパネル表示名を返す。
	 * @param Kind 対象の分類
	 * @return 表示名テキスト
	 */
	FText GetKindDisplayName(EKind Kind);

	/**
	 * @brief プレイヤー衝突モードのパネル表示名を返す。
	 * @param Mode 対象の衝突モード
	 * @return 表示名テキスト
	 */
	FText GetPawnCollisionDisplayName(EPawnCollision Mode);

	/**
	 * @brief 指定アクタが本システムの管理対象（通常の AStaticMeshActor）か判定する。
	 *        BP_ClimbHold・抓握区块マーカー・プレビュー用一時アクタは除外する。
	 * @param Actor 判定対象アクタ
	 * @return 管理対象であれば true
	 */
	bool IsManagedActor(const AActor* Actor);

	/**
	 * @brief アクタに付与された分類タグを読み取る。
	 *        明示タグが無い旧装飾アクタ（SplitClimbDecoration 保持）は Decoration とみなす。
	 * @param Actor 読み取り対象アクタ
	 * @return 現在の分類（未設定時は EKind::None）
	 */
	EKind GetKind(const AActor* Actor);

	/**
	 * @brief アクタが明示的な SplitClimbKind=... タグを持っているか判定する。
	 * @param Actor 判定対象アクタ
	 * @return 明示タグが存在すれば true
	 */
	bool HasExplicitKindTag(const AActor* Actor);

	/**
	 * @brief 静的メッシュアクタの実際のコンポーネント衝突状態から対プレイヤー衝突関係を導出する。
	 * @param Actor 読み取り対象の静的メッシュアクタ
	 * @return 実際の衝突モード
	 */
	EPawnCollision GetPawnCollision(const AStaticMeshActor* Actor);

	/**
	 * @brief 各分類の既定プレイヤー衝突モードを返す。
	 * @param Kind 対象の分類
	 * @return 既定の衝突モード（装飾のみ NoCollision、他は Block）
	 */
	EPawnCollision GetDefaultCollision(EKind Kind);

	/**
	 * @brief 静的メッシュアクタへ分類タグを設定し、必要に応じて分類既定の衝突設定を適用する。
	 *        Decoration の付け外しに応じて SplitClimbDecoration タグも同期する。
	 * @param Actor 対象の静的メッシュアクタ
	 * @param Kind 設定する分類
	 * @param bApplyDefaultCollision true のとき分類既定の衝突設定も同時に書き込む
	 */
	void SetKind(AStaticMeshActor& Actor, EKind Kind, bool bApplyDefaultCollision);

	/**
	 * @brief 静的メッシュアクタへ指定の対プレイヤー衝突関係を適用する（Undo 対応）。
	 * @param Actor 対象の静的メッシュアクタ
	 * @param Mode 適用する衝突モード（Block / Ignore / NoCollision）
	 */
	void ApplyPawnCollision(AStaticMeshActor& Actor, EPawnCollision Mode);

	/**
	 * @brief 分類に応じた既定の衝突関係および乗り上がり設定（CanCharacterStepUpOn）を適用する。
	 * @param Actor 対象の静的メッシュアクタ
	 * @param Kind 基準とする分類
	 */
	void ApplyDefaultCollisionForKind(AStaticMeshActor& Actor, EKind Kind);

	/**
	 * @brief プロジェクト共有の分類マッピング設定ファイル（Config/DefaultSplitClimbMapEditor.ini）の絶対パスを返す。
	 * @return 設定ファイルパス
	 */
	FString GetConfigFilePath();

	/**
	 * @brief メッシュのソフト参照パスを正規化する（パッケージ名のみの場合も ObjectPath 形式へ揃える）。
	 * @param MeshPath 入力ソフト参照パス
	 * @return 正規化済みのソフト参照パス
	 */
	FSoftObjectPath NormalizeMeshPath(const FSoftObjectPath& MeshPath);

	/**
	 * @brief 指定メッシュパスが明示的にマッピング登録されているか調べる。
	 * @param MeshPath 検索するメッシュパス
	 * @param OutKind 登録されている場合の分類出力先（省略可）
	 * @return 明示登録されていれば true
	 */
	bool HasExplicitMeshKind(const FSoftObjectPath& MeshPath, EKind* OutKind = nullptr);

	/**
	 * @brief メッシュパスに対応する分類を返す（未登録メッシュは GetDefaultKind() にフォールバックする）。
	 * @param MeshPath 対象のメッシュパス
	 * @return 対応する分類
	 */
	EKind GetMeshKind(const FSoftObjectPath& MeshPath);

	/**
	 * @brief メッシュパスの分類マッピングを更新して INI へ保存し、変更通知を発火する。
	 * @param MeshPath 対象のメッシュパス
	 * @param Kind 設定する分類（Platform / Wall / Hold / Decoration）
	 * @return 保存まで成功したら true
	 */
	bool SetMeshKind(const FSoftObjectPath& MeshPath, EKind Kind);

	/**
	 * @brief マッピング未登録メッシュに適用される既定分類を返す。
	 * @return 既定分類（初期値は Wall）
	 */
	EKind GetDefaultKind();

	/**
	 * @brief マッピング未登録メッシュの既定分類を更新して INI へ保存し、変更通知を発火する。
	 * @param Kind 新しい既定分類
	 * @return 保存まで成功したら true
	 */
	bool SetDefaultKind(EKind Kind);

	/**
	 * @brief 指定分類にマッピングされている全メッシュパスを登録順で返す（Place Actors 登録用）。
	 * @param Kind 取得したい分類
	 * @return メッシュパスの配列
	 */
	TArray<FSoftObjectPath> GetMeshesOfKind(EKind Kind);

	/**
	 * @brief メッシュ分類マッピングまたは既定分類が変更されたときに発火するデリゲートを返す。
	 * @return マルチキャストデリゲート参照
	 */
	FSimpleMulticastDelegate& OnMappingChanged();

	/**
	 * @brief ビューポートへ新規ドロップされたアクタ群へ自動分類タグと既定衝突を付与する。
	 * @param Actors OnNewActorsDropped から渡された新規アクタ配列
	 */
	void ClassifyDroppedActors(const TArray<AActor*>& Actors);

	/**
	 * @brief 現在選択中のアクタ群の分類・プレイヤー衝突状況を集計する。
	 * @return 集計結果構造体
	 */
	FSelectionSummary SummarizeSelection();

	/**
	 * @brief 現在選択中の管理対象アクタ群へ一括（1 件選択時は個別）で分類を設定する。
	 * @param Kind 設定する分類
	 * @param bApplyDefaultCollision 分類既定の衝突も同時に適用するか
	 * @return パネル表示用の結果メッセージ
	 */
	FString SetKindOnSelection(EKind Kind, bool bApplyDefaultCollision);

	/**
	 * @brief 現在選択中の管理対象アクタ群へ一括（1 件選択時は個別）でプレイヤー衝突を設定する。
	 * @param Mode 適用するプレイヤー衝突モード
	 * @return パネル表示用の結果メッセージ
	 */
	FString ApplyPawnCollisionOnSelection(EPawnCollision Mode);

	/**
	 * @brief 現在選択中の管理対象アクタ群をそれぞれの分類（未分類時はメッシュマッピング）の既定衝突へ戻す。
	 * @return パネル表示用の結果メッセージ
	 */
	FString RestoreDefaultCollisionOnSelection();

	/**
	 * @brief レベル内の未分類（明示タグ無し）管理対象アクタへマッピングに基づき分類タグのみを補完する。
	 *        既存の衝突設定は一切変更しない。
	 * @param World 対象ワールド
	 * @param OutMessage パネル表示用の結果メッセージ出力先（省略可）
	 * @return タグを付与したアクタ件数
	 */
	int32 TagUnclassifiedInLevel(UWorld* World, FString* OutMessage = nullptr);

	/**
	 * @brief レベル内の指定分類（EKind::None 指定時は未分類）の管理対象アクタをすべて選択する。
	 * @param World 対象ワールド
	 * @param Kind 選択したい分類
	 * @param OutMessage パネル表示用の結果メッセージ出力先（省略可）
	 * @return 選択されたアクタ件数
	 */
	int32 SelectAllOfKind(UWorld* World, EKind Kind, FString* OutMessage = nullptr);
}
// 2026.12.18 李奕勋 end
