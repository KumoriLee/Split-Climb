// 2026.12.18 李奕勋 start
#include "Lee/SLeeRockLibrary.h"

#include "Lee/LeeMapEditorTool.h"
// 2026.12.11 Lee start
#include "Lee/LeeMeshKind.h"
// 2026.12.11 Lee end

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetThumbnail.h"
#include "ContentBrowserModule.h"
#include "DragAndDrop/AssetDragDropOp.h"
#include "Editor.h"
#include "Engine/StaticMesh.h"
#include "HAL/FileManager.h"
#include "IContentBrowserSingleton.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "PropertyCustomizationHelpers.h"
#include "Subsystems/AssetEditorSubsystem.h"
// 2026.12.11 Lee start
#include "Framework/Commands/UIAction.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Widgets/Input/SComboButton.h"
// 2026.12.11 Lee end
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/STableRow.h"

#define LOCTEXT_NAMESPACE "LeeRockLibrary"

namespace
{
	/** @brief 個人用の素材一覧を保存する設定セクション。 */
	const TCHAR* const LibrarySection = TEXT("RockLibrary");
	/** @brief 登録順に素材パスを保存する配列キー。 */
	const TCHAR* const AssetPathsKey = TEXT("AssetPaths");
	/** @brief 初回起動と意図的に空にした一覧を区別するキー。 */
	const TCHAR* const InitializedKey = TEXT("Initialized");

	/** @brief 未解決のパスも一覧に残せる素材行。 */
	struct FRockRow
	{
		/** @brief 保存対象となるアセットのパス。 */
		FString Path;
		/** @brief 一覧に表示するメッシュ名。 */
		FString Name;
		/** @brief ドラッグ時などに使用するアセット情報。 */
		FAssetData Asset;
		/** @brief 解決できた素材のプレビュー画像。 */
		TSharedPtr<FAssetThumbnail> Thumbnail;
	};

	using FRockRowPtr = TSharedPtr<FRockRow>;

	/** @brief 保存済みのメッシュ参照と一覧操作を管理する。 */
	class SLeeRockLibrary : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SLeeRockLibrary) {}
		SLATE_END_ARGS()

		/**
		 * @brief 保存したパスを読み込み、検索・登録・分類操作を備えた素材一覧を構築する。
		 * @param InArgs ウィジェット構築時の引数。
		 * @param InTool 配置状態を共有する編集ツール。
		 */
		void Construct(const FArguments& InArgs, const TSharedRef<FLeeMapEditorTool>& InTool)
		{
			Tool = InTool;
			ThumbnailPool = MakeShared<FAssetThumbnailPool>(128);
			ConfigPath = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Config"), TEXT("SplitClimbRockLibrary.ini"));

			FConfigFile Config;
			if (IFileManager::Get().FileExists(*ConfigPath))
			{
				Config.Read(ConfigPath);
			}
			TArray<FString> Paths;
			bool bInitialized = false;
			Config.GetBool(LibrarySection, InitializedKey, bInitialized);
			if (bInitialized)
			{
				Config.GetArray(LibrarySection, AssetPathsKey, Paths);
			}
			else
			{
				for (const FLeeRockAssetEntry& Entry : FLeeMapEditorTool::GetRockEntries())
				{
					Paths.Add(Entry.AssetPath);
				}
			}
			for (const FString& Path : Paths)
			{
				if (!Path.IsEmpty())
				{
					Rows.Add(MakeRow(Path));
				}
			}

			ChildSlot
			[
				SNew(SVerticalBox)
				// 2026.12.11 Lee start
				// 未登録メッシュの既定分類コンボを上部へ常駐表示する
				+ SVerticalBox::Slot().AutoHeight().Padding(10, 8, 10, 0)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("DefaultKindLabel", "未映射网格默认分类："))
						.ToolTipText(LOCTEXT("DefaultKindTip", "未单独指定分类的静态网格拖入视口时自动采用此分类（保存在 Config/DefaultSplitClimbMapEditor.ini）"))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SComboButton)
						.ContentPadding(FMargin(8, 2))
						.ButtonContent()
						[
							SNew(STextBlock)
							.Text_Lambda([] { return LeeMeshKind::GetKindDisplayName(LeeMeshKind::GetDefaultKind()); })
						]
						.OnGetMenuContent(this, &SLeeRockLibrary::MakeDefaultKindMenu)
					]
				]
				// 2026.12.11 Lee end
				+ SVerticalBox::Slot().AutoHeight().Padding(10, 8)
				[
					SNew(SSearchBox)
					.HintText(LOCTEXT("Search", "搜索素材名称或路径"))
					.OnTextChanged(this, &SLeeRockLibrary::FilterChanged)
				]
				+ SVerticalBox::Slot().FillHeight(1).Padding(10, 0)
				[
					SNew(SBox).MinDesiredHeight(160)
					[
						SAssignNew(List, SListView<FRockRowPtr>)
						.ListItemsSource(&VisibleRows)
						.SelectionMode(ESelectionMode::Single)
						.OnGenerateRow(this, &SLeeRockLibrary::GenerateRow)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(10, 8, 10, 4)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1)
					[
						SNew(SObjectPropertyEntryBox)
						.AllowedClass(UStaticMesh::StaticClass())
						.ObjectPath_Lambda([this] { return Candidate.IsValid() ? Candidate.GetObjectPathString() : FString(); })
						.OnObjectChanged(this, &SLeeRockLibrary::CandidateChanged)
						.DisplayUseSelected(false)
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(6, 0, 0, 0)
					[
						SNew(SButton).Text(LOCTEXT("UseBrowserSelection", "取内容浏览器选中项"))
						.OnClicked(this, &SLeeRockLibrary::PickBrowserSelection)
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(10, 0)
				[
					SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(6, 4))
					+ SWrapBox::Slot()
					[
						SNew(SButton).Text(LOCTEXT("Add", "添加到列表"))
						.IsEnabled_Lambda([this] { return Candidate.IsValid(); })
						.OnClicked(this, &SLeeRockLibrary::AddMesh)
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton).Text(LOCTEXT("Replace", "替换所选"))
						.IsEnabled_Lambda([this] { return Candidate.IsValid() && Selected().IsValid(); })
						.OnClicked(this, &SLeeRockLibrary::ReplaceMesh)
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton).Text(LOCTEXT("Remove", "移出列表"))
						.ToolTipText(LOCTEXT("RemoveTip", "移除这条素材引用"))
						.IsEnabled_Lambda([this] { return Selected().IsValid(); })
						.OnClicked(this, &SLeeRockLibrary::RemoveMesh)
					]
					+ SWrapBox::Slot()
					[
						SNew(SButton).Text(LOCTEXT("Edit", "编辑原资产"))
						.IsEnabled_Lambda([this] { return CanUseSelection(); })
						.OnClicked(this, &SLeeRockLibrary::OpenMesh)
					]
					// 2026.12.10 Lee start
					// 普通岩体は一覧行からビューポートへ直接ドラッグ配置する原生フローへ一本化したため、
					// 主パネルの岩体モードへ送る「用于摆放」ボタンを廃止する。元のコードは消さない
					//+ SWrapBox::Slot()
					//[
					//	SNew(SButton).Text(LOCTEXT("Use", "用于摆放"))
					//	.IsEnabled_Lambda([this] { return CanUseSelection(); })
					//	.OnClicked(this, &SLeeRockLibrary::UseMesh)
					//]
					// 2026.12.10 Lee end
					// 2026.12.05 李奕勋 start
					+ SWrapBox::Slot()
					[
						SNew(SButton).Text(LOCTEXT("UseAsDecoration", "用于装饰摆放"))
						.ToolTipText(LOCTEXT("UseAsDecorationTip", "将所选静态网格设为无碰撞装饰模型（不可布置抓点）并切换到装饰模型模式"))
						.IsEnabled_Lambda([this] { return CanUseSelection(); })
						.OnClicked(this, &SLeeRockLibrary::UseMeshAsDecoration)
					]
					// 2026.12.05 李奕勋 end
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(10, 6, 10, 8)
				[
					SNew(STextBlock).AutoWrapText(true)
					.Text_Lambda([this] { return Status; })
				]
				// 2026.12.10 Lee start
				+ SVerticalBox::Slot().AutoHeight().Padding(10, 0, 10, 8)
				[
					SNew(STextBlock)
					.AutoWrapText(true)
					.ColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.6f, 0.6f)))
					// 2026.12.11 Lee start
					// 行ごとの分類マッピングと自動属性付与に合わせて案内文を更新する。元のコードは消さない
					//.Text(LOCTEXT("DragHint", "提示：直接拖动列表项到关卡视口可摆放普通岩体；若需无碰撞装饰模型，选中后点「用于装饰摆放」。"))
					.Text(LOCTEXT("DragHintWithKind", "提示：直接拖动列表项到关卡视口，将自动按该行分类写入标签与默认玩家碰撞；若需贴面附着摆放装饰，选中后点「用于装饰摆放」。"))
					// 2026.12.11 Lee end
				]
				// 2026.12.10 Lee end
			];
			RefreshList();
			IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
			if (Registry.IsLoadingAssets())
			{
				Registry.OnFilesLoaded().AddSP(this, &SLeeRockLibrary::ResolveMissingRows);
			}
		}

	private:
		/** @brief 起動中に復元されたタブの未解決参照を再確認する。 */
		void ResolveMissingRows()
		{
			for (FRockRowPtr& Row : Rows)
			{
				if (!Row->Thumbnail)
				{
					Row = MakeRow(Row->Path);
				}
			}
			RefreshList();
		}

		/// @param Path 登録したメッシュのアセットパス。
		/// @return 参照が解決できない場合も元のパスを保持する行。
		/** @brief パスを解決し、未解決の場合は再指定できる行を生成する。 */
		FRockRowPtr MakeRow(const FString& Path) const
		{
			FRockRowPtr Row = MakeShared<FRockRow>();
			Row->Path = Path;
			const FSoftObjectPath SoftPath(Path);
			Row->Name = SoftPath.GetAssetName();
			const FAssetRegistryModule& Registry =
				FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
			Row->Asset = Registry.Get().GetAssetByObjectPath(SoftPath);
			if (Row->Asset.AssetClassPath == UStaticMesh::StaticClass()->GetClassPathName())
			{
				Row->Thumbnail = MakeShared<FAssetThumbnail>(Row->Asset, 64, 64, ThumbnailPool);
			}
			return Row;
		}

		/**
		 * @brief ドラッグ配置と分類変更に対応する素材行を組み立てる。
		 * @param Row 操作対象の素材行。
		 * @param Owner 行を表示する親リスト。
		 * @return 一覧の一行分の表示と操作。
		 */
		TSharedRef<ITableRow> GenerateRow(FRockRowPtr Row, const TSharedRef<STableViewBase>& Owner)
		{
			const FText Name = FText::FromString(Row->Name.IsEmpty() ? Row->Path : Row->Name);
			return SNew(STableRow<FRockRowPtr>, Owner)
				.ToolTipText(FText::FromString(Row->Path))
				.OnDragDetected_Lambda([Row](const FGeometry&, const FPointerEvent& Event)
				{
					if (Row->Thumbnail && Event.IsMouseButtonDown(EKeys::LeftMouseButton))
					{
						return FReply::Handled().BeginDragDrop(FAssetDragDropOp::New(Row->Asset));
					}
					return FReply::Unhandled();
				})
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(4)
					[
						SNew(SBox).WidthOverride(64).HeightOverride(64)
						[
							Row->Thumbnail ? Row->Thumbnail->MakeThumbnailWidget() : SNullWidget::NullWidget
						]
					]
					+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(6, 2)
					[
						SNew(STextBlock)
						.Text(Row->Thumbnail ? Name : FText::Format(LOCTEXT("Missing", "{0}（素材不可用）"), Name))
						.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
					]
					// 2026.12.11 Lee start
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 2)
					[
						SNew(SComboButton)
						.ContentPadding(FMargin(8, 2))
						.ToolTipText_Lambda([Row]
						{
							const FSoftObjectPath SoftPath(Row->Path);
							return LeeMeshKind::HasExplicitMeshKind(SoftPath)
								? LOCTEXT("RowKindMappedTip", "已保存在项目共享分类映射（同时显示在「放置 Actor」对应分组）")
								: LOCTEXT("RowKindFallbackTip", "当前沿用未映射网格默认分类；选择一项后将写入项目共享映射并加入「放置 Actor」分组");
						})
						.ButtonContent()
						[
							SNew(STextBlock)
							.Text_Lambda([Row]
							{
								const FSoftObjectPath SoftPath(Row->Path);
								LeeMeshKind::EKind ExplicitKind = LeeMeshKind::EKind::Wall;
								if (LeeMeshKind::HasExplicitMeshKind(SoftPath, &ExplicitKind))
								{
									return LeeMeshKind::GetKindDisplayName(ExplicitKind);
								}
								return FText::Format(
									LOCTEXT("RowKindDefaultFmt", "{0}（默认）"),
									LeeMeshKind::GetKindDisplayName(LeeMeshKind::GetDefaultKind()));
							})
						]
						.OnGetMenuContent_Lambda([this, Row]
						{
							return MakeRowKindMenu(Row);
						})
					]
					// 2026.12.11 Lee end
				];
		}

		/**
		 * @brief 登録または差し替えに使う候補を更新する。
		 * @param Asset 登録候補のアセット情報。
		 */
		void CandidateChanged(const FAssetData& Asset)
		{
			Candidate = Asset;
		}

		/// @return 入力の処理結果を Slate に返す応答。
		/** @brief コンテンツブラウザで選択した単一メッシュを候補にする。 */
		FReply PickBrowserSelection()
		{
			// 2026.12.10 Lee start
			// 主パネルと共通の FLeeMapEditorTool::TryGetSelectedContentBrowserStaticMesh を使用する。元のコードは消さない
			//TArray<FAssetData> Assets;
			//FModuleManager::LoadModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser"))
			//	.Get().GetSelectedAssets(Assets);
			//if (Assets.Num() == 1 && Assets[0].AssetClassPath == UStaticMesh::StaticClass()->GetClassPathName())
			//{
			//	CandidateChanged(Assets[0]);
			//}
			FAssetData SelectedAsset;
			if (FLeeMapEditorTool::TryGetSelectedContentBrowserStaticMesh(SelectedAsset))
			{
				CandidateChanged(SelectedAsset);
			}
			// 2026.12.10 Lee end
			else
			{
				Status = LOCTEXT("BrowserSelectionRequired", "请在内容浏览器中选中一个静态网格");
			}
			return FReply::Handled();
		}

		/**
		 * @brief 検索語を更新して表示行を絞り込む。
		 * @param Text 絞り込みに使う検索文字列。
		 */
		void FilterChanged(const FText& Text)
		{
			Filter = Text.ToString();
			RefreshList();
		}

		/** @brief 保存順を保ったままパスに検索語を含む行を再表示する。 */
		void RefreshList()
		{
			VisibleRows = Rows.FilterByPredicate([this](const FRockRowPtr& Row)
			{
				return Row->Path.Contains(Filter, ESearchCase::IgnoreCase);
			});
			if (const FRockRowPtr Row = Selected(); Row && !VisibleRows.Contains(Row))
			{
				List->ClearSelection();
			}
			List->RequestListRefresh();
			Status = FText::Format(LOCTEXT("Count", "显示 {0} / {1} 项"), VisibleRows.Num(), Rows.Num());
		}

		/**
		 * @brief 素材一覧の現在の選択を調べる。
		 * @return 選択中の先頭行。未選択なら nullptr。
		 */
		FRockRowPtr Selected() const
		{
			const TArray<FRockRowPtr> SelectedItems = List->GetSelectedItems();
			return SelectedItems.IsEmpty() ? nullptr : SelectedItems[0];
		}

		/**
		 * @brief 選択行の素材を表示や配置に使用できるか調べる。
		 * @return 選択行とサムネイルが有効なら true。
		 */
		bool CanUseSelection() const
		{
			const FRockRowPtr Row = Selected();
			return Row && Row->Thumbnail.IsValid();
		}

		/// @param NextRows 変更後の登録順で並べた素材行。
		/// @param SelectAfterSave 保存成功後に選択する行。未指定なら選択しない。
		/** @brief 成功した保存だけを一覧へ反映する。 */
		void SaveRows(TArray<FRockRowPtr> NextRows, const FRockRowPtr& SelectAfterSave = nullptr)
		{
			TArray<FString> Paths;
			for (const FRockRowPtr& Row : NextRows)
			{
				Paths.Add(Row->Path);
			}
			FConfigFile Config;
			Config.SetBool(LibrarySection, InitializedKey, true);
			Config.SetArray(LibrarySection, AssetPathsKey, Paths);
			IFileManager::Get().MakeDirectory(*FPaths::GetPath(ConfigPath), true);
			if (!Config.Write(ConfigPath, false))
			{
				Status = LOCTEXT("SaveFailed", "无法保存本地素材列表");
				return;
			}

			Rows = MoveTemp(NextRows);
			RefreshList();
			if (SelectAfterSave && VisibleRows.Contains(SelectAfterSave))
			{
				List->SetSelection(SelectAfterSave);
				List->RequestScrollIntoView(SelectAfterSave);
			}
		}

		/**
		 * @brief 候補を素材一覧の末尾へ追加する。
		 * @return 入力の処理結果を Slate に返す応答。
		 */
		FReply AddMesh() { return StoreCandidate(INDEX_NONE); }
		/**
		 * @brief 選択行を現在の候補に差し替える。
		 * @return 入力の処理結果を Slate に返す応答。
		 */
		FReply ReplaceMesh() { return StoreCandidate(Rows.IndexOfByKey(Selected())); }

		/**
		 * @brief 重複や無効な候補を除外し、一覧の変更を保存する。
		 * @param ReplaceIndex 置換する行の添字。INDEX_NONE なら追加。
		 * @return 入力の処理結果を Slate に返す応答。
		 */
		FReply StoreCandidate(int32 ReplaceIndex)
		{
			const FString Path = Candidate.GetObjectPathString();
			if (!Candidate.IsValid() || Candidate.AssetClassPath != UStaticMesh::StaticClass()->GetClassPathName())
			{
				Status = LOCTEXT("PickMesh", "请选择一个静态网格");
				return FReply::Handled();
			}
			if (Rows.ContainsByPredicate([&Path](const FRockRowPtr& Row) { return Row->Path.Equals(Path, ESearchCase::IgnoreCase); }))
			{
				Status = LOCTEXT("Duplicate", "该网格已在素材列表中");
				return FReply::Handled();
			}

			TArray<FRockRowPtr> NextRows = Rows;
			const FRockRowPtr NewRow = MakeRow(Path);
			if (NextRows.IsValidIndex(ReplaceIndex))
			{
				NextRows[ReplaceIndex] = NewRow;
			}
			else
			{
				NextRows.Add(NewRow);
			}
			SaveRows(MoveTemp(NextRows), NewRow);
			return FReply::Handled();
		}

		/**
		 * @brief 選択した登録を素材一覧から外す。
		 * @return 入力の処理結果を Slate に返す応答。
		 */
		FReply RemoveMesh()
		{
			if (const FRockRowPtr Row = Selected())
			{
				TArray<FRockRowPtr> NextRows = Rows;
				NextRows.RemoveSingle(Row);
				SaveRows(MoveTemp(NextRows));
			}
			return FReply::Handled();
		}

		/**
		 * @brief 選択行のメッシュをアセットエディタで開く。
		 * @return 入力の処理結果を Slate に返す応答。
		 */
		FReply OpenMesh()
		{
			if (const FRockRowPtr Row = Selected(); Row && GEditor)
			{
				if (UAssetEditorSubsystem* AssetEditor = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>())
				{
					if (UObject* Asset = Row->Asset.GetAsset(); Asset && AssetEditor->OpenEditorForAsset(Asset))
					{
						return FReply::Handled();
					}
				}
			}
			Status = LOCTEXT("OpenFailed", "无法打开该静态网格");
			return FReply::Handled();
		}

		// 2026.12.10 Lee start
		// 普通岩体配置モード廃止に伴い未使用。元のコードは消さない
		//FReply UseMesh()
		//{
		//	if (const FRockRowPtr Row = Selected(); Row && Cast<UStaticMesh>(Row->Asset.GetAsset()))
		//	{
		//		Tool->SetPlacementKind(LeeMapEditor::ELeePlacementKind::Rock);
		//		Tool->SetRockMesh({ FText::GetEmpty(), Row->Path, Row->Name, false });
		//		Status = FText::Format(LOCTEXT("Using", "已选用 {0}。在抓点布置面板启用视口工具后即可摆放。"),
		//			FText::FromString(Row->Name));
		//	}
		//	else
		//	{
		//		Status = LOCTEXT("UseFailed", "无法加载该静态网格");
		//	}
		//	return FReply::Handled();
		//}
		// 2026.12.10 Lee end

		// 2026.12.05 李奕勋 start
		/**
		 * @brief 選択中の静的メッシュを無衝突の装飾モデルに設定し、装飾配置モードへ切り替える。
		 * @return Slate イベント処理結果
		 */
		FReply UseMeshAsDecoration()
		{
			const FRockRowPtr Row = Selected();
			UStaticMesh* Mesh = Row ? Cast<UStaticMesh>(Row->Asset.GetAsset()) : nullptr;
			if (Mesh && Tool.IsValid())
			{
				Tool->SetPlacementKind(LeeMapEditor::ELeePlacementKind::Decoration);
				Tool->SetDecorationMesh(Mesh);
				Status = FText::Format(
					LOCTEXT("UsingAsDecoration", "已选用 {0} 作为装饰模型（无碰撞，不可布置抓点）。在抓点布置面板启用视口工具后即可摆放。"),
					FText::FromString(Row->Name));
			}
			else
			{
				Status = LOCTEXT("UseDecorationFailed", "无法加载该静态网格");
			}
			return FReply::Handled();
		}
		// 2026.12.05 李奕勋 end

		// 2026.12.11 Lee start
		/// @return 既定分類を選択するメニュー。
		/** @brief 未登録メッシュの既定分類メニューを生成する。 */
		TSharedRef<SWidget> MakeDefaultKindMenu()
		{
			FMenuBuilder MenuBuilder(/*bInShouldCloseWindowAfterMenuSelection*/ true, nullptr);
			const LeeMeshKind::EKind Kinds[] = {
				LeeMeshKind::EKind::Platform,
				LeeMeshKind::EKind::Wall,
				LeeMeshKind::EKind::Hold,
				LeeMeshKind::EKind::Decoration
			};
			for (const LeeMeshKind::EKind Kind : Kinds)
			{
				const FText Label = LeeMeshKind::GetKindDisplayName(Kind);
				MenuBuilder.AddMenuEntry(
					Label,
					Label,
					FSlateIcon(),
					FUIAction(FExecuteAction::CreateLambda([this, Kind, Label]
					{
						if (LeeMeshKind::SetDefaultKind(Kind))
						{
							Status = FText::Format(LOCTEXT("DefaultKindSaved", "未映射网格默认分类已设为「{0}」"), Label);
						}
						else
						{
							Status = LOCTEXT("DefaultKindSaveFailed", "无法写入项目分类映射配置文件");
						}
					})));
			}
			return MenuBuilder.MakeWidget();
		}

		/// @param Row 操作対象の素材行。
		/// @return 指定した行の分類メニュー。
		/** @brief 素材行ごとの分類選択メニューを生成する。 */
		TSharedRef<SWidget> MakeRowKindMenu(const FRockRowPtr& Row)
		{
			FMenuBuilder MenuBuilder(/*bInShouldCloseWindowAfterMenuSelection*/ true, nullptr);
			if (!Row.IsValid())
			{
				return MenuBuilder.MakeWidget();
			}

			const LeeMeshKind::EKind Kinds[] = {
				LeeMeshKind::EKind::Platform,
				LeeMeshKind::EKind::Wall,
				LeeMeshKind::EKind::Hold,
				LeeMeshKind::EKind::Decoration
			};
			for (const LeeMeshKind::EKind Kind : Kinds)
			{
				const FText Label = LeeMeshKind::GetKindDisplayName(Kind);
				MenuBuilder.AddMenuEntry(
					Label,
					Label,
					FSlateIcon(),
					FUIAction(FExecuteAction::CreateLambda([this, Row, Kind, Label]
					{
						if (LeeMeshKind::SetMeshKind(FSoftObjectPath(Row->Path), Kind))
						{
							Status = FText::Format(
								LOCTEXT("RowKindSaved", "已将 {0} 设为「{1}」（「放置 Actor」分组已同步更新）"),
								FText::FromString(Row->Name),
								Label);
						}
						else
						{
							Status = LOCTEXT("RowKindSaveFailed", "无法保存网格分类映射");
						}
					})));
			}
			return MenuBuilder.MakeWidget();
		}
		// 2026.12.11 Lee end

		/** @brief 装飾配置の対象を受け渡す共有ツール。 */
		TSharedPtr<FLeeMapEditorTool> Tool;
		/** @brief 素材一覧の縮小画像を管理する共有プール。 */
		TSharedPtr<FAssetThumbnailPool> ThumbnailPool;
		/** @brief 検索条件にかかわらず保持する登録順の全行。 */
		TArray<FRockRowPtr> Rows;
		/** @brief 検索条件を満たして一覧に表示する行。 */
		TArray<FRockRowPtr> VisibleRows;
		/** @brief 選択と行の再描画を管理するリスト。 */
		TSharedPtr<SListView<FRockRowPtr>> List;
		/** @brief プロジェクトの保存領域にある個人用設定ファイル。 */
		FString ConfigPath;
		/** @brief パスの部分一致検索に使う文字列。 */
		FString Filter;
		/** @brief 追加または置換の対象となるアセット。 */
		FAssetData Candidate;
		/** @brief 直近の操作結果や入力エラーの表示文。 */
		FText Status;
	};
}

/** @brief 共有ツールに接続した岩壁素材の選択画面を生成する。 */
TSharedRef<SWidget> MakeLeeRockLibrary(const TSharedRef<FLeeMapEditorTool>& Tool)
{
	return SNew(SLeeRockLibrary, Tool);
}

#undef LOCTEXT_NAMESPACE
// 2026.12.18 李奕勋 end
