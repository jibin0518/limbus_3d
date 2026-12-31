// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

using UnrealBuildTool;

public class limbus : ModuleRules
{
	public limbus(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "Niagara", "ProceduralMeshComponent", "AnimGraphRuntime", "AnimationCore" });

		PublicIncludePaths.AddRange(new string[] {
			"limbus",
			"limbus/Variant_Platforming",
			"limbus/Variant_Platforming/Animation",
			"limbus/Variant_Combat",
			"limbus/Variant_Combat/AI",
			"limbus/Variant_Combat/Animation",
			"limbus/Variant_Combat/Gameplay",
			"limbus/Variant_Combat/Interfaces",
			"limbus/Variant_Combat/UI",
			"limbus/Variant_SideScrolling",
			"limbus/Variant_SideScrolling/AI",
			"limbus/Variant_SideScrolling/Gameplay",
			"limbus/Variant_SideScrolling/Interfaces",
			"limbus/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
