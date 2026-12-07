using UnrealBuildTool;

// Interaction framework: interactable components on world actors and the interactor
// component on pawns. Depends only on the engine so every other module can use it.
public class AtlantaInteraction : ModuleRules
{
	public AtlantaInteraction(ReadOnlyTargetRules Target) : base(Target)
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
			"PhysicsCore"
		});
	}
}
