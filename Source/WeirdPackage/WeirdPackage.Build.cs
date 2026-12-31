// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class WeirdPackage : ModuleRules
{
	public WeirdPackage(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "AnimGraphRuntime", "InputCore", "EnhancedInput", "UMG", "ModelViewViewModel", "ChaosVehicles", "Niagara" });

		// Slate/SlateCore: fonts and colours for the code-built widgets. Sockets: the local address on the main menu.
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "Sockets" });

		// MoviePlayer: draws the travel loading screen while a map loads.
		PrivateDependencyModuleNames.AddRange(new string[] { "MoviePlayer", "WeirdPackageStartup" });

		// PhysicsCore: the hand cart's runtime physical material (UPhysicalMaterial).
		PrivateDependencyModuleNames.Add("PhysicsCore");

		// RenderCore/RHI: thread and GPU frame times in the autotest (stat unit numbers).
		PrivateDependencyModuleNames.AddRange(new string[] { "RenderCore", "RHI" });

		// Foliage: the grass component that takes a prebuilt instance tree (neighbourhood grass).
		PrivateDependencyModuleNames.Add("Foliage");

		// AudioMixer: records the game's own sound output to a file (-WPSoundRec).
		PrivateDependencyModuleNames.Add("AudioMixer");

		// Editor-only helpers for Content/Python asset scripts (UCourierEditorTools).
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "PhysicsUtilities" });
		}

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
