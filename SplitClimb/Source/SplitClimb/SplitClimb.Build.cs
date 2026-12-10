// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class SplitClimb : ModuleRules
{
	public SplitClimb(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput" });

		PrivateDependencyModuleNames.AddRange(new string[] {  });

		// 2026.12.10 李奕勋 start
		PublicDependencyModuleNames.Add("UMG");
		PrivateDependencyModuleNames.Add("SlateCore");
		// 2026.12.10 李奕勋 end

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
