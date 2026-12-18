// 2026.12.18 李奕勋 start
#include "SLeeStageMediaPanel.h"

#include "AssetRegistry/AssetData.h"
#include "Components/AudioComponent.h"
#include "DataTableEditorUtils.h"
#include "DetailsViewArgs.h"
#include "Editor.h"
#include "Editor/EditorEngineDelegates.h"
#include "EditorUndoClient.h"
#include "Engine/CompositeDataTable.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "IDetailsView.h"
#include "Internationalization/TextPackageNamespaceUtil.h"
#include "IStructureDetailsView.h"
#include "Lee/Actor/LeeClimbCheckpoint.h"
#include "Lee/GameFramework/LeeClimbGameMode.h"
#include "Lee/LeeCheckpointEditor.h"
#include "Modules/ModuleManager.h"
#include "PropertyCustomizationHelpers.h"
#include "PropertyEditorModule.h"
#include "ScopedTransaction.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundCue.h"
#include "Sound/SoundWave.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SMultiLineEditableTextBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace LeeStageMedia
{
/**
 * @brief 文字列を Slate の表示用テキストに変換する。
 * @param String 表示する文字列。
 * @return 指定文字列の表示テキスト。
 */
FText Text(const FString& String)
{
	return FText::FromString(String);
}

/**
 * @brief 幅に合わせて折り返す説明欄を作る。
 * @param String 表示する文字列。
 * @return 自動改行を有効にしたラベル。
 */
TSharedRef<SWidget> Label(const FString& String)
{
	return SNew(STextBlock).Text(Text(String)).AutoWrapText(true);
}

/**
 * @brief 実行処理と有効状態をボタンに結び付ける。
 * @param Caption 表示する操作名。
 * @param Execute クリック時に呼び出す処理。
 * @param bEnabled ボタン操作を許可するか。
 * @return 指定された処理を起動するボタン。
 */
TSharedRef<SWidget> Action(const FString& Caption, TFunction<void()> Execute, bool bEnabled = true)
{
	return SNew(SButton).Text(Text(Caption)).IsEnabled(bEnabled)
		.OnClicked_Lambda([Execute = MoveTemp(Execute)]()
		{
			Execute();
			return FReply::Handled();
		});
}

/**
 * @brief 横並びの操作欄に内容幅のボタンを追加する。
 * @param Bar ボタンを並べる横方向の枠。
 * @param Button 追加するボタン。
 */
void AddButton(const TSharedRef<SHorizontalBox>& Bar, TSharedRef<SWidget> Button)
{
	Bar->AddSlot().AutoWidth().Padding(2)[Button];
}

/**
 * @brief 試遊中のワールドを編集対象から除外する。
 * @return 編集中のワールド。PIE 中や取得失敗時は nullptr。
 */
UWorld* EditorWorld()
{
	return GEditor && !GEditor->PlayWorld ? GEditor->GetEditorWorldContext().World() : nullptr;
}

/**
 * @brief マップに適用される登攀用ゲームモードを調べる。
 * @param World 対象マップのワールド。
 * @return 対象の既定オブジェクト。型が異なる場合は nullptr。
 */
const ALeeClimbGameMode* ModeFor(UWorld* World)
{
	return World ? Cast<ALeeClimbGameMode>(LeeCheckpointEditor::GetGameMode(*World)) : nullptr;
}

/** @brief 編集対象の差し替え、Undo とページ所有の試聴をまとめて扱う。 */
class SMediaPage : public SCompoundWidget, public FSelfRegisteringEditorUndoClient
{
protected:
	/** @brief ページ更新時に内容を差し替える枠。 */
	TSharedPtr<SBox> Body;
	/** @brief 現在のページを構成した編集ワールド。 */
	TWeakObjectPtr<UWorld> World;
	/** @brief 現在参照しているテーブルまたは音響設定。 */
	TWeakObjectPtr<UObject> Asset;
	/** @brief このページが開始した試聴音源。 */
	TWeakObjectPtr<UAudioComponent> Preview;
	/** @brief 次回の更新でページを再構成する要求。 */
	bool bRefresh = true;

	/**
	 * @brief ページごとに編集対象のアセットを解決する。
	 * @param Mode マップに適用される登攀ゲームモードの既定値。
	 * @return 編集するアセット。未設定なら nullptr。
	 */
	virtual UObject* Resolve(const ALeeClimbGameMode* Mode) const = 0;
	/**
	 * @brief 現在の対象に応じたページの内容を組み立てる。
	 * @return ページ本体のウィジェット。
	 */
	virtual TSharedRef<SWidget> Build() = 0;
	/** @brief 対象変更時に派生ページ固有の選択を解除する。 */
	virtual void ResetSelection() {}
	/** @brief 試聴終了時に派生ページの同期表示を解除する。 */
	virtual void EndPreview() {}

	/**
	 * @brief ページ作成後も同じワールドとアセットを編集しているか確認する。
	 * @return 現在の対象と一致する場合は true。
	 */
	bool HasCurrentAsset() const
	{
		UWorld* Current = EditorWorld();
		return Current && World.Get() == Current && Asset.IsValid() && Asset.Get() == Resolve(ModeFor(Current));
	}

	/** @brief このページの試聴を止めて同期表示も終了する。 */
	void Stop()
	{
		if (UAudioComponent* Component = Preview.Get())
		{
			Component->Stop();
		}
		Preview.Reset();
		EndPreview();
	}

	/**
	 * @brief 前の試聴を停止し、現在の対象に対する音声だけを再生する。
	 * @param Sound 再生対象の音源。
	 */
	void Play(USoundBase* Sound)
	{
		Stop();
		if (Sound && HasCurrentAsset())
		{
			Preview = GEditor->PlayPreviewSound(Sound);
		}
	}

	/** @brief ページの表示枠とマップ変更・試遊開始の監視を準備する。 */
	void Initialize()
	{
		ChildSlot[SAssignNew(Body, SBox).Padding(6)];
		FEditorDelegates::MapChange.AddSP(this, &SMediaPage::OnMapChange);
		UE::Editor::PIE::OnPreBegin.AddSP(this, &SMediaPage::OnPlay);
		Refresh();
	}

	/** @brief 編集対象が変わった時に試聴と選択を解除してページを再構築する。 */
	void Refresh()
	{
		UWorld* Current = EditorWorld();
		const ALeeClimbGameMode* Mode = ModeFor(Current);
		UObject* Next = Resolve(Mode);
		if (World.Get() != Current || Asset.Get() != Next)
		{
			Stop();
			ResetSelection();
		}
		World = Current;
		Asset = Next;
		bRefresh = false;
		Body->SetContent(SNullWidget::NullWidget);
		TSharedRef<SVerticalBox> Page = SNew(SVerticalBox);
		if (Current)
		{
			Page->AddSlot().AutoHeight().Padding(2)[Label(FString(TEXT("关卡　")) + Current->GetPackage()->GetName())];
		}
		if (Mode && Next)
		{
			Page->AddSlot().AutoHeight().Padding(2)[Label(FString(TEXT("编辑资产　")) + Next->GetPathName())];
			Page->AddSlot().FillHeight(1)[Build()];
		}
		else
		{
			FString Message;
			if (!Current)
				Message = TEXT("请结束运行并打开要编辑的关卡。");
			else if (!Mode)
				Message = TEXT("请在当前关卡的世界设置中选择继承 LeeClimbGameMode 的游戏模式。");
			else
				Message = FString(TEXT("当前游戏模式缺少本页所需的数据资产。请检查类默认值：")) + Mode->GetClass()->GetPathName();
			Page->AddSlot().AutoHeight().Padding(2)[Label(Message)];
		}
		Body->SetContent(Page);
	}

	/**
	 * @brief マップ変更に伴って編集対象を再確認する。
	 * @param Flags マップ変更の種別を表すフラグ。
	 */
	void OnMapChange(uint32 Flags)
	{
		if (Flags & (MapChangeEventFlags::NewMap | MapChangeEventFlags::WorldTornDown))
		{
			Stop();
			bRefresh = true;
		}
	}

	/** @brief 試遊開始前にエディタの試聴を停止する。 */
	void OnPlay(bool) { Stop(); }
	/**
	 * @brief 取り消し成功時にページ更新を予約する。
	 * @param bSuccess 操作が成功した場合は true。
	 */
	void PostUndo(bool bSuccess) override { bRefresh |= bSuccess; }
	/**
	 * @brief 再実行成功時にページ更新を予約する。
	 * @param bSuccess 操作が成功した場合は true。
	 */
	void PostRedo(bool bSuccess) override { bRefresh |= bSuccess; }

public:
	/** @brief ページ破棄時に試聴とイベント購読を終了する。 */
	virtual ~SMediaPage() override
	{
		FEditorDelegates::MapChange.RemoveAll(this);
		UE::Editor::PIE::OnPreBegin.RemoveAll(this);
		Stop();
	}

	/**
	 * @brief 保留中の表示更新と編集対象の変更を処理する。
	 * @param Geometry ウィジェットの配置と大きさ。
	 * @param Time 現在の Slate 時刻（秒）。
	 * @param Delta 前回の更新からの経過秒数。
	 */
	virtual void Tick(const FGeometry& Geometry, double Time, float Delta) override
	{
		SCompoundWidget::Tick(Geometry, Time, Delta);
		UWorld* Current = EditorWorld();
		if (bRefresh || World.Get() != Current || Asset.Get() != Resolve(ModeFor(Current)))
		{
			Refresh();
		}
	}
};

/**
 * @brief イベント種別を一覧用の名前に変換する。
 * @param Trigger 表示するイベント種別。
 * @return 種別を表す表示文字列。
 */
const TCHAR* TriggerName(ELeeNarrativeTriggerType Trigger)
{
	switch (Trigger)
	{
	case ELeeNarrativeTriggerType::StageStart: return TEXT("关卡开始");
	case ELeeNarrativeTriggerType::CheckpointFirstReach: return TEXT("首次到达检查点");
	case ELeeNarrativeTriggerType::CheckpointRevisit: return TEXT("再次到达检查点");
	case ELeeNarrativeTriggerType::FallRespawnSameCheckpoint: return TEXT("回到当前检查点");
	case ELeeNarrativeTriggerType::FallRollbackLowerCheckpoint: return TEXT("回落到低段检查点");
	case ELeeNarrativeTriggerType::FallCountMilestone: return TEXT("坠落次数里程碑");
	case ELeeNarrativeTriggerType::HardFallRecovered: return TEXT("重摔后恢复");
	case ELeeNarrativeTriggerType::StageClear: return TEXT("关卡通关");
	case ELeeNarrativeTriggerType::CustomTag: return TEXT("场景提示");
	default: return TEXT("未知事件");
	}
}

/**
 * @brief 警告を出さずに指定した台詞行を検索する。
 * @param Table 台詞の行を保持するデータテーブル。
 * @param Name 対象の台詞行名。
 * @return 該当する行。見つからない場合は nullptr。
 */
const FLeeVoiceSubtitleRow* FindLine(const UDataTable& Table, FName Name)
{
	return Table.FindRow<FLeeVoiceSubtitleRow>(Name, TEXT("LeeStageMedia"), false);
}

/// @param Line 編集または表示する台詞行。
/// @return 最初の空でない字幕の抜粋。
/** @brief 空白の字幕を飛ばし、一覧用に最初の本文を一行で返す。 */
FText SubtitleExcerpt(const FLeeVoiceSubtitleRow& Line)
{
	for (const FLeeSubtitleSegment& Segment : Line.Subtitles)
	{
		FString Body = Segment.SubtitleText.ToString().TrimStartAndEnd();
		if (!Body.IsEmpty())
		{
			Body.ReplaceInline(TEXT("\r\n"), TEXT(" "));
			Body.ReplaceInline(TEXT("\r"), TEXT(" "));
			Body.ReplaceInline(TEXT("\n"), TEXT(" "));
			return Text(Body);
		}
	}
	return Text(TEXT("暂无字幕"));
}

/**
 * @brief 再生順と行名を使って台詞一覧の順番を決める。
 * @param Table 台詞の行を保持するデータテーブル。
 * @return 表示順に並べた行名の配列。
 */
TArray<FName> SortedLines(const UDataTable& Table)
{
	TArray<FName> Names = Table.GetRowNames();
	Names.Sort([&Table](FName A, FName B)
	{
		const FLeeVoiceSubtitleRow& Left = *FindLine(Table, A);
		const FLeeVoiceSubtitleRow& Right = *FindLine(Table, B);
		if (Left.TriggerType != Right.TriggerType) return Left.TriggerType < Right.TriggerType;
		if (Left.TargetId != Right.TargetId) return Left.TargetId.LexicalLess(Right.TargetId);
		const bool bLeftOrdered = Left.PlaybackOrder >= 0;
		const bool bRightOrdered = Right.PlaybackOrder >= 0;
		if (bLeftOrdered != bRightOrdered) return bLeftOrdered;
		if (bLeftOrdered && Left.PlaybackOrder != Right.PlaybackOrder) return Left.PlaybackOrder < Right.PlaybackOrder;
		return A.LexicalLess(B);
	});
	return Names;
}

using ETableChange = FDataTableEditorUtils::EDataTableChangeInfo;

/// @param Table 台詞の行を保持するデータテーブル。
/// @param Caption 表示する操作名。
/// @param Kind テーブルへ通知する変更種別。
/// @param Change 変更通知の間に実行する書き換え処理。
/** @brief テーブルを一つのトランザクションで変更し、標準エディタにも通知する。 */
void ChangeTable(UDataTable& Table, const TCHAR* Caption, ETableChange Kind, TFunctionRef<void()> Change)
{
	const FScopedTransaction Transaction(Text(Caption));
	FDataTableEditorUtils::BroadcastPreChange(&Table, Kind);
	Table.SetFlags(RF_Transactional);
	Table.Modify();
	Change();
	FDataTableEditorUtils::BroadcastPostChange(&Table, Kind);
}

/** @brief 台詞の順序、字幕本文と音声を編集・試聴するページ。 */
class SNarrativePage final : public SMediaPage
{
public:
	SLATE_BEGIN_ARGS(SNarrativePage) {}
	SLATE_END_ARGS()

	/** @brief 台詞の詳細編集と共通の試聴機能を初期化する。 */
	void Construct(const FArguments&)
	{
		FDetailsViewArgs Args;
		Args.bHideSelectionTip = true;
		Args.bShowOptions = false;
		Args.NameAreaSettings = FDetailsViewArgs::HideNameArea;
		FStructureDetailsViewArgs StructureArgs;
		StructureArgs.bShowObjects = true;
		auto& Module = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
		Details = Module.CreateStructureDetailView(Args, StructureArgs, nullptr);
		Details->GetOnFinishedChangingPropertiesDelegate().AddSP(this, &SNarrativePage::Commit);
		Initialize();
	}

	/** @brief 台詞ページの編集通知を解除する。 */
	~SNarrativePage() override
	{
		if (UDataTable* Table = Observed.Get())
		{
			Table->OnDataTableChanged().RemoveAll(this);
		}
	}

private:
	/** @brief 一覧で選択した行名。 */
	FName Selected;
	/** @brief 下書きの元となった行名。 */
	FName DraftName;
	/** @brief 台詞行の構造体を編集する詳細ビュー。 */
	TSharedPtr<IStructureDetailsView> Details;
	/** @brief 確定前の変更を保持する行データのコピー。 */
	TSharedPtr<FStructOnScope> Draft;
	/** @brief 変更通知を監視している台詞テーブル。 */
	TWeakObjectPtr<UDataTable> Observed;
	/** @brief 選択行の一覧用抜粋を表示する欄。 */
	TWeakPtr<STextBlock> SelectedExcerpt;
	/** @brief 詳細欄の同期をユーザー操作と区別するフラグ。 */
	bool bUpdatingDetails = false;
	/** @brief 字幕確定中の通知によるページ再構築を防ぐフラグ。 */
	bool bCommittingSubtitle = false;
	/** @brief 新しい台詞の字幕欄へフォーカスを移す要求。 */
	bool bFocusNewSubtitle = false;
	/** @brief 再構築後に復元する台詞一覧のスクロール位置。 */
	float LinesOffset = 0;
	/** @brief 字幕試聴を開始した時刻（秒）。 */
	double PreviewStart = 0;
	/** @brief 試聴用に保持した字幕区間のコピー。 */
	TArray<FLeeSubtitleSegment> PreviewSegments;

	/**
	 * @brief 登攀設定から台詞テーブルを参照する。
	 * @param Mode マップに適用される登攀ゲームモードの既定値。
	 * @return 設定されたテーブル。参照できなければ nullptr。
	 */
	UObject* Resolve(const ALeeClimbGameMode* Mode) const override { return Mode ? Mode->GetNarrativeTable() : nullptr; }
	/** @brief 試聴に使っていた字幕区間を破棄する。 */
	void EndPreview() override { PreviewSegments.Reset(); }
	/** @brief 選択行と一時編集データを解除する。 */
	void ResetSelection() override
	{
		Selected = NAME_None;
		LinesOffset = 0;
		DraftName = NAME_None;
		Draft.Reset();
		SelectedExcerpt.Reset();
		bFocusNewSubtitle = false;
		Details->SetStructureData(nullptr);
		if (UDataTable* Old = Observed.Get()) Old->OnDataTableChanged().RemoveAll(this);
		Observed.Reset();
	}

	/**
	 * @brief 複合テーブルや行の型が異なるテーブルを編集対象から除外する。
	 * @return 編集可能な台詞テーブル。該当しなければ nullptr。
	 */
	UDataTable* CurrentTable() const
	{
		UDataTable* Table = Cast<UDataTable>(Asset.Get());
		return HasCurrentAsset() && Table && !Table->IsA<UCompositeDataTable>() && Table->GetRowStruct() &&
			Table->GetRowStruct()->IsChildOf(FLeeVoiceSubtitleRow::StaticStruct()) ? Table : nullptr;
	}

	// 2026.12.11 李奕勋 startーーーーーーーーーーーーーーーーーーーーーーーーーーー
	// void OnTableChanged() { bRefresh = true; }
	/** @brief 字幕本文の確定中を除きテーブルの変更を画面に反映する。 */
	void OnTableChanged() { bRefresh |= !bCommittingSubtitle; }
	// 2026.12.11 李奕勋 endーーーーーーーーーーーーーーーーーーーーーーーーーーーー

	/**
	 * @brief 選択行のコピーを詳細欄の編集対象にする。
	 * @param Table 台詞の行を保持するデータテーブル。
	 * @param Line コピーする台詞行。選択解除時は nullptr。
	 */
	void SetDraft(const UDataTable& Table, const FLeeVoiceSubtitleRow* Line)
	{
		if (Draft && Line && DraftName == Selected && Draft->GetStruct() == Table.GetRowStruct() &&
			Table.GetRowStruct()->CompareScriptStruct(Draft->GetStructMemory(), Line, 0))
		{
			return;
		}
		TGuardValue<bool> Guard(bUpdatingDetails, true);
		Draft.Reset();
		DraftName = Selected;
		if (Line)
		{
			Draft = MakeShared<FStructOnScope>(Table.GetRowStruct());
			Draft->SetPackage(Table.GetOutermost());
			Table.GetRowStruct()->CopyScriptStruct(Draft->GetStructMemory(), Line);
		}
		Details->SetStructureData(Draft);
	}

	/** @brief 選択行と下書きの型を照合して差分がある場合だけ書き戻す。 */
	void Commit(const FPropertyChangedEvent&)
	{
		UDataTable* Table = CurrentTable();
		/** @brief 画面更新で選択が変わった後に古い詳細欄から届いた確定通知は書き戻さない。 */
		if (bUpdatingDetails || !Table || !Draft || DraftName != Selected || Draft->GetStruct() != Table->GetRowStruct()) return;
		uint8* const* Entry = Table->GetRowMap().Find(Selected);
		if (!Entry) return;
		uint8* Live = *Entry;
		uint8* Edited = Draft->GetStructMemory();
		auto* EditedLine = reinterpret_cast<FLeeVoiceSubtitleRow*>(Edited);
		EditedLine->PlaybackOrder = FMath::Max<int32>(INDEX_NONE, EditedLine->PlaybackOrder);
		if (Table->GetRowStruct()->CompareScriptStruct(Live, Edited, 0)) return;
		ChangeTable(*Table, TEXT("编辑台词"), ETableChange::RowData, [&]
		{
			Table->GetRowStruct()->CopyScriptStruct(Live, Edited);
		});
	}

	/**
	 * @brief 編集対象を指定した台詞行に切り替える。
	 * @param Name 対象の台詞行名。
	 */
	void Select(FName Name)
	{
		if (Selected == Name) return;
		Stop();
		Selected = Name;
		bRefresh = true;
	}

	/** @brief 新しい台詞行を追加して字幕入力の準備をする。 */
	void AddLine()
	{
		UDataTable* Table = CurrentTable();
		if (!Table) return;
		FName Name;
		for (int32 Index = 1; ; ++Index)
		{
			Name = FName(*FString::Printf(TEXT("Line_%03d"), Index));
			if (!Table->GetRowMap().Contains(Name)) break;
		}
		FStructOnScope NewData(Table->GetRowStruct());
		auto* NewLine = reinterpret_cast<FLeeVoiceSubtitleRow*>(NewData.GetStructMemory());
		if (const FLeeVoiceSubtitleRow* Source = FindLine(*Table, Selected))
		{
			NewLine->TriggerType = Source->TriggerType;
			NewLine->TargetId = Source->TargetId;
		}
		ChangeTable(*Table, TEXT("新增台词"), ETableChange::RowList, [&]
		{
			Table->AddRow(Name, NewData.GetStructMemory(), Table->GetRowStruct());
		});
		Select(Name);
		bFocusNewSubtitle = true;
	}

	/// @param Value 確定した字幕本文。
	/// @param CommitType 入力が確定した理由。
	/// @param Index 編集対象の字幕区間の添字。
	/// @param BoundDraft 入力欄を作成した時の下書き。
	/** @brief 編集中の行と字幕を確認し、本文だけを Undo 可能な変更として記録する。 */
	void CommitSubtitle(const FText& Value, ETextCommit::Type CommitType, int32 Index,
		TWeakPtr<FStructOnScope> BoundDraft)
	{
		UDataTable* Table = CurrentTable();
		if (CommitType == ETextCommit::OnCleared || bRefresh || !Table || !Draft || BoundDraft.Pin() != Draft)
		{
			return;
		}
		FLeeVoiceSubtitleRow* Line = Table->FindRow<FLeeVoiceSubtitleRow>(Selected, TEXT("LeeStageMedia"), false);
		if (!Line || (!Line->Subtitles.IsValidIndex(Index) && !(Index == 0 && Line->Subtitles.IsEmpty())))
		{
			return;
		}
		const bool bAddFirstSegment = Line->Subtitles.IsEmpty();
		const FText Previous = bAddFirstSegment ? FText::GetEmpty() : Line->Subtitles[Index].SubtitleText;
		const FString* PreviousSource = FTextInspector::GetSourceString(Previous);
		const FString Source = Value.ToString();
		if (Previous.IsFromStringTable() || Source == (PreviousSource ? *PreviousSource : Previous.ToString()))
		{
			return;
		}

		/** @brief 本文の確定中に入力欄が作り直されないよう、テーブル変更通知による再構築を一時的に抑える。 */
		TGuardValue<bool> Guard(bCommittingSubtitle, true);
		ChangeTable(*Table, TEXT("编辑字幕正文"), ETableChange::RowData, [&]
		{
			auto& DraftSubtitles = reinterpret_cast<FLeeVoiceSubtitleRow*>(Draft->GetStructMemory())->Subtitles;
			if (bAddFirstSegment)
			{
				Line->Subtitles.AddDefaulted();
				DraftSubtitles.AddDefaulted();
			}
			FText& Subtitle = Line->Subtitles[Index].SubtitleText;
			if (Previous.IsCultureInvariant() || Source.IsEmpty())
			{
				Subtitle = Source.IsEmpty() ? FText::GetEmpty() : FText::AsCultureInvariant(Source);
			}
			else
			{
				FString Namespace;
				FString Key;
				TextNamespaceUtil::GetTextIdForEdit(Table->GetOutermost(), TextNamespaceUtil::ETextEditAction::SourceString,
					PreviousSource ? *PreviousSource : FString(), FTextInspector::GetNamespace(Previous).Get(FString()),
					FTextInspector::GetKey(Previous).Get(FString()), Namespace, Key);
				Subtitle = FText::ChangeKey(Namespace, Key, Value);
			}
			DraftSubtitles[Index].SubtitleText = Subtitle;
		});
		if (bAddFirstSegment)
		{
			Details->GetDetailsView()->RequestForceRefresh();
		}
		if (const TSharedPtr<STextBlock> Excerpt = SelectedExcerpt.Pin())
		{
			Excerpt->SetText(SubtitleExcerpt(*Line));
		}
	}

	/**
	 * @brief 各字幕区間の本文を個別に編集できる入力欄を並べる。
	 * @param Line 編集または表示する台詞行。
	 * @return 字幕区間の編集欄。
	 */
	TSharedRef<SWidget> BuildSubtitleEditors(const FLeeVoiceSubtitleRow& Line)
	{
		const TSharedRef<SScrollBox> Inputs = SNew(SScrollBox);
		const TWeakPtr<FStructOnScope> BoundDraft = Draft;
		for (int32 Index = 0; Index < FMath::Max(1, Line.Subtitles.Num()); ++Index)
		{
			const FText Subtitle = Line.Subtitles.IsEmpty() ? FText::GetEmpty() : Line.Subtitles[Index].SubtitleText;
			const bool bFromStringTable = Subtitle.IsFromStringTable();
			const FString* Source = FTextInspector::GetSourceString(Subtitle);
			const TSharedRef<SMultiLineEditableTextBox> Input = SNew(SMultiLineEditableTextBox)
				.Text(!bFromStringTable && Source ? Text(*Source) : Subtitle)
				.HintText(Text(TEXT("输入字幕正文")))
				.IsReadOnly(bFromStringTable)
				.AutoWrapText(true)
				.ModiferKeyForNewLine(EModifierKey::Shift)
				.RevertTextOnEscape(true)
				.OnTextCommitted(this, &SNarrativePage::CommitSubtitle, Index, BoundDraft);
			Inputs->AddSlot().Padding(0, 0, 4, 3)
			[
				Label(FString::Printf(TEXT("字幕 %d"), Index + 1))
			];
			Inputs->AddSlot().Padding(0, 0, 4, 6)[SNew(SBox).MinDesiredHeight(42)[Input]];
			if (Index == 0 && bFocusNewSubtitle)
			{
				bFocusNewSubtitle = false;
				RegisterActiveTimer(0.0f, FWidgetActiveTimerDelegate::CreateLambda(
					[WeakInput = TWeakPtr<SMultiLineEditableTextBox>(Input)](double, float)
					{
						if (const TSharedPtr<SMultiLineEditableTextBox> Field = WeakInput.Pin())
						{
							FSlateApplication::Get().SetKeyboardFocus(Field, EFocusCause::SetDirectly);
						}
						return EActiveTimerReturnType::Stop;
					}));
			}
		}
		return Inputs;
	}

	/** @brief 選択行をテーブルから取り除いて一覧を更新する。 */
	void RemoveLine()
	{
		UDataTable* Table = CurrentTable();
		if (!Table || !FindLine(*Table, Selected)) return;
		ChangeTable(*Table, TEXT("移除台词"), ETableChange::RowList, [&]
		{
			Table->RemoveRow(Selected);
		});
		Select(NAME_None);
	}

	/**
	 * @brief 同じイベント種別と対象のグループ内で再生順を入れ替える。
	 * @param Direction 同じグループ内の移動量。負なら前、正なら後。
	 */
	void MoveLine(int32 Direction)
	{
		UDataTable* Table = CurrentTable();
		const FLeeVoiceSubtitleRow* Line = Table ? FindLine(*Table, Selected) : nullptr;
		if (!Line) return;
		/** @brief 別のイベントや別の地点の順番は変えず、選択行と同じ再生グループだけを採番する。 */
		TArray<FName> Group = SortedLines(*Table);
		Group.RemoveAll([&](FName Name)
		{
			const FLeeVoiceSubtitleRow* Other = FindLine(*Table, Name);
			return Other->TriggerType != Line->TriggerType || Other->TargetId != Line->TargetId;
		});
		int32 Index = Group.IndexOfByKey(Selected);
		if (!Group.IsValidIndex(Index + Direction)) return;
		Group.Swap(Index, Index + Direction);
		ChangeTable(*Table, TEXT("调整组内台词顺序"), ETableChange::RowData, [&]
		{
			for (int32 Order = 0; Order < Group.Num(); ++Order)
			{
				Table->FindRow<FLeeVoiceSubtitleRow>(Group[Order], TEXT("LeeStageMedia"))->PlaybackOrder = Order;
			}
		});
	}

	/** @brief 選択行の音声と字幕を同じ起点から試聴する。 */
	void PreviewLine()
	{
		const UDataTable* Table = CurrentTable();
		if (const FLeeVoiceSubtitleRow* Line = Table ? FindLine(*Table, Selected) : nullptr)
		{
			Play(Line->VoiceSound);
			PreviewSegments = Line->Subtitles;
			PreviewStart = FPlatformTime::Seconds();
		}
	}

	/**
	 * @brief 試聴開始からの経過時間に対応する字幕を探す。
	 * @return 現在の話者と本文。表示区間外では空。
	 */
	FText PreviewText() const
	{
		double Elapsed = FPlatformTime::Seconds() - PreviewStart;
		for (const FLeeSubtitleSegment& Segment : PreviewSegments)
		{
			Elapsed -= FMath::Max(0.1f, Segment.DurationSeconds);
			if (Elapsed < 0)
				return Segment.SpeakerName.IsEmpty() ? Segment.SubtitleText :
					FText::Format(FText::FromString(TEXT("{0}　{1}")), Segment.SpeakerName, Segment.SubtitleText);
		}
		return FText::GetEmpty();
	}

	/**
	 * @brief 台詞の一覧と詳細編集を並べたページを構成する。
	 * @return 台詞編集ページの本体。
	 */
	TSharedRef<SWidget> Build() override;
};

/**
 * @brief テーブルの編集可否を確認し、一覧と選択行の編集欄を作り直す。
 * @return 台詞編集画面または編集できない理由の表示。
 */
TSharedRef<SWidget> SNarrativePage::Build()
{
	UDataTable* Table = CurrentTable();
	if (!Table)
	{
		if (Asset.Get() && Asset->IsA<UCompositeDataTable>())
		{
			return Label(TEXT("请通过游戏模式关联可直接编辑的叙事表。复合叙事表由它的源数据表生成。"));
		}
		return Label(TEXT("当前叙事表的行类型与台词面板不兼容。"));
	}

	if (Observed.Get() != Table)
	{
		Observed = Table;
		Table->OnDataTableChanged().AddSP(this, &SNarrativePage::OnTableChanged);
	}

	const FLeeVoiceSubtitleRow* SelectedLine = FindLine(*Table, Selected);
	if (!SelectedLine)
	{
		Selected = NAME_None;
	}
	SetDraft(*Table, SelectedLine);
	SelectedExcerpt.Reset();

	const TSharedRef<SScrollBox> List = SNew(SScrollBox)
		.OnUserScrolled_Lambda([this](float Offset) { LinesOffset = Offset; });
	List->SetScrollOffset(LinesOffset);
	const TArray<FName> Names = SortedLines(*Table);
	const FLeeVoiceSubtitleRow* Previous = nullptr;
	int32 SelectedIndex = INDEX_NONE;
	for (int32 Index = 0; Index < Names.Num(); ++Index)
	{
		const FName Name = Names[Index];
		const FLeeVoiceSubtitleRow* Line = FindLine(*Table, Name);
		if (!Previous || Previous->TriggerType != Line->TriggerType || Previous->TargetId != Line->TargetId)
		{
			const FString Target = Line->TargetId.IsNone() ? TEXT("通用") : Line->TargetId.ToString();
			List->AddSlot().Padding(3, 8, 3, 2)
			[
				Label(FString::Printf(TEXT("%s · %s"), TriggerName(Line->TriggerType), *Target))
			];
		}
		Previous = Line;
		const bool bSelected = Name == Selected;
		if (bSelected)
		{
			SelectedIndex = Index;
		}
		const FString Order = Line->PlaybackOrder >= 0
			? FString::FromInt(Line->PlaybackOrder) : TEXT("未设顺序");
		const FString Caption = FString::Printf(TEXT("%s%s　%s"),
			bSelected ? TEXT("已选　") : TEXT(""), *Name.ToString(), *Order);
		// 2026.12.11 李奕勋 startーーーーーーーーーーーーーーーーーーーーーーーーーーー
		// List->AddSlot().Padding(12, 1, 3, 1)[Action(Caption, [this, Name] { Select(Name); }, !bSelected)];
		const TSharedRef<STextBlock> Excerpt = SNew(STextBlock)
			.Text(SubtitleExcerpt(*Line)).OverflowPolicy(ETextOverflowPolicy::Ellipsis);
		const TSharedRef<SButton> Row = SNew(SButton)
			.OnClicked_Lambda([this, Name]
			{
				Select(Name);
				return FReply::Handled();
			})
			[
				SNew(SVerticalBox).Clipping(EWidgetClipping::ClipToBounds)
				+ SVerticalBox::Slot().AutoHeight()[Label(Caption)]
				+ SVerticalBox::Slot().AutoHeight()[Excerpt]
			];
		List->AddSlot().Padding(12, 1, 3, 1)[Row];
		if (bSelected)
		{
			SelectedExcerpt = Excerpt;
			if (bFocusNewSubtitle)
			{
				List->ScrollDescendantIntoView(Row);
			}
		}
		// 2026.12.11 李奕勋 endーーーーーーーーーーーーーーーーーーーーーーーーーーーー
	}

	if (Names.IsEmpty())
	{
		List->AddSlot().Padding(3)[Label(TEXT("叙事表为空。"))];
	}

	const auto CanMove = [&](int32 Direction)
	{
		const int32 NeighborIndex = SelectedIndex + Direction;
		if (!SelectedLine || !Names.IsValidIndex(NeighborIndex))
		{
			return false;
		}
		const FLeeVoiceSubtitleRow* Neighbor = FindLine(*Table, Names[NeighborIndex]);
		return Neighbor->TriggerType == SelectedLine->TriggerType && Neighbor->TargetId == SelectedLine->TargetId;
	};

	const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
	const TSharedRef<SHorizontalBox> LineActions = SNew(SHorizontalBox);
	AddButton(LineActions, Action(TEXT("新增"), [this] { AddLine(); }));
	AddButton(LineActions, Action(TEXT("移除"), [this] { RemoveLine(); }, SelectedLine != nullptr));
	AddButton(LineActions, Action(TEXT("上移"), [this] { MoveLine(-1); }, CanMove(-1)));
	AddButton(LineActions, Action(TEXT("下移"), [this] { MoveLine(1); }, CanMove(1)));
	Lines->AddSlot().AutoHeight()[LineActions];
	Lines->AddSlot().AutoHeight().Padding(3)[Label(TEXT("在同一事件和目标内调整台词顺序。"))];
	Lines->AddSlot().FillHeight(1)[List];

	const TSharedRef<SVerticalBox> Editor = SNew(SVerticalBox);
	if (SelectedLine)
	{
		const TSharedRef<SHorizontalBox> PreviewActions = SNew(SHorizontalBox);
		AddButton(PreviewActions, Action(TEXT("试听台词"), [this] { PreviewLine(); },
			SelectedLine->VoiceSound || !SelectedLine->Subtitles.IsEmpty()));
		AddButton(PreviewActions, Action(TEXT("停止"), [this] { Stop(); }));
		Editor->AddSlot().AutoHeight()[PreviewActions];
		Editor->AddSlot().AutoHeight().Padding(3)
		[
			SNew(STextBlock).Text(this, &SNarrativePage::PreviewText).AutoWrapText(true)
		];
		Editor->AddSlot().AutoHeight().Padding(3)
		[
			// 2026.12.11 李奕勋 startーーーーーーーーーーーーーーーーーーーーーーーーーーー
			// Label(TEXT("在 Subtitles 中添加或移除字幕段。拖动数组项调整字幕顺序，每段可设置显示时长。"))
			Label(TEXT("Enter 确认，Shift+Enter 换行。字幕段的增减、排序和时长在下方详情设置。"))
			// 2026.12.11 李奕勋 endーーーーーーーーーーーーーーーーーーーーーーーーーーーー
		];
		// 2026.12.11 李奕勋 startーーーーーーーーーーーーーーーーーーーーーーーーーーー
		// Editor->AddSlot().FillHeight(1).Padding(3)[Details->GetWidget().ToSharedRef()];
		Editor->AddSlot().FillHeight(1).Padding(3)
		[
			SNew(SSplitter).Orientation(Orient_Vertical)
			+ SSplitter::Slot().Value(0.52f)[BuildSubtitleEditors(*SelectedLine)]
			+ SSplitter::Slot().Value(0.48f)[Details->GetWidget().ToSharedRef()]
		];
		// 2026.12.11 李奕勋 endーーーーーーーーーーーーーーーーーーーーーーーーーーーー
	}
	else
	{
		Editor->AddSlot().AutoHeight().Padding(3)[Label(TEXT("选择左侧台词以编辑字幕和配音。"))];
	}

	return SNew(SSplitter)
		+ SSplitter::Slot().Value(0.42f)[Lines]
		+ SSplitter::Slot().Value(0.58f)[Editor];
}

/// @param Object 変更通知の発生元。
/// @param Property 変更対象のプロパティ。
/// @param Caption 表示する操作名。
/// @param ChangeType エディタへ通知する変更種別。
/// @param Change 変更通知の間に実行する書き換え処理。
/** @brief プロパティの変更を Undo と標準エディタに通知する。 */
void ChangeProperty(UObject& Object, FProperty& Property, const TCHAR* Caption,
	EPropertyChangeType::Type ChangeType, TFunctionRef<void()> Change)
{
	const FScopedTransaction Transaction(Text(Caption));
	Object.SetFlags(RF_Transactional);
	Object.Modify();
	Object.PreEditChange(&Property);
	Change();
	FPropertyChangedEvent Event(&Property, ChangeType);
	Object.PostEditChangeProperty(Event);
}

/**
 * @brief ライブラリで扱える音声アセットか調べる。
 * @param Sound 再生対象の音源。
 * @return Sound Wave または Sound Cue なら true。
 */
bool CanAddToLibrary(const USoundBase* Sound)
{
	return Sound && (Sound->IsA<USoundWave>() || Sound->IsA<USoundCue>());
}

/** @brief 楽曲ライブラリとステージ内の使用箇所を管理するページ。 */
class SMusicPage final : public SMediaPage
{
public:
	SLATE_BEGIN_ARGS(SMusicPage) {}
	SLATE_END_ARGS()

	/** @brief 楽曲設定と地点の変更を監視して楽曲ページを初期化する。 */
	void Construct(const FArguments&)
	{
		FCoreUObjectDelegates::OnObjectPropertyChanged.AddSP(this, &SMusicPage::OnPropertyChanged);
		GEditor->OnLevelActorListChanged().AddSP(this, &SMusicPage::OnActorListChanged);
		GEditor->OnLevelActorAdded().AddSP(this, &SMusicPage::OnActorChanged);
		GEditor->OnLevelActorDeleted().AddSP(this, &SMusicPage::OnActorChanged);
		Initialize();
	}

	/** @brief 楽曲ページで登録した変更通知を解除する。 */
	~SMusicPage() override
	{
		if (GEditor)
		{
			GEditor->OnLevelActorListChanged().RemoveAll(this);
			GEditor->OnLevelActorAdded().RemoveAll(this);
			GEditor->OnLevelActorDeleted().RemoveAll(this);
		}
		FCoreUObjectDelegates::OnObjectPropertyChanged.RemoveAll(this);
	}

private:
	/** @brief 楽曲を割り当てられるステージ内の箇所。 */
	enum class ESlot
	{
		/** @brief ステージ開始時の標準曲。 */
		StageStart,
		/** @brief 指定した地点で優先する楽曲。 */
		Checkpoint,
		/** @brief ステージクリア時の楽曲。 */
		StageClear
	};

	/** @brief 次に割り当てるライブラリ内の選択曲。 */
	TWeakObjectPtr<USoundBase> SelectedSound;
	/** @brief 音声アセットの選択メニューを開閉するボタン。 */
	TWeakPtr<SComboButton> AddTrackButton;
	/** @brief 楽曲一覧のスクロール位置。 */
	float TracksOffset = 0;
	/** @brief 割り当て一覧のスクロール位置。 */
	float SlotsOffset = 0;

	/**
	 * @brief 登攀設定からステージ音響アセットを参照する。
	 * @param Mode マップに適用される登攀ゲームモードの既定値。
	 * @return 割り当てられた音響設定。未設定なら nullptr。
	 */
	UObject* Resolve(const ALeeClimbGameMode* Mode) const override { return Mode ? Mode->GetStageAudioConfig() : nullptr; }
	/** @brief 選択曲と楽曲ページの状態を初期化する。 */
	void ResetSelection() override
	{
		SelectedSound.Reset();
		TracksOffset = 0;
		SlotsOffset = 0;
	}

	/**
	 * @brief 現在のマップで有効な音響設定を再確認する。
	 * @return 編集対象の設定。対象が変わっていれば nullptr。
	 */
	ULeeStageAudioConfig* CurrentConfig() const
	{
		return HasCurrentAsset() ? Cast<ULeeStageAudioConfig>(Asset.Get()) : nullptr;
	}

	/**
	 * @brief 音響設定や地点の変更を楽曲表示に反映する。
	 * @param Object 変更通知の発生元。
	 */
	void OnPropertyChanged(UObject* Object, FPropertyChangedEvent&)
	{
		const ALeeClimbCheckpoint* Checkpoint = Cast<ALeeClimbCheckpoint>(Object);
		if (Object == Asset.Get() || (Checkpoint && Checkpoint->GetWorld() == World.Get()))
		{
			bRefresh = true;
		}
	}

	/** @brief アクタ一覧の更新に合わせて割り当て欄を更新する。 */
	void OnActorListChanged() { bRefresh = true; }

	/**
	 * @brief 地点の追加や削除に応じて表示更新を予約する。
	 * @param Actor 編集対象のアクタ。
	 */
	void OnActorChanged(AActor* Actor)
	{
		if (Actor && Actor->IsA<ALeeClimbCheckpoint>() && Actor->GetWorld() == World.Get())
		{
			bRefresh = true;
		}
	}

	/** @brief 楽曲を追加するアセット選択メニューを閉じる。 */
	void ClosePicker()
	{
		if (const TSharedPtr<SComboButton> Button = AddTrackButton.Pin())
		{
			Button->SetIsOpen(false);
		}
	}

	/**
	 * @brief アセット選択の結果から音源を取得して登録する。
	 * @param Data 選択した音声のアセット情報。
	 */
	void AddPickedTrack(const FAssetData& Data)
	{
		if (HasCurrentAsset())
		{
			AddTrack(Cast<USoundBase>(Data.GetAsset()));
		}
	}

	/**
	 * @brief ライブラリで扱える音声を選択するメニューを構成する。
	 * @return 音源のアセット選択欄。
	 */
	TSharedRef<SWidget> CreatePicker()
	{
		const TArray<const UClass*> AllowedClasses{USoundWave::StaticClass(), USoundCue::StaticClass()};
		return PropertyCustomizationHelpers::MakeAssetPickerWithMenu(FAssetData(), false, AllowedClasses,
			TArray<UFactory*>(), FOnShouldFilterAsset(),
			FOnAssetSelected::CreateSP(this, &SMusicPage::AddPickedTrack),
			FSimpleDelegate::CreateSP(this, &SMusicPage::ClosePicker));
	}

	/**
	 * @brief 割り当てに使う曲を切り替える。
	 * @param Sound 再生対象の音源。
	 */
	void SelectSound(USoundBase* Sound)
	{
		if (SelectedSound.Get() != Sound)
		{
			Stop();
			SelectedSound = Sound;
			bRefresh = true;
		}
	}

	/**
	 * @brief 重複を避けてステージの楽曲ライブラリに音源を登録する。
	 * @param Sound 再生対象の音源。
	 */
	void AddTrack(USoundBase* Sound)
	{
		ULeeStageAudioConfig* Config = CurrentConfig();
		if (!Config || !CanAddToLibrary(Sound))
		{
			return;
		}
		if (!Config->MusicLibrary.Contains(Sound))
		{
			FArrayProperty* Property = FindFieldChecked<FArrayProperty>(ULeeStageAudioConfig::StaticClass(),
				GET_MEMBER_NAME_CHECKED(ULeeStageAudioConfig, MusicLibrary));
			ChangeProperty(*Config, *Property, TEXT("将曲目加入曲库"), EPropertyChangeType::ArrayAdd,
				[&] { Config->MusicLibrary.Add(Sound); });
		}
		SelectSound(Sound);
	}

	/** @brief 選択曲をステージの楽曲ライブラリから外す。 */
	void RemoveTrack()
	{
		ULeeStageAudioConfig* Config = CurrentConfig();
		USoundBase* Sound = SelectedSound.Get();
		if (!Config || !Sound || !Config->MusicLibrary.Contains(Sound))
		{
			return;
		}
		FArrayProperty* Property = FindFieldChecked<FArrayProperty>(ULeeStageAudioConfig::StaticClass(),
			GET_MEMBER_NAME_CHECKED(ULeeStageAudioConfig, MusicLibrary));
		ChangeProperty(*Config, *Property, TEXT("将曲目移出曲库"), EPropertyChangeType::ArrayRemove,
			[&] { Config->MusicLibrary.Remove(Sound); });
		SelectSound(nullptr);
	}

	/**
	 * @brief 開始時、地点到達時、クリア時のいずれかの曲を設定または解除する。
	 * @param Slot 曲を割り当てる箇所の種類。
	 * @param Checkpoint 地点専用の曲を扱う場合の対象地点。
	 * @param bClear 現在の割り当てを解除するか。
	 */
	void SetSlot(ESlot Slot, ALeeClimbCheckpoint* Checkpoint, bool bClear)
	{
		ULeeStageAudioConfig* Config = CurrentConfig();
		USoundBase* Sound = bClear ? nullptr : SelectedSound.Get();
		if (!Config || (!bClear && (!Sound || !Config->MusicLibrary.Contains(Sound))))
		{
			return;
		}

		UObject* Owner = Config;
		FName PropertyName;
		USoundBase* Existing = nullptr;
		switch (Slot)
		{
		case ESlot::StageStart:
			PropertyName = GET_MEMBER_NAME_CHECKED(ULeeStageAudioConfig, DefaultStageBgm);
			Existing = Config->DefaultStageBgm.Get();
			break;
		case ESlot::Checkpoint:
			if (!LeeCheckpointEditor::CanEdit(Checkpoint))
			{
				return;
			}
			Owner = Checkpoint;
			PropertyName = TEXT("CheckpointBgmOverride");
			Existing = Checkpoint->GetCheckpointBgmOverride();
			break;
		case ESlot::StageClear:
			PropertyName = GET_MEMBER_NAME_CHECKED(ULeeStageAudioConfig, StageClearBgm);
			Existing = Config->StageClearBgm.Get();
			break;
		}

		if (Existing != Sound)
		{
			FObjectProperty* Property = FindFieldChecked<FObjectProperty>(Owner->GetClass(), PropertyName);
			ChangeProperty(*Owner, *Property, bClear ? TEXT("清除流程配乐") : TEXT("分配流程配乐"),
				EPropertyChangeType::ValueSet, [&] { Property->SetObjectPropertyValue_InContainer(Owner, Sound); });
			Stop();
			bRefresh = true;
		}
	}

	/**
	 * @brief 割り当て先ごとの選曲、解除、試聴操作をまとめる。
	 * @param Caption 表示する操作名。
	 * @param Slot 曲を割り当てる箇所の種類。
	 * @param Sound 再生対象の音源。
	 * @param Checkpoint 地点専用の曲を扱う場合の対象地点。
	 * @return 一つの楽曲割り当て欄。
	 */
	TSharedRef<SWidget> BuildSlot(const FString& Caption, ESlot Slot, USoundBase* Sound,
		ALeeClimbCheckpoint* Checkpoint = nullptr)
	{
		const TWeakObjectPtr<ALeeClimbCheckpoint> WeakCheckpoint(Checkpoint);
		const TWeakObjectPtr<USoundBase> WeakSound(Sound);
		const bool bCanEdit = Slot != ESlot::Checkpoint || LeeCheckpointEditor::CanEdit(Checkpoint);
		const bool bAddExisting = CanAddToLibrary(Sound) && !CurrentConfig()->MusicLibrary.Contains(Sound);
		const TSharedRef<SHorizontalBox> Actions = SNew(SHorizontalBox);
		AddButton(Actions, Action(TEXT("分配所选曲目"),
			[this, Slot, WeakCheckpoint] { SetSlot(Slot, WeakCheckpoint.Get(), false); },
			bCanEdit && SelectedSound.IsValid() && SelectedSound.Get() != Sound));
		AddButton(Actions, Action(TEXT("清除"),
			[this, Slot, WeakCheckpoint] { SetSlot(Slot, WeakCheckpoint.Get(), true); }, bCanEdit && Sound));
		AddButton(Actions, Action(TEXT("试听"), [this, WeakSound] { Play(WeakSound.Get()); }, Sound != nullptr));
		if (bAddExisting)
		{
			AddButton(Actions, Action(TEXT("加入曲库"), [this, WeakSound] { AddTrack(WeakSound.Get()); }));
		}
		const FString Track = Sound ? Sound->GetName() : TEXT("未配置");
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(2)[Label(Caption)]
			+ SVerticalBox::Slot().AutoHeight().Padding(2, 0)
			[
				SNew(STextBlock).Text(Text(Track)).AutoWrapText(true)
					.ToolTipText(Text(Sound ? Sound->GetPathName() : FString()))
			]
			+ SVerticalBox::Slot().AutoHeight()[Actions];
	}

	/**
	 * @brief 利用できる曲とステージ内の割り当て先を並べる。
	 * @return 楽曲編集画面または設定不足の説明。
	 */
	TSharedRef<SWidget> Build() override
	{
		ULeeStageAudioConfig* Config = CurrentConfig();
		if (!Config)
		{
			return Label(TEXT("当前音频配置无法编辑。"));
		}
		if (!Config->MusicLibrary.Contains(SelectedSound.Get()))
		{
			SelectedSound.Reset();
		}

		TSharedPtr<SComboButton> Picker;
		const TSharedRef<SHorizontalBox> LibraryActions = SNew(SHorizontalBox);
		AddButton(LibraryActions, SAssignNew(Picker, SComboButton)
			.OnGetMenuContent(this, &SMusicPage::CreatePicker)
			.ButtonContent()[Label(TEXT("添加曲目"))]);
		AddTrackButton = Picker;
		AddButton(LibraryActions, Action(TEXT("试听"), [this] { Play(SelectedSound.Get()); }, SelectedSound.IsValid()));
		AddButton(LibraryActions, Action(TEXT("停止"), [this] { Stop(); }));
		AddButton(LibraryActions, Action(TEXT("移出曲库"), [this] { RemoveTrack(); }, SelectedSound.IsValid()));

		const TSharedRef<SScrollBox> Tracks = SNew(SScrollBox)
			.OnUserScrolled_Lambda([this](float Offset) { TracksOffset = Offset; });
		Tracks->SetScrollOffset(TracksOffset);
		TSet<USoundBase*> Listed;
		for (USoundBase* Sound : Config->MusicLibrary)
		{
			if (!Sound || Listed.Contains(Sound))
			{
				continue;
			}
			Listed.Add(Sound);
			const bool bSelected = SelectedSound.Get() == Sound;
			const TWeakObjectPtr<USoundBase> WeakSound(Sound);
			Tracks->AddSlot().Padding(2)
			[
				SNew(SButton)
				.Text(Text((bSelected ? FString(TEXT("已选　")) : FString()) + Sound->GetName()))
				.ToolTipText(Text(Sound->GetPathName()))
				.IsEnabled(!bSelected)
				.OnClicked_Lambda([this, WeakSound]
				{
					SelectSound(WeakSound.Get());
					return FReply::Handled();
				})
			];
		}
		if (Listed.IsEmpty())
		{
			Tracks->AddSlot().Padding(2)[Label(TEXT("曲库为空。"))];
		}

		TArray<ALeeClimbCheckpoint*> Checkpoints;
		for (TActorIterator<ALeeClimbCheckpoint> It(World.Get()); It; ++It)
		{
			Checkpoints.Add(*It);
		}
		Checkpoints.Sort([](const ALeeClimbCheckpoint& A, const ALeeClimbCheckpoint& B)
		{
			if (A.GetCheckpointOrder() != B.GetCheckpointOrder())
			{
				return A.GetCheckpointOrder() < B.GetCheckpointOrder();
			}
			if (A.GetCheckpointId() != B.GetCheckpointId())
			{
				return A.GetCheckpointId().LexicalLess(B.GetCheckpointId());
			}
			return A.GetPathName() < B.GetPathName();
		});

		const TSharedRef<SScrollBox> Slots = SNew(SScrollBox)
			.OnUserScrolled_Lambda([this](float Offset) { SlotsOffset = Offset; });
		Slots->SetScrollOffset(SlotsOffset);
		Slots->AddSlot().Padding(3, 6)[BuildSlot(TEXT("关卡开场"), ESlot::StageStart, Config->DefaultStageBgm.Get())];
		for (ALeeClimbCheckpoint* Checkpoint : Checkpoints)
		{
			const FName Id = Checkpoint->GetCheckpointId();
			const FString Label = Id.IsNone() ? Checkpoint->GetActorLabel() : Id.ToString();
			const FString Caption = FString::Printf(TEXT("检查点 %d · %s"), Checkpoint->GetCheckpointOrder(), *Label);
			Slots->AddSlot().Padding(3, 6)
			[
				BuildSlot(Caption, ESlot::Checkpoint, Checkpoint->GetCheckpointBgmOverride(), Checkpoint)
			];
		}
		Slots->AddSlot().Padding(3, 6)[BuildSlot(TEXT("关卡通关"), ESlot::StageClear, Config->StageClearBgm.Get())];

		return SNew(SSplitter)
			+ SSplitter::Slot().Value(0.44f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[LibraryActions]
				+ SVerticalBox::Slot().AutoHeight().Padding(3)[Label(TEXT("曲库接受 Sound Wave 和 Sound Cue。播放分配在右侧流程中编辑。"))]
				+ SVerticalBox::Slot().FillHeight(1)[Tracks]
			]
			+ SSplitter::Slot().Value(0.56f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(3)[Label(TEXT("先选曲目，再将它分配到对应流程。"))]
				+ SVerticalBox::Slot().FillHeight(1)[Slots]
			];
	}
};
}

/** @brief 台詞編集用のページを生成する。 */
TSharedRef<SWidget> CreateLeeNarrativePanel()
{
	return SNew(LeeStageMedia::SNarrativePage);
}

/** @brief 楽曲編集用のページを生成する。 */
TSharedRef<SWidget> CreateLeeMusicPanel()
{
	return SNew(LeeStageMedia::SMusicPage);
}
// 2026.12.18 李奕勋 end
