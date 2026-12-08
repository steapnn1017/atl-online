using UnrealBuildTool;

// HUD and menus, written in Slate. Reads game state from the other modules;
// nothing depends on this module, so it can be replaced without touching gameplay code.
public class AtlantaUI : ModuleRules
{
	public AtlantaUI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"InputCore",
			"AtlantaGame",
			"AtlantaEconomy",
			"AtlantaInteraction",
			"AtlantaWorld"
		});
	}
}
