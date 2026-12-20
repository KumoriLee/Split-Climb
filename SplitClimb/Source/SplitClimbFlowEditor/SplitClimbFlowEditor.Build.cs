// 2026.12.18 李奕勋 start
using UnrealBuildTool;

/** @brief レベル進行を編集するプロジェクト専用モジュール。 */
public class SplitClimbFlowEditor : ModuleRules
{
	/**
	 * @brief ステージ進行ツールに必要なゲーム型とエディタ機能を参照する。
	 * @param Target ビルド対象の設定。
	 */
	public SplitClimbFlowEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// 2026.12.20 李奕勋 start
		// PrivateDependencyModuleNames.AddRange(new[]
		// {
		// 	"Core", "CoreUObject", "Engine", "EngineSettings", "InputCore", "PhysicsCore",
		// 	"Slate", "SlateCore", "ToolMenus", "EditorFramework", "UnrealEd", "LevelEditor",
		// 	"PropertyEditor", "AssetRegistry", "ContentBrowser", "DataTableEditor", "SplitClimb"
		// });
		PrivateDependencyModuleNames.AddRange(new[]
		{
			"Core", "CoreUObject", "Engine", "EngineSettings", "InputCore", "PhysicsCore",
			"Slate", "SlateCore", "ToolMenus", "EditorFramework", "UnrealEd", "LevelEditor",
			"PropertyEditor", "AssetRegistry", "ContentBrowser", "DataTableEditor",
			"MeshDescription", "StaticMeshDescription", "SplitClimb"
		});
		// 2026.12.20 李奕勋 end
	}
}
// 2026.12.18 李奕勋 end
