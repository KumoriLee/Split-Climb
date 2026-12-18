// 2026.12.18 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "Lee/LeeCheckpointEditor.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/SListView.h"

class AActor;
class ALeeClimbCheckpoint;
class ALeeClimbFallZone;
class IDetailsView;
class USceneComponent;
class SComboButton;

/** @brief 編集ワールドのチェックポイントと進行トリガーを編集するページ。 */
class SLeeCheckpointPanel final : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLeeCheckpointPanel) {}
	SLATE_END_ARGS()

	/**
	 * @brief 地点と領域の一覧、詳細欄を組み立ててエディタの変更を購読する。
	 * @param InArgs ウィジェット構築時の引数。
	 */
	void Construct(const FArguments& InArgs);
	/** @brief パネルの破棄時に配置操作と変更の購読を終了する。 */
	virtual ~SLeeCheckpointPanel() override;
	/**
	 * @brief 保留中の一覧再取得と選択同期をまとめて処理する。
	 * @param Geometry ウィジェットの配置と大きさ。
	 * @param CurrentTime 現在の Slate 時刻（秒）。
	 * @param DeltaTime 前回の更新からの経過秒数。
	 */
	virtual void Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime) override;

private:
	using FActorItem = TWeakObjectPtr<AActor>;
	using EPlacementKind = LeeCheckpointEditor::EPlacementKind;

	/** @brief 編集中の地点と領域を再収集し、順番や復帰先の問題を検出する。 */
	void RefreshActors();
	/** @brief エディタの選択を一覧と詳細パネルに反映する。 */
	void UpdateSelection();
	/**
	 * @brief アクタの追加・削除を一覧の再取得に反映する。
	 * @param Actor 編集対象のアクタ。
	 */
	void OnActorListChanged(AActor* Actor);
	/**
	 * @brief 編集対象のプロパティ変更に応じて表示更新を予約する。
	 * @param Object 変更通知の発生元。
	 * @param Event 変更箇所と変更種別を示す情報。
	 */
	void OnPropertyChanged(UObject* Object, FPropertyChangedEvent& Event);
	/**
	 * @brief エディタで変更された選択の読み直しを予約する。
	 * @param Selection エディタが通知した選択対象。
	 */
	void OnEditorSelectionChanged(UObject* Selection);
	/**
	 * @brief PIE 開始時にレベル編集用の操作を中断する。
	 * @param bIsSimulating シミュレーションとして実行しているか。
	 */
	void OnBeginPIE(bool bIsSimulating);
	/**
	 * @brief PIE 終了後に編集マップの情報を再取得する。
	 * @param bIsSimulating シミュレーションとして実行しているか。
	 */
	void OnEndPIE(bool bIsSimulating);
	/** @brief 取り消しや再実行の結果を一覧と選択に反映する。 */
	void OnUndoRedo();
	/**
	 * @brief ユーザーが選んだ行をエディタのアクタ選択と同期する。
	 * @param Item 対象行のアクタへの弱参照。
	 * @param SelectInfo 選択が変わった経緯。
	 */
	void OnRowSelected(FActorItem Item, ESelectInfo::Type SelectInfo);
	/**
	 * @brief ダブルクリックした行のアクタへ視点を移す。
	 * @param Item 対象行のアクタへの弱参照。
	 */
	void OnRowDoubleClicked(FActorItem Item);
	// 2026.12.11 李奕勋 start
	// void OnPlaced(ALeeClimbCheckpoint* Checkpoint, const FText& Result);
	/**
	 * @brief 配置結果を表示し、作成したアクタに選択を合わせる。
	 * @param Actor 生成されたアクタ。失敗または取消時は nullptr。
	 * @param Result 操作結果の説明。
	 */
	void OnPlaced(AActor* Actor, const FText& Result);
	// 2026.12.11 李奕勋 end

	/**
	 * @brief 通過順の編集とドラッグに対応する地点行を作る。
	 * @param Item 対象行のアクタへの弱参照。
	 * @param Table 行を表示する親リスト。
	 * @return チェックポイントの一覧行。
	 */
	TSharedRef<ITableRow> MakeCheckpointRow(FActorItem Item, const TSharedRef<STableViewBase>& Table);
	/**
	 * @brief 復帰先と検証結果を表示する落下領域の行を作る。
	 * @param Item 対象行のアクタへの弱参照。
	 * @param Table 行を表示する親リスト。
	 * @return 落下領域の一覧行。
	 */
	TSharedRef<ITableRow> MakeFallRow(FActorItem Item, const TSharedRef<STableViewBase>& Table);
	/**
	 * @brief 台詞タグまたはゴールを識別できる領域の行を作る。
	 * @param Item 対象行のアクタへの弱参照。
	 * @param Table 行を表示する親リスト。
	 * @return 台詞・ゴール領域の一覧行。
	 */
	TSharedRef<ITableRow> MakeTriggerRow(FActorItem Item, const TSharedRef<STableViewBase>& Table);
	/**
	 * @brief 対象ごとに配置の開始と取消を切り替えるボタンを作る。
	 * @param Kind 配置するオブジェクトの種類。
	 * @param Label ボタンの表示名。
	 * @return 配置操作用のボタン。
	 */
	TSharedRef<SWidget> MakePlacementButton(EPlacementKind Kind, const FText& Label);
	/**
	 * @brief 既定の復帰規則とマップ内の候補を選択肢にする。
	 * @return 復帰先の選択メニュー。
	 */
	TSharedRef<SWidget> MakeFallTargetMenu();
	/**
	 * @brief 選択中の落下領域に設定された復帰先を表示用に解決する。
	 * @return 地点の説明または既定の復帰先表示。
	 */
	FText GetFallTargetText() const;
	/**
	 * @brief 指定地点の検証結果を参照する。
	 * @param Item 対象行のアクタへの弱参照。
	 * @return 地点ごとの警告。問題がなければ空。
	 */
	FText GetCheckpointWarning(FActorItem Item) const;
	/**
	 * @brief 指定した落下領域の検証結果を参照する。
	 * @param Item 対象行のアクタへの弱参照。
	 * @return 復帰先に関する警告。問題がなければ空。
	 */
	FText GetFallWarning(FActorItem Item) const;
	/**
	 * @brief 編集状態に合わせて検証結果や配置結果を選ぶ。
	 * @return パネルに表示する状況説明。
	 */
	FText GetStatusText() const;

	// 2026.12.11 李奕勋 start
	// FText GetPlacementButtonText() const;
	// FReply TogglePlacement();
	/**
	 * @brief 同じ種類なら配置を取り消し、異なる種類なら対象を切り替える。
	 * @param Kind 配置するオブジェクトの種類。
	 * @return 入力の処理結果を Slate に返す応答。
	 */
	FReply TogglePlacement(EPlacementKind Kind);
	// 2026.12.11 李奕勋 end
	/**
	 * @brief ビューを選択中のアクタに合わせる。
	 * @return 入力の処理結果を Slate に返す応答。
	 */
	FReply FocusActor();
	/**
	 * @brief 復帰基準または判定箱を詳細編集の対象にする。
	 * @param bSpawnPoint 復帰基準を選ぶ場合は true、判定箱なら false。
	 * @return 入力の処理結果を Slate に返す応答。
	 */
	FReply SelectComponent(bool bSpawnPoint);
	/**
	 * @brief 編集可能なチェックポイント行から並べ替えを開始する。
	 * @param Geometry ウィジェットの配置と大きさ。
	 * @param Event ドラッグ開始時のポインター情報。
	 * @param Item 対象行のアクタへの弱参照。
	 * @return 入力の処理結果を Slate に返す応答。
	 */
	FReply StartRowDrag(const FGeometry& Geometry, const FPointerEvent& Event, FActorItem Item);
	/**
	 * @brief 同じ行や更新待ちの一覧へのドロップを拒否する。
	 * @param Event 移動元の行を含むドラッグ情報。
	 * @param Zone 移動先の行に対する挿入位置。
	 * @param Target 移動先の基準となる行。
	 * @return 許可する挿入位置。受け入れない場合は未設定。
	 */
	TOptional<EItemDropZone> CanAcceptRowDrop(const FDragDropEvent& Event, EItemDropZone Zone, FActorItem Target) const;
	/**
	 * @brief 変更対象すべての編集可否を確認し、並べ替えを一つの履歴に記録する。
	 * @param Event 移動元の行を含むドラッグ情報。
	 * @param Zone 移動先の行に対する挿入位置。
	 * @param Target 移動先の基準となる行。
	 * @return 入力の処理結果を Slate に返す応答。
	 */
	FReply AcceptRowDrop(const FDragDropEvent& Event, EItemDropZone Zone, FActorItem Target);
	/**
	 * @brief 取消や負値を除外して変更された通過順を確定する。
	 * @param Order 変更後の通過順。
	 * @param CommitType 入力が確定した理由。
	 * @param Item 対象行のアクタへの弱参照。
	 */
	void CommitOrder(int32 Order, ETextCommit::Type CommitType, FActorItem Item);
	/**
	 * @brief 参照先が現在の一覧に存在することを確認して復帰先を更新する。
	 * @param Target 選択した復帰地点。未指定なら既定の規則を使う。
	 */
	void BindFallTarget(TWeakObjectPtr<ALeeClimbCheckpoint> Target);
	/**
	 * @brief 現在のマップで配置操作が可能か確認する。
	 * @return マップを編集できる場合は true。
	 */
	bool CanEditCurrentMap() const;
	/**
	 * @brief 選択中のアクタが変更可能か確認する。
	 * @return 有効な編集対象なら true。
	 */
	bool CanEditSelection() const;
	/**
	 * @brief 復帰位置の編集操作を表示できるか判定する。
	 * @return チェックポイントを選択中なら true。
	 */
	bool HasCheckpointSelected() const;
	/**
	 * @brief 復帰先の指定操作を表示できるか判定する。
	 * @return 落下領域を選択中なら true。
	 */
	bool HasFallZoneSelected() const;

	/** @brief 通過順に並べたマップ内のチェックポイント。 */
	TArray<FActorItem> Checkpoints;
	/** @brief 復帰先を検証する落下領域の一覧。 */
	TArray<FActorItem> FallZones;
	/** @brief 台詞とゴールの判定領域の一覧。 */
	TArray<FActorItem> TriggerZones;
	/** @brief 地点ごとの識別子、順序などの警告。 */
	TMap<FActorItem, FText> CheckpointWarnings;
	/** @brief 落下領域ごとの復帰先に関する警告。 */
	TMap<FActorItem, FText> FallWarnings;
	/** @brief 並べ替えと選択を受け付ける地点リスト。 */
	TSharedPtr<SListView<FActorItem>> CheckpointList;
	/** @brief 落下領域の選択リスト。 */
	TSharedPtr<SListView<FActorItem>> FallList;
	/** @brief 台詞・ゴール領域の選択リスト。 */
	TSharedPtr<SListView<FActorItem>> TriggerList;
	/** @brief 選択対象のプロパティを表示する詳細欄。 */
	TSharedPtr<IDetailsView> Details;
	/** @brief 落下時の復帰先を選ぶメニューボタン。 */
	TSharedPtr<SComboButton> FallTargetButton;
	/** @brief エディタと一覧で共有する選択中のアクタ。 */
	TWeakObjectPtr<AActor> SelectedActor;
	/** @brief 詳細欄で編集中の判定箱または復帰位置。 */
	TWeakObjectPtr<USceneComponent> SelectedComponent;
	/** @brief マップ内の検証結果の要約。 */
	FText Validation;
	/** @brief 直近の配置または編集操作の結果。 */
	FText PlacementStatus;
	/** @brief 次の更新で一覧と警告を再構築する要求。 */
	bool bRefreshActors = true;
	/** @brief 次の更新でエディタの選択を読み直す要求。 */
	bool bRefreshSelection = true;
};
// 2026.12.18 李奕勋 end
