// Copyright Epic Games, Inc. All Rights Reserved.
// 2026.12.18 李奕勋 start

using UnrealBuildTool;
using System.Collections.Generic;

/** @brief ゲーム単体で起動するターゲットのビルド規則。 */
public class SplitClimbTarget : TargetRules
{
	/**
	 * @brief ゲーム実行用にランタイムモジュールを組み込む。
	 * @param Target ビルド対象の設定。
	 */
	public SplitClimbTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("SplitClimb");
	}
}
// 2026.12.18 李奕勋 end
