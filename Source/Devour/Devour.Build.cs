// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Devour : ModuleRules
{
	public Devour(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"NavigationSystem",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"SlateCore",
			"DeveloperSettings",
			"IKRig",
			"AnimGraphRuntime",
			"PerformanceCaptureCore",
			"MediaAssets",
			"AudioMixer",
			"Niagara"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "UMGEditor" });
		}

		PublicIncludePaths.AddRange(new string[] {
			"Devour",
			"Devour/Variant_Platforming",
			"Devour/Variant_Platforming/Animation",
			"Devour/Variant_Combat",
			"Devour/Variant_Combat/AI",
			"Devour/Variant_Combat/Animation",
			"Devour/Variant_Combat/Gameplay",
			"Devour/Variant_Combat/Interfaces",
			"Devour/Variant_Combat/UI",
			"Devour/Variant_SideScrolling",
			"Devour/Variant_SideScrolling/AI",
			"Devour/Variant_SideScrolling/Gameplay",
			"Devour/Variant_SideScrolling/Interfaces",
			"Devour/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
