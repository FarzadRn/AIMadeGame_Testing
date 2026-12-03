// Build rules for the Test1 game module (Dwarven Ruins Survival).
// Lists the engine modules the game code depends on.

using UnrealBuildTool;

public class Test1 : ModuleRules
{
	public Test1(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Feature folders (Player/, Stats/, ...) are include roots, so headers
		// can be included as "Stats/StatsComponent.h" from anywhere in the module.
		PublicIncludePaths.Add(ModuleDirectory);

		// Public: their types appear in our headers (characters, AI controllers, widgets, tags).
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"GameplayTags",
			"AIModule",
			"NavigationSystem",
			"UMG",
			"DeveloperSettings"
		});

		// Private: only used inside .cpp files (UI internals, online sessions).
		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"OnlineSubsystem",
			"OnlineSubsystemUtils"
		});
	}
}
