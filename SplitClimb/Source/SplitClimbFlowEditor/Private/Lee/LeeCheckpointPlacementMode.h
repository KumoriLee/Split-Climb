#pragma once

#include "EdMode.h"

class ALeeClimbCheckpoint;

/** @brief 一度のクリックでチェックポイントを配置するレベルエディタモード。 */
class FLeeCheckpointPlacementMode final : public FEdMode
{
public:
	static const FEditorModeID Id;
	DECLARE_DELEGATE_TwoParams(FOnPlacement, ALeeClimbCheckpoint*, const FText&);
	static void Start(UWorld& World, FOnPlacement Callback);
	static void Stop();
	static bool IsActive();

	virtual bool HandleClick(FEditorViewportClient* Client, HHitProxy* HitProxy, const FViewportClick& Click) override;
	virtual bool InputKey(FEditorViewportClient* Client, FViewport* Viewport, FKey Key, EInputEvent Event) override;
	virtual bool UsesTransformWidget() const override { return false; }
	virtual bool UsesTransformWidget(UE::Widget::EWidgetMode Mode) const override { return false; }
	virtual void Exit() override;

private:
	TWeakObjectPtr<UWorld> EditingWorld;
	FOnPlacement OnPlacement;
};
