// Copyright Epic Games, Inc. All Rights Reserved.
// 2026.12.18 李奕勋 start

using UnrealBuildTool;
using System.Collections.Generic;

/** @brief エディタ起動用ターゲットのビルド規則。 */
public class SplitClimbEditorTarget : TargetRules
{
	/**
	 * @brief ゲーム本体にステージ進行編集モジュールを加えて起動する。
	 * @param Target ビルド対象の設定。
	 */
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
// 2026.12.18 李奕勋 end
