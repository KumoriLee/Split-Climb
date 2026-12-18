// SplitClimb マップエディタ用プラグインモジュールのビルド設定。
// 2026.12.18 李奕勋 start
// ゲームモジュール（SplitClimb）には依存せず、エディタ専用モジュールとして構成する。

using UnrealBuildTool;

/** @brief マップ編集プラグインのモジュール規則。 */
public class SplitClimbMapEditor : ModuleRules
{
	/**
	 * @brief マップ編集に必要な公開依存とエディタ内部の依存を分けて登録する。
	 * @param Target ビルド対象の設定。
	 */
	public SplitClimbMapEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"UnrealEd",
			// 2026.11.25 Lee start
			"AssetRegistry",
			"ContentBrowser",
			"PropertyEditor",
			// 2026.11.25 Lee end
			// 2026.12.01 Lee start
			// 焼き込み面（LeeClimbSurfaceBake）用：LOD0 MeshDescription 読み取りと原生衝突メッシュ
			"MeshDescription",
			"ProceduralMeshComponent",
			// 2026.12.01 Lee end
			"EditorFramework",
			"PlacementMode",
			"ToolMenus",
			"Slate",
			"SlateCore"
		});
	}
}
// 2026.12.18 李奕勋 end
