// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

public class SplitClimbEditorTarget : TargetRules
{
	public SplitClimbEditorTarget( TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("SplitClimb");
		// 2026.12.10 Lee start
		ExtraModuleNames.Add("SplitClimbFlowEditor");
		// 2026.12.10 Lee end
	}
}
