#pragma once

#include "Lee/LeeTowerHolds.h"
#include "Widgets/SCompoundWidget.h"

class FLeeMapEditorTool;
class SBox;

// 2026.12.17 Lee start
/** @brief 貼り付けツールと垂直ルートの機能別パレットを切り替える。 */
class SLeeTowerPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLeeTowerPanel) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_EVENT(FSimpleDelegate, OnReturnToSurface)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args, TSharedPtr<FLeeMapEditorTool> InTool);

private:
#if WITH_DEV_AUTOMATION_TESTS
	friend class FLeeTowerHoldTest;
#endif
	using EKind = LeeTowerHolds::EKind;
	using FSettings = LeeTowerHolds::FSettings;
	using FPreset = LeeTowerHolds::FPreset;

	void Show(const FPreset* Preset);
	void Load(AActor* Actor);
	void Refresh();
	TSharedRef<SWidget> Menu();
	FReply Commit();
	TSharedPtr<FLeeMapEditorTool> Tool;
	TSharedPtr<SWidget> Surface;
	FSimpleDelegate ReturnToSurface;
	TSharedPtr<SBox> Body;
	const FPreset* Active = nullptr;
	FSettings Draft;
	FSettings Original;
	FVector Point = FVector(0, 0, 150);
	TWeakObjectPtr<AActor> Target;
	bool bEditing = false;
	FString Status;
};
// 2026.12.17 Lee end
