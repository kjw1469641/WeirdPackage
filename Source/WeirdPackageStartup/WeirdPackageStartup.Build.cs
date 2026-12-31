// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

/** Only the screen shown while the game starts: loaded before the engine is ready, so it depends on no game code. */
public class WeirdPackageStartup : ModuleRules
{
	public WeirdPackageStartup(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicIncludePaths.Add(ModuleDirectory);
		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "InputCore", "MoviePlayer", "Slate", "SlateCore" });
	}
}
