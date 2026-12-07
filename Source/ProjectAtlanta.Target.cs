using UnrealBuildTool;

// Standalone game client (also runs listen servers). Packaged by Tools/build-windows.ps1.
public class ProjectAtlantaTarget : TargetRules
{
	public ProjectAtlantaTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;

		// Listed explicitly so AtlantaUI (which no other module depends on) is always built.
		ExtraModuleNames.AddRange(new string[] { "AtlantaGame", "AtlantaInteraction", "AtlantaWorld", "AtlantaUI" });
	}
}
