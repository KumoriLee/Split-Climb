// 2026.12.18 李奕勋 start
#include "Lee/LeeCheckpointPlacementMode.h"

#include "Editor.h"
#include "EditorModeManager.h"
#include "EditorViewportClient.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "Lee/Actor/LeeClimbCheckpoint.h"
#include "Lee/LeeCheckpointEditor.h"

/** @brief 進行オブジェクトの配置モードを識別する登録名。 */
const FEditorModeID FLeeCheckpointPlacementMode::Id(TEXT("EM_LeeStageCheckpoint"));

/** @brief 配置先と結果通知を登録して次のクリックを待つ。 */
void FLeeCheckpointPlacementMode::Start(UWorld& World, LeeCheckpointEditor::EPlacementKind Kind, FOnPlacement Callback)
{
	FEditorModeTools& Modes = GLevelEditorModeTools();
	Modes.ActivateMode(Id);
	if (auto* Mode = static_cast<FLeeCheckpointPlacementMode*>(Modes.GetActiveMode(Id)))
	{
		Mode->EditingWorld = &World;
		Mode->PlacementKind = Kind;
		Mode->OnPlacement = MoveTemp(Callback);
	}
}

/** @brief 終了処理中のエディタに触れず配置モードの状態を調べる。 */
bool FLeeCheckpointPlacementMode::IsActive()
{
	return GEditor && !IsEngineExitRequested() && GLevelEditorModeTools().IsModeActive(Id);
}

/** @brief 現在の配置モードが指定の対象を待っているか調べる。 */
bool FLeeCheckpointPlacementMode::IsPlacing(LeeCheckpointEditor::EPlacementKind Kind)
{
	if (!IsActive())
	{
		return false;
	}
	const auto* Mode = static_cast<const FLeeCheckpointPlacementMode*>(GLevelEditorModeTools().GetActiveMode(Id));
	return Mode && Mode->PlacementKind == Kind;
}

/** @brief 進行中の配置モードを終了する。 */
void FLeeCheckpointPlacementMode::Stop()
{
	if (IsActive())
	{
		GLevelEditorModeTools().DeactivateMode(Id);
	}
}

/** @brief 編集対象のビューで左ボタンを離した時に配置し、成功時にモードを閉じる。 */
bool FLeeCheckpointPlacementMode::HandleClick(FEditorViewportClient* Client, HHitProxy* HitProxy, const FViewportClick& Click)
{
	if (!Client || !Client->IsLevelEditorClient() || Click.GetKey() != EKeys::LeftMouseButton || Click.IsAltDown())
	{
		return FEdMode::HandleClick(Client, HitProxy, Click);
	}
	if (Click.GetEvent() == IE_Released && EditingWorld.IsValid() && EditingWorld.Get() == Client->GetWorld())
	{
		FText Result;
		// 2026.12.11 李奕勋 start
		// ALeeClimbCheckpoint* Point = LeeCheckpointEditor::Place(*EditingWorld.Get(), Click.GetOrigin(), Click.GetDirection(), Result);
		AActor* Actor = PlacementKind == LeeCheckpointEditor::EPlacementKind::Checkpoint
			? LeeCheckpointEditor::Place(*EditingWorld.Get(), Click.GetOrigin(), Click.GetDirection(), Result)
			: LeeCheckpointEditor::PlaceZone(*EditingWorld.Get(), PlacementKind, Click.GetOrigin(), Click.GetDirection(), Result);
		OnPlacement.ExecuteIfBound(Actor, Result);
		if (Actor)
		{
			RequestDeletion();
		}
		// 2026.12.11 李奕勋 end
	}
	return true;
}

/** @brief Escape で配置を取り消し、呼び出し元に結果を知らせる。 */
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

/** @brief 編集ワールドへの参照と結果通知の結び付きを解除する。 */
void FLeeCheckpointPlacementMode::Exit()
{
	EditingWorld.Reset();
	OnPlacement.Unbind();
	FEdMode::Exit();
}
// 2026.12.18 李奕勋 end
