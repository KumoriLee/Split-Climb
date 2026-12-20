// 2026.12.18 李奕勋 start
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Lee/Data/LeeClimbTypes.h"
#include "Misc/Optional.h"
#include "Templates/Tuple.h"
#include "TimerManager.h"
#include "LeeNarrativeComponent.generated.h"

class UAudioComponent;
enum class EAudioComponentPlayState : uint8;

/** @brief 話者と本文を字幕表示側へ届ける通知型。 */
DECLARE_MULTICAST_DELEGATE_TwoParams(FLeeOnSubtitleUpdated, const FText&, const FText&);
/** @brief 字幕の終了を表示側に伝える通知型。 */
DECLARE_MULTICAST_DELEGATE(FLeeOnSubtitleCleared);
/** @brief 台詞音声の再生状態を楽曲側へ伝える通知型。 */
DECLARE_MULTICAST_DELEGATE_OneParam(FLeeOnVoiceActiveChanged, bool);

/** @brief 進行イベントに対応する台詞の選択、音声再生、字幕表示を管理する。 */
UCLASS()
class SPLITCLIMB_API ULeeNarrativeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** @brief 台詞テーブルと再生開始間隔を設定する。
	 * @param InTable 台詞行のテーブル。
	 * @param MinIntervalSeconds 再生開始間の最短秒数。
	 */
	void Configure(UDataTable* InTable, float MinIntervalSeconds);

	/** @brief 現在の進行に対応する台詞を要求する。
	 * @param Context 選択条件に用いる進行情報。
	 */
	void Trigger(const FLeeNarrativeEventContext& Context);

	// 2026.12.19 李奕勋 start
	/** @return 字幕・音声または再生待ちの台詞が残っていれば true。 */
	bool HasPendingPlayback() const { return bPlayingRow || !PendingRows.IsEmpty(); }
	// 2026.12.19 李奕勋 end

	/** @brief 字幕の切替時に話者名と本文を配信する。 */
	FLeeOnSubtitleUpdated OnSubtitleUpdated;
	/** @brief 最後の字幕を閉じる時に通知する。 */
	FLeeOnSubtitleCleared OnSubtitleCleared;
	/** @brief 台詞音声の開始と停止を音量制御側へ通知する。 */
	FLeeOnVoiceActiveChanged OnVoiceActiveChanged;

protected:
	/**
	 * @brief 新しい再生を抑止して進行中の演出を終了する。
	 * @param EndPlayReason プレイが終了した理由。
	 */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// 2026.12.10 李奕勋 start
	/** @brief 選択先のイベント種別と対象。汎用台詞は対象なしの組に属する。 */
	using FPlaybackGroup = TPair<ELeeNarrativeTriggerType, FName>;
	// 2026.12.10 李奕勋 end

	/** @brief 行ごとの回数制限と再生間隔の判定に使う履歴。 */
	struct FRowHistory
	{
		/** @brief この行の再生を実際に開始した回数。 */
		int32 PlayCount = 0;
		/** @brief この行を最後に開始したワールド時刻（秒）。 */
		double LastStartTime = 0.0;
	};

	/** @brief 再生待ちの行と順序制約。 */
	struct FPendingRow
	{
		/** @brief 再生直前にテーブルを引き直すための行名。 */
		FName Name;
		/** @brief 順序制約の範囲内で待ち順を決める優先度。 */
		int32 Priority;
		// 2026.12.10 李奕勋 start
		/** @brief 同じグループ内で追い越しを防ぐための識別子。 */
		TOptional<FPlaybackGroup> OrderedGroup;
		// 2026.12.10 李奕勋 end
	};

	/** @brief 現在のステージで参照する音声・字幕テーブル。 */
	UPROPERTY(Transient)
	TObjectPtr<UDataTable> NarrativeTable;

	/** @brief 停止通知を受け付ける現在の音声コンポーネント。 */
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> VoiceComponent;

	/** @brief 行名をキーとする再生履歴。 */
	TMap<FName, FRowHistory> RowHistory;
	// 2026.12.10 李奕勋 start
	/** @brief 順次再生の起点となるグループ別の最終開始行。 */
	TMap<FPlaybackGroup, FName> LastStartedRowsByGroup;
	// 2026.12.10 李奕勋 end
	/** @brief 優先度とグループ順を反映した再生待ちの列。 */
	TArray<FPendingRow> PendingRows;
	/** @brief 再生中の行から取り出した字幕区間。 */
	TArray<FLeeSubtitleSegment> ActiveSubtitles;
	/** @brief 次の字幕へ送るタイマー。 */
	FTimerHandle SubtitleTimer;
	/** @brief 再生間隔が明けた時に待ち行列を再確認するタイマー。 */
	FTimerHandle PendingTimer;
	/** @brief 直前に開始した行の名前。 */
	FName LastRowName = NAME_None;
	/** @brief 行をまたいで適用する最短再生間隔（秒）。 */
	float GlobalMinInterval = 0.0f;
	/** @brief 最後にいずれかの行を開始したワールド時刻（秒）。 */
	double LastStartTime = 0.0;
	/** @brief 割り込み可否の比較基準となる再生中の優先度。 */
	int32 ActivePriority = 0;
	/** @brief 次に表示する字幕区間の添字。 */
	int32 NextSubtitleIndex = 0;
	/** @brief 音声または字幕の完了を待っているか。 */
	bool bPlayingRow = false;
	/** @brief 表示中の字幕に終了通知が必要か。 */
	bool bSubtitleVisible = false;
	/** @brief 音量制御側に通知済みの音声再生状態。 */
	bool bVoiceActive = false;
	/** @brief 終了処理中に新しい再生が始まるのを防ぐフラグ。 */
	bool bEndingPlay = false;

	// 2026.12.10 李奕勋 start
	// FName SelectRow(const FLeeNarrativeEventContext& Context, double Now) const;
	/**
	 * @brief 対象別の候補を絞り、順序指定のあるグループでは未予約の次行を選ぶ。
	 * @param Context 今回のイベントと進行状況。
	 * @param Now 現在のワールド時刻（秒）。
	 * @param OutOrderedGroup 順次再生の場合に設定するグループ識別子。
	 * @return 選択した行名。再生候補がなければ NAME_None。
	 */
	FName SelectRow(const FLeeNarrativeEventContext& Context, double Now, TOptional<FPlaybackGroup>& OutOrderedGroup) const;
	/**
	 * @brief 同じ行が既に再生待ちか調べる。
	 * @param RowName 対象の台詞行名。
	 * @return 待ち行列に含まれていれば true。
	 */
	bool IsRowPending(FName RowName) const;
	/**
	 * @brief 同じ順序グループで最後に並んでいる行を探す。
	 * @param Group 検索する再生グループ。
	 * @return 末尾側の該当添字。なければ INDEX_NONE。
	 */
	int32 FindLastPendingIndex(const FPlaybackGroup& Group) const;
	// 2026.12.10 李奕勋 end
	/**
	 * @brief 現在の台詞テーブルから指定行を参照する。
	 * @param RowName 対象の台詞行名。
	 * @return 該当行へのポインタ。未設定または未登録なら nullptr。
	 */
	const FLeeVoiceSubtitleRow* FindRow(FName RowName) const;
	/**
	 * @brief 音声か字幕があり、回数制限と再生間隔を満たすか確認する。
	 * @param RowName 対象の台詞行名。
	 * @param Row 対象行の再生条件と内容。
	 * @param Now 現在のワールド時刻（秒）。
	 * @return 今すぐ再生候補にできれば true。
	 */
	bool CanPlayRow(FName RowName, const FLeeVoiceSubtitleRow& Row, double Now) const;
	// 2026.12.10 李奕勋 start
	// void Enqueue(FName RowName, int32 Priority);
	/**
	 * @brief 同一グループの順番を保ちつつ優先度と空き枠に応じて予約する。
	 * @param RowName 対象の台詞行名。
	 * @param Priority 予約する行の優先度。
	 * @param OrderedGroup 順番を維持するグループ。自由選択なら未設定。
	 */
	void Enqueue(FName RowName, int32 Priority, const TOptional<FPlaybackGroup>& OrderedGroup);
	// 2026.12.10 李奕勋 end
	/** @brief 全体の再生間隔を待ち、条件を満たさなくなった予約を飛ばす。 */
	void TryStartPending();
	// 2026.12.10 李奕勋 start
	// void StartRow(FName RowName, const FLeeVoiceSubtitleRow& Row, double Now);
	/**
	 * @brief 再生履歴を確定し、音声と字幕をそれぞれ開始する。
	 * @param RowName 対象の台詞行名。
	 * @param Row 対象行の再生条件と内容。
	 * @param Now 現在のワールド時刻（秒）。
	 * @param OrderedGroup 順番を維持するグループ。自由選択なら未設定。
	 */
	void StartRow(FName RowName, const FLeeVoiceSubtitleRow& Row, double Now, const TOptional<FPlaybackGroup>& OrderedGroup);
	// 2026.12.10 李奕勋 end
	/** @brief 次の字幕の表示期限を設定し、末尾では表示を解除する。 */
	void AdvanceSubtitle();
	/**
	 * @brief 現在の音声の停止通知だけを受け付けて音源を解放する。
	 * @param ChangedVoice 状態が変化した音声コンポーネント。
	 * @param PlayState 変更後の再生状態。
	 */
	void HandleVoicePlayStateChanged(const UAudioComponent* ChangedVoice, EAudioComponentPlayState PlayState);
	/**
	 * @brief 音声の有無が変化した時だけ音量制御側に通知する。
	 * @param bActive 台詞音声を再生していれば true。
	 */
	void SetVoiceActive(bool bActive);
	/** @brief 字幕と音声の両方が終了してから次の予約へ進む。 */
	void FinishRowIfReady();
	/** @brief タイマーと音声の通知を解除して残った字幕を閉じる。 */
	void StopPlayback();
};
// 2026.12.18 李奕勋 end
