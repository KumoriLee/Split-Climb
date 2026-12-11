#include "Lee/LeeCheckpointPlacementMode.h"

#include "Editor.h"
#include "EditorModeManager.h"
#include "EditorViewportClient.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Lee/LeeCheckpointEditor.h"

const FEditorModeID FLeeCheckpointPlacementMode::Id(TEXT("EM_LeeStageCheckpoint"));

void FLeeCheckpointPlacementMode::Start(UWorld& World, FOnPlacement Callback)
{
	FEditorModeTools& Modes = GLevelEditorModeTools();
	Modes.ActivateMode(Id);
	if (auto* Mode = static_cast<FLeeCheckpointPlacementMode*>(Modes.GetActiveMode(Id)))
	{
		Mode->EditingWorld = &World;
		Mode->OnPlacement = MoveTemp(Callback);
	}
}

bool FLeeCheckpointPlacementMode::IsActive()
{
	return GEditor && !IsEngineExitRequested() && GLevelEditorModeTools().IsModeActive(Id);
}

void FLeeCheckpointPlacementMode::Stop()
{
	if (IsActive())
	{
		GLevelEditorModeTools().DeactivateMode(Id);
	}
}

bool FLeeCheckpointPlacementMode::HandleClick(FEditorViewportClient* Client, HHitProxy* HitProxy, const FViewportClick& Click)
{
	if (!Client || !Client->IsLevelEditorClient() || Click.GetKey() != EKeys::LeftMouseButton || Click.IsAltDown())
	{
		return FEdMode::HandleClick(Client, HitProxy, Click);
	}
	if (Click.GetEvent() == IE_Released && EditingWorld.IsValid() && EditingWorld.Get() == Client->GetWorld())
	{
		FText Result;
		ALeeClimbCheckpoint* Point = LeeCheckpointEditor::Place(*EditingWorld.Get(), Click.GetOrigin(), Click.GetDirection(), Result);
		OnPlacement.ExecuteIfBound(Point, Result);
		if (Point)
		{
			RequestDeletion();
		}
	}
	return true;
}

bool FLeeCheckpointPlacementMode::InputKey(FEditorViewportClient* Client, FViewport* Viewport, FKey Key, EInputEvent Event)
{
	if (Key == EKeys::Escape && Event == IE_Pressed)
	{
		OnPlacement.ExecuteIfBound(nullptr, INVTEXT("已取消放置。"));
		RequestDeletion();
		return true;
	}
	return FEdMode::InputKey(Client, Viewport, Key, Event);
}

void FLeeCheckpointPlacementMode::Exit()
{
	EditingWorld.Reset();
	OnPlacement.Unbind();
	FEdMode::Exit();
}
