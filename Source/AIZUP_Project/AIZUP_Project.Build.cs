// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class AIZUP_Project : ModuleRules
{
	public AIZUP_Project(ReadOnlyTargetRules Target) : base(Target)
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

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"AIZUP_Project",
			"AIZUP_Project/Variant_Platforming",
			"AIZUP_Project/Variant_Platforming/Animation",
			"AIZUP_Project/Variant_Combat",
			"AIZUP_Project/Variant_Combat/AI",
			"AIZUP_Project/Variant_Combat/Animation",
			"AIZUP_Project/Variant_Combat/Gameplay",
			"AIZUP_Project/Variant_Combat/Interfaces",
			"AIZUP_Project/Variant_Combat/UI",
			"AIZUP_Project/Variant_SideScrolling",
			"AIZUP_Project/Variant_SideScrolling/AI",
			"AIZUP_Project/Variant_SideScrolling/Gameplay",
			"AIZUP_Project/Variant_SideScrolling/Interfaces",
			"AIZUP_Project/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
