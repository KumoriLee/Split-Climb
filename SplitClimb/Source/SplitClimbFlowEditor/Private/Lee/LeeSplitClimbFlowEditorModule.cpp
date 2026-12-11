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
	const FName FlowTabId(TEXT("LeeStageFlow"));

	enum class EFlowPage : uint8
	{
		Checkpoints,
		Narrative,
		Music
	};

	/** @brief 選んだページだけを表示し、ページ変更時に試聴と配置を終了する。 */
	class SLeeStageFlow final : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SLeeStageFlow) {}
		SLATE_END_ARGS()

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

		virtual ~SLeeStageFlow() override
		{
			FEditorDelegates::MapChange.RemoveAll(this);
		}

		virtual void Tick(const FGeometry&, double, float) override
		{
			if (bRecreatePage)
			{
				bRecreatePage = false;
				ShowPage();
			}
		}

	private:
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

		void OnMapChange(uint32 Flags)
		{
			if (Flags & (MapChangeEventFlags::WorldTornDown | MapChangeEventFlags::NewMap))
			{
				FLeeCheckpointPlacementMode::Stop();
				PageContent->SetContent(SNullWidget::NullWidget);
				bRecreatePage = (Flags & MapChangeEventFlags::NewMap) != 0;
			}
		}

		TSharedPtr<SBox> PageContent;
		EFlowPage ActivePage = EFlowPage::Checkpoints;
		bool bRecreatePage = false;
	};
}

/** @brief 関連メニュー、タブ、コンソールコマンドと配置モードを登録する。 */
class FSplitClimbFlowEditorModule final : public IModuleInterface
{
public:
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
	static void OpenTab()
	{
		FGlobalTabmanager::Get()->TryInvokeTab(FlowTabId);
	}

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

	FDelegateHandle MenuStartupHandle;
	IConsoleCommand* OpenCommand = nullptr;
};

IMPLEMENT_MODULE(FSplitClimbFlowEditorModule, SplitClimbFlowEditor)

#undef LOCTEXT_NAMESPACE
