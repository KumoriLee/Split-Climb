#pragma once

#include "EdMode.h"
#include "Lee/LeeCheckpointEditor.h"

/** @brief ビューポートのクリック位置に進行トリガーを配置するモード。 */
class FLeeCheckpointPlacementMode final : public FEdMode
{
public:
	static const FEditorModeID Id;
	DECLARE_DELEGATE_TwoParams(FOnPlacement, AActor*, const FText&);
	static void Start(UWorld& World, LeeCheckpointEditor::EPlacementKind Kind, FOnPlacement Callback);
	static void Stop();
	static bool IsActive();
	static bool IsPlacing(LeeCheckpointEditor::EPlacementKind Kind);

	virtual bool HandleClick(FEditorViewportClient* Client, HHitProxy* HitProxy, const FViewportClick& Click) override;
	virtual bool InputKey(FEditorViewportClient* Client, FViewport* Viewport, FKey Key, EInputEvent Event) override;
	virtual bool UsesTransformWidget() const override { return false; }
	virtual bool UsesTransformWidget(UE::Widget::EWidgetMode Mode) const override { return false; }
	virtual void Exit() override;

private:
	TWeakObjectPtr<UWorld> EditingWorld;
	LeeCheckpointEditor::EPlacementKind PlacementKind = LeeCheckpointEditor::EPlacementKind::Checkpoint;
	FOnPlacement OnPlacement;
};
