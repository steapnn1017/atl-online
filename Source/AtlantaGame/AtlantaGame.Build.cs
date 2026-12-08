using UnrealBuildTool;

// Primary game module: game mode, player controller, character, movement, health, input.
// It does not depend on AtlantaUI; the HUD class is resolved from settings by path.
public class AtlantaGame : ModuleRules
{
	public AtlantaGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"DeveloperSettings",
			"AtlantaInteraction",
			"AtlantaEconomy"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"AtlantaWorld",
			"SlateCore",
			"HTTP",
			"Json",
			"JsonUtilities"
		});
	}
}
