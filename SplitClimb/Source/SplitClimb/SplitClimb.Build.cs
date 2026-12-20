// Copyright Epic Games, Inc. All Rights Reserved.
// 2026.12.18 李奕勋 start

using UnrealBuildTool;

/** @brief 登攀ゲームのランタイムモジュール規則。 */
public class SplitClimb : ModuleRules
{
	/**
	 * @brief ゲームプレイと UMG の公開依存を指定し、SlateCore は内部で使用する。
	 * @param Target ビルド対象の設定。
	 */
	public SplitClimb(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput" });

		PrivateDependencyModuleNames.AddRange(new string[] {  });

		// 2026.12.10 李奕勋 start
		PublicDependencyModuleNames.Add("UMG");
		PrivateDependencyModuleNames.Add("SlateCore");
		// 2026.12.20 李奕勋 start
		PrivateDependencyModuleNames.AddRange(new string[] { "MediaAssets", "Slate" });
		// 2026.12.20 李奕勋 end
		// 2026.12.10 李奕勋 end

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
// 2026.12.18 李奕勋 end
