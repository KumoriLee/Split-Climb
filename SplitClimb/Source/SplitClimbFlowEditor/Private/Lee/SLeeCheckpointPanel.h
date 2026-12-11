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

	void Construct(const FArguments& InArgs);
	virtual ~SLeeCheckpointPanel() override;
	virtual void Tick(const FGeometry& Geometry, double CurrentTime, float DeltaTime) override;

private:
	using FActorItem = TWeakObjectPtr<AActor>;
	using EPlacementKind = LeeCheckpointEditor::EPlacementKind;

	void RefreshActors();
	void UpdateSelection();
	void OnActorListChanged(AActor* Actor);
	void OnPropertyChanged(UObject* Object, FPropertyChangedEvent& Event);
	void OnEditorSelectionChanged(UObject* Selection);
	void OnBeginPIE(bool bIsSimulating);
	void OnEndPIE(bool bIsSimulating);
	void OnUndoRedo();
	void OnRowSelected(FActorItem Item, ESelectInfo::Type SelectInfo);
	void OnRowDoubleClicked(FActorItem Item);
	// 2026.12.11 李奕勋 start
	// void OnPlaced(ALeeClimbCheckpoint* Checkpoint, const FText& Result);
	void OnPlaced(AActor* Actor, const FText& Result);
	// 2026.12.11 李奕勋 end

	TSharedRef<ITableRow> MakeCheckpointRow(FActorItem Item, const TSharedRef<STableViewBase>& Table);
	TSharedRef<ITableRow> MakeFallRow(FActorItem Item, const TSharedRef<STableViewBase>& Table);
	TSharedRef<ITableRow> MakeTriggerRow(FActorItem Item, const TSharedRef<STableViewBase>& Table);
	TSharedRef<SWidget> MakePlacementButton(EPlacementKind Kind, const FText& Label);
	TSharedRef<SWidget> MakeFallTargetMenu();
	FText GetFallTargetText() const;
	FText GetCheckpointWarning(FActorItem Item) const;
	FText GetFallWarning(FActorItem Item) const;
	FText GetStatusText() const;

	// 2026.12.11 李奕勋 start
	// FText GetPlacementButtonText() const;
	// FReply TogglePlacement();
	FReply TogglePlacement(EPlacementKind Kind);
	// 2026.12.11 李奕勋 end
	FReply FocusActor();
	FReply SelectComponent(bool bSpawnPoint);
	FReply StartRowDrag(const FGeometry& Geometry, const FPointerEvent& Event, FActorItem Item);
	TOptional<EItemDropZone> CanAcceptRowDrop(const FDragDropEvent& Event, EItemDropZone Zone, FActorItem Target) const;
	FReply AcceptRowDrop(const FDragDropEvent& Event, EItemDropZone Zone, FActorItem Target);
	void CommitOrder(int32 Order, ETextCommit::Type CommitType, FActorItem Item);
	void BindFallTarget(TWeakObjectPtr<ALeeClimbCheckpoint> Target);
	bool CanEditCurrentMap() const;
	bool CanEditSelection() const;
	bool HasCheckpointSelected() const;
	bool HasFallZoneSelected() const;

	TArray<FActorItem> Checkpoints;
	TArray<FActorItem> FallZones;
	TArray<FActorItem> TriggerZones;
	TMap<FActorItem, FText> CheckpointWarnings;
	TMap<FActorItem, FText> FallWarnings;
	TSharedPtr<SListView<FActorItem>> CheckpointList;
	TSharedPtr<SListView<FActorItem>> FallList;
	TSharedPtr<SListView<FActorItem>> TriggerList;
	TSharedPtr<IDetailsView> Details;
	TSharedPtr<SComboButton> FallTargetButton;
	TWeakObjectPtr<AActor> SelectedActor;
	TWeakObjectPtr<USceneComponent> SelectedComponent;
	FText Validation;
	FText PlacementStatus;
	bool bRefreshActors = true;
	bool bRefreshSelection = true;
};
