using UnrealBuildTool;

// Ambient life: AI traffic and pedestrians that use the generated streets and obey the shared
// signal plan. Depends on AtlantaWorld (layout, clock, surfaces) and AtlantaGame (the shared
// character body); nothing depends on it, the targets list it so it is always built.
public class AtlantaAmbient : ModuleRules
{
	public AtlantaAmbient(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"DeveloperSettings"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			// AAIController possesses pedestrians on the server.
			"AIModule",
			"AtlantaWorld",
			"AtlantaGame"
		});
	}
}
