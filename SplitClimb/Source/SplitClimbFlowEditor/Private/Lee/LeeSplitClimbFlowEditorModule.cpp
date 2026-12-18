// 2026.12.18 李奕勋 start
#include "CoreMinimal.h"
#include "Editor.h"
#include "EditorModeRegistry.h"
#include "Framework/Docking/TabManager.h"
#include "HAL/IConsoleManager.h"
#include "Lee/LeeCheckpointPlacementMode.h"
#include "Lee/SLeeCheckpointPanel.h"
#include "Lee/SLeeStageMediaPanel.h"
#include "Modules/ModuleManager.h"
#include "ToolMenus.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"

#define LOCTEXT_NAMESPACE "SplitClimbFlowEditor"

namespace
{
	/** @brief ステージ進行編集タブの登録名。 */
	const FName FlowTabId(TEXT("LeeStageFlow"));

	/** @brief 同じタブ内で切り替える編集ページ。 */
	enum class EFlowPage : uint8
	{
		/** @brief チェックポイントと各領域の配置・検証。 */
		Checkpoints,
		/** @brief 台詞と字幕の編集。 */
		Narrative,
		/** @brief 楽曲ライブラリと割り当ての編集。 */
		Music
	};

	/** @brief 選んだページだけを表示し、ページ変更時に試聴と配置を終了する。 */
	class SLeeStageFlow final : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SLeeStageFlow) {}
		SLATE_END_ARGS()

		/** @brief 三つの編集ページの切替ボタンを作り、マップ変更を監視する。 */
		void Construct(const FArguments&)
		{
			ChildSlot
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(8, 5)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 5, 0)
					[
						MakePageButton(LOCTEXT("Checkpoints", "检查点"), EFlowPage::Checkpoints)
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 5, 0)
					[
						MakePageButton(LOCTEXT("Narrative", "台词库"), EFlowPage::Narrative)
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						MakePageButton(LOCTEXT("Music", "曲库"), EFlowPage::Music)
					]
				]
				+ SVerticalBox::Slot().FillHeight(1.0f)
				[
					SAssignNew(PageContent, SBox)
				]
			];

			FEditorDelegates::MapChange.AddSP(this, &SLeeStageFlow::OnMapChange);
			ShowPage();
		}

		/** @brief パネルの破棄時にマップ変更の購読を解除する。 */
		virtual ~SLeeStageFlow() override
		{
			FEditorDelegates::MapChange.RemoveAll(this);
		}

		/** @brief マップ変更中の再構築を避け、次の更新で開いていたページを作り直す。 */
		virtual void Tick(const FGeometry&, double, float) override
		{
			if (bRecreatePage)
			{
				bRecreatePage = false;
				ShowPage();
			}
		}

	private:
		/**
		 * @brief 現在のページを二重に開けない切替ボタンを作る。
		 * @param Label ボタンの表示名。
		 * @param Page 切替先の編集ページ。
		 * @return 指定ページへ切り替えるボタン。
		 */
		TSharedRef<SWidget> MakePageButton(const FText& Label, EFlowPage Page)
		{
			return SNew(SButton)
				.Text(Label)
				.IsEnabled_Lambda([this, Page] { return ActivePage != Page; })
				.OnClicked_Lambda([this, Page]
				{
					ActivePage = Page;
					ShowPage();
					return FReply::Handled();
				});
		}

		/** @brief 以前のページを外して選択された編集画面を生成する。 */
		void ShowPage()
		{
			PageContent->SetContent(SNullWidget::NullWidget);
			switch (ActivePage)
			{
			case EFlowPage::Checkpoints:
				PageContent->SetContent(SNew(SLeeCheckpointPanel));
				break;
			case EFlowPage::Narrative:
				PageContent->SetContent(CreateLeeNarrativePanel());
				break;
			case EFlowPage::Music:
				PageContent->SetContent(CreateLeeMusicPanel());
				break;
			}
		}

		/**
		 * @brief マップが切り替わった後のページ再生成を予約する。
		 * @param Flags マップ変更の種別を表すフラグ。
		 */
		void OnMapChange(uint32 Flags)
		{
			if (Flags & (MapChangeEventFlags::WorldTornDown | MapChangeEventFlags::NewMap))
			{
				FLeeCheckpointPlacementMode::Stop();
				PageContent->SetContent(SNullWidget::NullWidget);
				bRecreatePage = (Flags & MapChangeEventFlags::NewMap) != 0;
			}
		}

		/** @brief 選択中のページを差し替える表示枠。 */
		TSharedPtr<SBox> PageContent;
		/** @brief 現在開いているページの種類。 */
		EFlowPage ActivePage = EFlowPage::Checkpoints;
		/** @brief 次の更新でマップ固有の内容を作り直す要求。 */
		bool bRecreatePage = false;
	};
}

/** @brief 関連メニュー、タブ、コンソールコマンドと配置モードを登録する。 */
class FSplitClimbFlowEditorModule final : public IModuleInterface
{
public:
	/** @brief 配置モード、編集タブとメニューへの入口を登録する。 */
	virtual void StartupModule() override
	{
		FEditorModeRegistry::Get().RegisterMode<FLeeCheckpointPlacementMode>(FLeeCheckpointPlacementMode::Id);
		FGlobalTabmanager::Get()->RegisterNomadTabSpawner(
			FlowTabId, FOnSpawnTab::CreateRaw(this, &FSplitClimbFlowEditorModule::SpawnTab))
			.SetDisplayName(LOCTEXT("TabTitle", "Split Climb 关卡流程"))
			.SetMenuType(ETabSpawnerMenuType::Hidden);
		MenuStartupHandle = UToolMenus::RegisterStartupCallback(
			FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FSplitClimbFlowEditorModule::RegisterMenus));
		OpenCommand = IConsoleManager::Get().RegisterConsoleCommand(TEXT("splitclimb.OpenFlowEditor"),
			TEXT("Open the Split Climb flow editor."),
			FConsoleCommandDelegate::CreateStatic(&FSplitClimbFlowEditorModule::OpenTab));
	}

	/** @brief 配置を終了し、タブやメニューなどの登録を解除する。 */
	virtual void ShutdownModule() override
	{
		if (OpenCommand)
		{
			IConsoleManager::Get().UnregisterConsoleObject(OpenCommand, false);
			OpenCommand = nullptr;
		}
		if (UToolMenus::TryGet())
		{
			UToolMenus::UnRegisterStartupCallback(MenuStartupHandle);
			UToolMenus::UnregisterOwner(this);
		}
		if (const TSharedPtr<SDockTab> Tab = FGlobalTabmanager::Get()->FindExistingLiveTab(FlowTabId))
		{
			Tab->SetContent(SNullWidget::NullWidget);
			Tab->RequestCloseTab();
		}
		FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(FlowTabId);
		FLeeCheckpointPlacementMode::Stop();
		FEditorModeRegistry::Get().UnregisterMode(FLeeCheckpointPlacementMode::Id);
	}

private:
	/** @brief ステージ進行タブを開くか既存のタブを前面に出す。 */
	static void OpenTab()
	{
		FGlobalTabmanager::Get()->TryInvokeTab(FlowTabId);
	}

	/**
	 * @brief ページ切替パネルを格納するタブを生成する。
	 * @return ステージ進行編集用のドッキングタブ。
	 */
	TSharedRef<SDockTab> SpawnTab(const FSpawnTabArgs&)
	{
		return SNew(SDockTab)
			.TabRole(ETabRole::NomadTab)
			.Label(LOCTEXT("TabTitle", "Split Climb 关卡流程"))
			.OnTabClosed(SDockTab::FOnTabClosedCallback::CreateLambda([](TSharedRef<SDockTab> Tab)
			{
				FLeeCheckpointPlacementMode::Stop();
				Tab->SetContent(SNullWidget::NullWidget);
			}))
			[
				SNew(SLeeStageFlow)
			];
	}

	/** @brief レベルエディタから進行編集タブを開く操作を追加する。 */
	void RegisterMenus()
	{
		FToolMenuOwnerScoped Owner(this);
		UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Window");
		FToolMenuSection& Section = Menu->FindOrAddSection("LeeSplitClimbMapEditorSection");
		Section.AddMenuEntry(
			"LeeStageFlowOpen",
			LOCTEXT("TabTitle", "Split Climb 关卡流程"),
			LOCTEXT("FlowMenuTip", "配置当前关卡的检查点、回落区、台词和音乐"),
			FSlateIcon(),
			FUIAction(FExecuteAction::CreateStatic(&FSplitClimbFlowEditorModule::OpenTab)));
	}

	/** @brief メニュー初期化の購読解除に使うハンドル。 */
	FDelegateHandle MenuStartupHandle;
	/** @brief 編集タブを起動するコンソールコマンド。 */
	IConsoleCommand* OpenCommand = nullptr;
};

IMPLEMENT_MODULE(FSplitClimbFlowEditorModule, SplitClimbFlowEditor)

#undef LOCTEXT_NAMESPACE
// 2026.12.18 李奕勋 end
