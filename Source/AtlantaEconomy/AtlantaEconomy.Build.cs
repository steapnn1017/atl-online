using UnrealBuildTool;

// Server-owned player finances, inventory and robbery activities.
public class AtlantaEconomy : ModuleRules
{
	public AtlantaEconomy(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"AtlantaInteraction"
		});
	}
}
