#include "Lee/LeeMapEditorTempWorld.h"
// 2026.12.18 李奕勋 start

#include "Engine/Engine.h"
#include "Engine/World.h"

/**
 * @brief EditorPreview 型の一時ワールドを生成する。
 */
FLeeMapEditorTempWorldScope::FLeeMapEditorTempWorldScope()
{
	World = UWorld::CreateWorld(EWorldType::EditorPreview, /*bInformEngineOfWorld*/ false, TEXT("LeeSplitClimbMapEditorTemp"));
}

/**
 * @brief 一時ワールドを確実に破棄する。
 */
FLeeMapEditorTempWorldScope::~FLeeMapEditorTempWorldScope()
{
	if (World)
	{
		if (GEngine)
		{
			/** @brief ワールドを回収対象にする前にエンジン側のコンテキストを取り除く。 */
			GEngine->DestroyWorldContext(World);
		}
		World->MarkAsGarbage();
		World = nullptr;
	}
}
// 2026.12.18 李奕勋 end
