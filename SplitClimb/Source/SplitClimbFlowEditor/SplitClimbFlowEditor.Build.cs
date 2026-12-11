using UnrealBuildTool;

/** @brief レベル進行を編集するプロジェクト専用モジュール。 */
public class SplitClimbFlowEditor : ModuleRules
{
	public SplitClimbFlowEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateDependencyModuleNames.AddRange(new[]
		{
			"Core", "CoreUObject", "Engine", "EngineSettings", "InputCore", "PhysicsCore",
			"Slate", "SlateCore", "ToolMenus", "EditorFramework", "UnrealEd", "LevelEditor",
			"PropertyEditor", "AssetRegistry", "ContentBrowser", "DataTableEditor", "SplitClimb"
		});
	}
}
