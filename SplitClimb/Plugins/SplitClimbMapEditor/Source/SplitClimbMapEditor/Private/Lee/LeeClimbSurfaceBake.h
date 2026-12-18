// 2026.12.18 李奕勋 start
#pragma once

#include "CoreMinimal.h"
// 2026.12.05 李奕勋 start
// 移行・再烘焙の集計（LeeMapEditor::FLeeGripPlaneMigrateResult）をこのクラスで返すため
#include "Lee/LeeMapEditorTypes.h"
// 2026.12.05 李奕勋 end
// 2026.12.05 李奕勋 start
// 抓点ブロック ID（FGuid）の保存・読み取りと Optional 戻しに使う
#include "Misc/Guid.h"
//#include "Templates/Optional.h" ← UE 5.9 には存在しないヘッダ。Misc/Optional.h が正式な場所
#include "Misc/Optional.h"
// 2026.12.05 李奕勋 end

class AActor;
// 2026.12.05 李奕勋 start
class UBoxComponent;
class UProceduralMeshComponent;
class UWorld;
// 2026.12.05 李奕勋 end
// 2026.12.05 李奕勋 start
class ATargetPoint;
class ULevel;
// 2026.12.05 李奕勋 end
class UPrimitiveComponent;
class UStaticMeshComponent;

/**
 * @brief 抓点（Hold）の盒体局所空間で岩体メッシュの LOD0 三角形を六面クリップし、
 *        盒体外向き（局所 +Y）の岩面だけを抓点ごとの衝突コンポーネントへ焼き込む静的ユーティリティ。
 *
 *        2026.12.05 から生成面は「抓握平面」へ投影する。レベル内の全抓点が同じ世界 X を共有する
 *        YZ 平面（外向き法線は世界 -X）で、世界 Y/Z は裁切済み三角形の値だけを使う。
 *        - 出力は抓点に Instance Component（RF_Transactional）として追加される非表示の
 *          UProceduralMeshComponent。bUseComplexAsSimpleCollision = true、Query Only、
 *          Climbable（ECC_GameTraceChannel1）のみ Block、他チャンネルはすべて Ignore（Pawn も非阻挡）。
 *        - 頂点は生成面コンポーネントの局所座標で保持する（局所 X は常に 0、Y/Z はコンポーネント原点基準）。
 *          コンポーネントは絶対変換（回転・スケールなし、位置は平面 X と投影範囲の中心）で盒体へ
 *          アタッチするため、岩体や抓点を動かしても平面の世界軸と X は変わらない。
 *          その代わり平面は移動に追従しないので、移動後は再烘焙して位置を揃え直す。
 *        - 投影済みであることを示す PlaneTag と平面の世界 X（PlaneXTagPrefix ＋ 値）を
 *          ComponentTags へ保存し、パッケージと共に永続化する。同じレベルの次の抓点はこの値を使う。
 *        - セクションデータは UPROPERTY で保存され、再読込後は登録時に衝突が再生成される。
 *        - トランザクションは呼び出し側が管理する（このクラス内では開かない）。
 *          変更対象には各所で Modify() を呼び、undo を可能にする。
 *        - 岩面の判定は三角形の「UE 正面向き規約」（頂点順 A,B,C の外向き法線 = (C-A)×(B-A)）に基づき、
 *          変換後の頂点位置から直接外積を計算するため、岩体側の負スケール（鏡像）も自動的に反映される。
 *          投影後の三角形も同じ規約で外向き法線が世界 -X になるよう周回方向を揃える。
 */
class LeeClimbSurfaceBake
{
public:
	/** @brief 焼き込み結果コンポーネントを識別するタグ名（FindSurface の検索キー）。 */
	static const FName SurfaceTag;

	// 2026.12.05 李奕勋 start
	/** @brief 生成面が抓握平面（固定 X への投影済み）であることを示すタグ名。 */
	static const FName PlaneTag;

	/** @brief 平面の世界 X を ComponentTags へ保存するときの接頭辞（"LeeClimbGripPlaneX="）。値は %.17g で書く。 */
	static const FName PlaneXTagPrefix;

	/** @brief 平面 X の比較許容誤差（cm）。 */
	static constexpr double PlaneXTolerance = 1.0e-4;

	// 2026.12.05 李奕勋 start
	/** @brief 抓点ブロック マーカー（ATargetPoint）を識別するタグ名（"LeeClimbGripBlock"）。 */
	static const FName BlockMarkerTag;

	/** @brief 抓点の Tags へブロック ID を保存するときの接頭辞（"LeeClimbGripBlock="）。値は Digits 形式の GUID。 */
	static const FString BlockMemberTagPrefix;

	/**
	 * @brief 抓点の Tags からブロック ID（接頭辞付きタグ）を読み取る。
	 * @param Hold 対象抓点（null なら空を返す）。
	 * @return 接頭辞タグが無い場合は空の Optional。有効な GUID ならその値。
	 *         タグはあるが GUID として不正な場合は「設定済みの無効 FGuid」。
	 */
	static TOptional<FGuid> ReadHoldBlockId(const AActor* Hold);

	/**
	 * @brief 抓点のブロック ID タグを書き直す。既存の接頭辞付きタグをすべて削除したうえで、
	 *        有効な BlockId なら「接頭辞＋Digits 形式 GUID」のタグを 1 件追加する
	 *        （無効な BlockId は既定＝タグなしを意味する）。
	 *        値が等しいタグ済みかの事前比較は呼び出し側がトランザクション開始前に行う。
	 * @param Hold 対象抓点。
	 * @param BlockId 保存するブロック ID（無効値で既定へ戻す）。
	 */
	static void SetHoldBlockId(AActor* Hold, const FGuid& BlockId);

	/**
	 * @brief レベル内から指定ブロック ID の抓点ブロック マーカーを探す。
	 *        「ATargetPoint 本体（Cast 成功）」「bIsEditorOnlyActor == true」
	 *        「BlockMarkerTag を持つ」「GetActorGuid() == BlockId」をすべて満たすアクタを返す。
	 * @param Level 検索対象のレベル。
	 * @param BlockId 検索するブロック ID。
	 * @return 見つかったマーカー。入力が不正または見つからない場合は nullptr。
	 */
	static ATargetPoint* FindGripBlockMarker(ULevel* Level, const FGuid& BlockId);

	// 2026.12.09 李奕勋 start
	/// @param Marker ブロックを識別するマーカー。
	/// @return 保存された YZ 範囲。手動指定がなければ未設定。
	/** @brief マーカーに保存した手動範囲を世界 YZ 座標で取得する。 */
	static TOptional<FBox2D> ReadBlockBounds(const ATargetPoint* Marker);

	/// @param Hold 処理対象のホールド。
	/// @return 所属先の手動範囲。該当しなければ未設定。
	/** @brief 抓点の所属区块に手動範囲があれば取得する。 */
	static TOptional<FBox2D> ReadHoldBlockBounds(const AActor* Hold);

	/// @param Marker ブロックを識別するマーカー。
	/// @param Bounds ワールド YZ 平面上の手動範囲。未設定なら自動。
	/** @brief 手動範囲を保存する。未設定の値を渡すと自動範囲へ戻す。 */
	static void SetBlockBounds(ATargetPoint& Marker, const TOptional<FBox2D>& Bounds);

	/// @param Hold 処理対象のホールド。
	/// @param OutWorldVertices 三頂点ずつ三角形を表すワールド座標の配列。
	/// @param OutMessage 処理結果や失敗理由を受け取る文字列。
	/// @return 岩面の切り出し処理が成功した場合は true。
	/** @brief 貼附岩面を抓点の盒体だけで裁切し、区块で裁切する前の三角形を取得する。 */
	static bool ClipAttachedRock(AActor* Hold, TArray<FVector>& OutWorldVertices, FString& OutMessage);
	// 2026.12.09 李奕勋 end
	// 2026.12.05 李奕勋 end

	/**
	 * @brief 抓点 1 件分の移行計画（読み取りのみで組み立てる）。
	 */
	struct FHoldPlan
	{
		TWeakObjectPtr<AActor> Hold;             //!< 対象抓点
		FString Label;                           //!< アクタラベル（ログ用）
		TArray<FVector> WorldVertices;           //!< 投影に使う世界三角形（3 頂点ずつ・未投影）
		FVector BoxCenter = FVector::ZeroVector; //!< 盒体中心（ワールド）。自動基準の距離と代表 X の基準点
		bool bHasGeometry = false;               //!< 非空の三角形があるか
		bool bHasSurfaceComponent = false;       //!< 既に生成面コンポーネントを持つか
		bool bRejected = false;                  //!< ソースなしで拒否（レベルを変更しない）
		FString Source;                          //!< ソースの説明（岩体名・保存済み裁切面・空になった理由）
		// 2026.12.05 李奕勋 start
		TOptional<double> TargetPlaneX;          //!< この抓点の書き込み目標 X。無タグは既定投票／自動基準、タグ付きはマーカー X。未解決は空
		bool bKeepExistingCollision = false;     //!< true はタグ解決失敗の保持項：既存の衝突面には一切触れない
		// 2026.12.05 李奕勋 end
	};

	/**
	 * @brief レベル単位の移行計画。平面 X の決定とソース収集は読み取りのみで行い、
	 *        CommitLevelPlan が初めてレベルへ書き込む。
	 */
	struct FMigrationPlan
	{
		bool bValid = false;          //!< 計画が成立した（編集ワールドを走査できた）か
		bool bPlaneXResolved = false; //!< 平面 X が決まったか
		double PlaneX = 0.0;          //!< 平面の世界 X（cm）
		FString PlaneSource;          //!< 平面 X の由来説明
		int32 UpToDateCount = 0;      //!< 変更不要と判断した抓点数
		TArray<FHoldPlan> Holds;      //!< 書き込み対象の抓点（拒否する抓点を含む）

		/// @return 一件以上の更新が必要なら true。
		/** @brief レベルへ書き込む抓点が 1 件でもあるか。 */
		bool NeedsChanges() const;
	};

	/**
	 * @brief アクタが実抓点（BP_ClimbHold 生成クラス＋ルート盒体）かどうか。
	 *        ツール・烘焙・移行が同一の判定を使う。タグのみでは装飾岩が混入するため使わない。
	 * @param InActor 判定するアクタ。
	 * @return 実抓点なら true。
	 */
	static bool IsHoldActor(AActor* InActor);

	// 2026.12.05 李奕勋 start
	/**
	 * @brief アクタが装飾用モデル（衝突なし・抓点配置不可）かどうかを判定する。
	 * @param InActor 判定対象のアクタ。
	 * @return 装飾用タグを持つ場合 true。
	 */
	static bool IsDecorationActor(const AActor* InActor);

	/**
	 * @brief コンポーネントが装飾用モデルに属するかを判定する（コンポーネントタグまたは親アクタタグ）。
	 * @param InComponent 判定対象のプリミティブコンポーネント。
	 * @return 装飾用モデルに該当する場合 true。
	 */
	static bool IsDecorationComponent(const UPrimitiveComponent* InComponent);
	// 2026.12.05 李奕勋 end

	/**
	 * @brief 抓点のルート盒体を取得する（退化時は最初の UBoxComponent）。
	 * @param Hold 対象抓点アクタ。
	 * @return 盒体コンポーネント。実抓点でない・盒体がない場合は nullptr。
	 */
	static UBoxComponent* GetHoldBox(AActor* Hold);

	/**
	 * @brief 岩体メッシュを抓点盒体で六面クリップし、朝外（局所 +Y）の岩面を世界三角形として返す。
	 *        レベルへは書き込まない。裁切アルゴリズムは従来の Bake と同じ。
	 * @param Hold 対象抓点アクタ（ルート優先で UBoxComponent を使用）。
	 * @param Rock 貼り付け先の静的メッシュコンポーネント（LOD0 MeshDescription を使用）。
	 * @param OutWorldVertices 世界三角形（3 頂点ずつ）。裁切結果が空なら要素数 0。
	 * @param OutMessage 結果の説明文（三角形数・失敗理由）。
	 * @return 処理完了で true（空結果を含む）。入力不正・MeshDescription 不備は false。
	 */
	static bool ClipRockToWorld(AActor* Hold, UStaticMeshComponent* Rock, TArray<FVector>& OutWorldVertices, FString& OutMessage);

	// 2026.12.05 李奕勋 end

	/**
	 * @brief 指定抓点について岩体メッシュをクリップし、レベルの抓握平面（固定 X）へ投影して焼き込む。
	 *        焼き込み済み面が既にある場合は同じコンポーネントを再利用して再生成する。
	 *        平面 X はレベル内の抓点に保存済みの値を優先し、無ければこの抓点の裁切結果から決める。
	 *        裁切結果が空の場合は旧面を ClearAllMeshSections で消す。
	 *        盒体は常に抓握を担わないため、成功時・空結果時のいずれも
	 *        盒体の Climbable 応答を Block から Ignore へ変更する（他の衝突設定は変更しない）。
	 * @param Hold 対象抓点アクタ（ルート優先で UBoxComponent を使用）。
	 * @param Rock 貼り付け先の静的メッシュコンポーネント（LOD0 MeshDescription を使用）。
	 * @param OutMessage 結果の説明文（パネル表示用）。
	 * @return 処理完了で true（空結果のクリアを含む）。入力不正・MeshDescription 不備・
	 *         PIE 等のゲームワールドでの呼び出しは false。
	 */
	static bool Bake(AActor* Hold, UStaticMeshComponent* Rock, FString& OutMessage);

	// 2026.12.05 李奕勋 start
	/**
	 * @brief 指定抓点をレベルの抓握平面へ投影して焼き込む（自動移行・一括再烘焙・移動後の再烘焙用）。
	 *        ソースは bPreferSavedGeometry で並び順が変わる。
	 *        - true  ：保存済みの裁切面（クエリ可能な生成面）をそのまま投影し、岩体は再クリップしない。
	 *                  保存済み面が無ければ貼附先岩体をクリップする。
	 *        - false ：貼附先岩体を再クリップし、岩体が無効なら保存済みの裁切面を使う。
	 *        どちらも得られない場合は空結果として旧面を消す。
	 * @param Hold 対象抓点アクタ。
	 * @param bPreferSavedGeometry 保存済み裁切面を優先するか（自動移行で true）。
	 * @param OutMessage 結果の説明文。
	 * @return 処理完了で true（空結果の確定を含む）。入力不正・ゲームワールドは false。
	 */
	static bool BakeToLevelPlane(AActor* Hold, bool bPreferSavedGeometry, FString& OutMessage);

	/**
	 * @brief 世界三角形を平面 X へ投影し、抓点の生成面コンポーネントへ書き込む。
	 *        各三角形は X を PlaneX へ置き換え、YZ 投影が退化するものを捨て、
	 *        外向き法線が世界 -X になるよう周回方向を揃える。
	 *        頂点は局所 X = 0、Y/Z は投影範囲の中心を原点とする局所座標で持ち、
	 *        コンポーネントは絶対変換でその原点へ置く。PlaneTag と平面 X を ComponentTags へ保存する。
	 *        InWorldVertices が空の場合は面を消して衝突を無効化する（空結果の確定）。
	 * @param Hold 対象抓点アクタ。
	 * @param InPlaneX 平面の世界 X（cm）。
	 * @param InWorldVertices 投影前の世界三角形（3 頂点ずつ）。
	 * @param OutMessage 結果の説明文。
	 * @return 処理完了で true（空結果を含む）。入力不正・ゲームワールドは false。
	 */
	static bool ProjectToPlane(AActor* Hold, double InPlaneX, const TArray<FVector>& InWorldVertices, FString& OutMessage);

	/**
	 * @brief レベル内の全抓点を走査し、抓握平面への移行計画を組み立てる（読み取りのみ）。
	 *        平面 X は保存済みの値（最も多くの抓点が共有する値）を優先し、
	 *        無ければ自動基準（出生点前方で最も近い有効な抓点の代表 X）で決める。
	 * @param World 対象の編集ワールド。
	 * @param bForceRebakeAll 全抓点を書き込み対象にするか（明示的な一括再烘焙で true）。
	 *                        false は既に平面が最新の抓点を変更対象から外す。
	 * @param bPreferSavedGeometry ソースを保存済み裁切面優先にするか（自動移行で true）。
	 * @param OutPlan 組み立てた計画。
	 * @return 走査が完了すれば true（変更が無い場合も含む）。編集ワールドでない場合は false。
	 */
	static bool BuildLevelPlan(UWorld* World, bool bForceRebakeAll, bool bPreferSavedGeometry, FMigrationPlan& OutPlan);

	/**
	 * @brief 移行計画に従って各抓点の生成面を書き換える。トランザクションは呼び出し側で開くこと。
	 * @param InPlan BuildLevelPlan の結果。
	 * @param OutResult 逐点結果と集計。
	 * @return 平面 X が決まっており書き込み対象があれば true。
	 */
	static bool CommitLevelPlan(const FMigrationPlan& InPlan, LeeMapEditor::FLeeGripPlaneMigrateResult& OutResult);

	// 2026.12.10 Lee start
	// ResolveDefaultBlockPlaneX への単純な転送ラッパーだったため廃止。呼び出し側は直接 ResolveDefaultBlockPlaneX を使う。元のコードは消さない
	///**
	// * @brief レベルの抓握平面の世界 X を、抓点に保存済みの値から解決する。
	// *        複数の値がある場合は最も多くの抓点が共有する値を返す（同数なら値が小さい方）。
	// * @param World 対象の編集ワールド。
	// * @param OutPlaneX 解決した平面 X（cm）。
	// * @param OutSource 由来の説明文。
	// * @param OutHoldCount 有効な平面 X を保存している抓点数。
	// * @return 保存済みの平面 X が 1 つでもあれば true。
	// */
	//static bool ResolveLevelPlaneX(UWorld* World, double& OutPlaneX, FString& OutSource, int32& OutHoldCount);
	// 2026.12.10 Lee end

	// 2026.12.05 李奕勋 start
	/**
	 * @brief ブロック ID タグを持たない抓点だけで既定深度の投票を行う。
	 *        タグ付き（設定済みなら無効 GUID も含む）の抓点は投票から除外する。
	 * @param Level 対象のレベル。
	 * @param OutPlaneX 解決した平面 X（cm）。
	 * @param OutSource 由来の説明文。
	 * @param OutHoldCount 有効な平面 X を保存している無タグ抓点数。
	 * @return 候補が 1 つでもあれば true。
	 */
	static bool ResolveDefaultBlockPlaneX(ULevel* Level, double& OutPlaneX, FString& OutSource, int32& OutHoldCount);

	/**
	 * @brief 抓点 1 件の抓握平面 X を解決する。
	 *        ブロック ID タグが有れば同じレベルのブロック マーカー（ATargetPoint）位置の有限 X を使い、
	 *        無ければ ResolveDefaultBlockPlaneX の既定投票に従う（タグ無しは旧入口と互換）。
	 * @param Hold 対象抓点。
	 * @param OutPlaneX 解決した平面 X（cm）。
	 * @param OutSource 由来の説明文（失敗時はエラー文）。
	 * @return 解決できれば true。タグ付きでマーカーが見つからない・位置 X が非有限の場合は false。
	 */
	static bool ResolveHoldPlaneX(AActor* Hold, double& OutPlaneX, FString& OutSource);

	/**
	 * @brief 貼附先岩体の裁切結果から抓点 1 件の代表 X を読む（ComputeRepresentativePlaneX と同じ算出）。
	 *        ブロック毎の新しいマーカー設置位置の算出に使う。
	 * @param Hold 対象抓点。
	 * @param OutPlaneX 代表 X（cm）。
	 * @param OutSource 由来の説明文（失敗時はエラー文）。
	 * @return 非空の裁切結果が得られれば true。空結果・入力不正は false。
	 */
	static bool TryReadRepresentativeRockX(AActor* Hold, double& OutPlaneX, FString& OutSource);
	// 2026.12.05 李奕勋 end

	/**
	 * @brief 抓点に保存済みの平面の世界 X を読む。
	 * @param Hold 対象抓点アクタ。
	 * @param OutPlaneX 読み取った平面 X（cm）。
	 * @return 有効な値が保存されていれば true。
	 */
	static bool GetStoredPlaneX(AActor* Hold, double& OutPlaneX);

	/**
	 * @brief 抓点の生成面のうち抓握平面（PlaneTag 付き）のコンポーネントを探す。
	 * @param Hold 対象抓点アクタ。
	 * @return 平面コンポーネント。無ければ nullptr。
	 */
	static UProceduralMeshComponent* FindPlane(AActor* Hold);

	/**
	 * @brief 抓点の抓握平面に保存済みの三角形をワールド頂点として読む（読み取りのみ）。
	 *        登録済み・クエリ有効・Climbable を Block する平面だけを対象にする。
	 *        表示・検査はこの実頂点を使い、描画段階で X を上書きしない。
	 * @param Hold 対象抓点アクタ。
	 * @param OutWorldVertices 世界三角形（3 頂点ずつ）。
	 * @return 有効な平面頂点が 1 つでもあれば true。
	 */
	static bool ReadPlaneWorldTriangles(AActor* Hold, TArray<FVector>& OutWorldVertices);
	// 2026.12.05 李奕勋 end

	/**
	 * @brief 抓点に焼き込み済みの面コンポーネントを探す。
	 * @param Hold 対象抓点アクタ。
	 * @return 見つかった焼き込み面（SurfaceTag 付き UProceduralMeshComponent）。
	 *         未焼き込み・参照失効時は nullptr。
	 */
	static UPrimitiveComponent* FindSurface(AActor* Hold);
};
// 2026.12.18 李奕勋 end
