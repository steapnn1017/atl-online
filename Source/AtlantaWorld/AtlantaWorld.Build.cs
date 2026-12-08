using UnrealBuildTool;

// World module: city layout data, the runtime city generator, sky/lighting rig and
// interactive world actors (doors). Knows nothing about characters or UI.
public class AtlantaWorld : ModuleRules
{
	public AtlantaWorld(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"DeveloperSettings",
			"AtlantaInteraction"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"AtlantaEconomy"
		});
	}
}
