using UnrealBuildTool;

// Editor build of the project (what opening ProjectAtlanta.uproject compiles).
public class ProjectAtlantaEditorTarget : TargetRules
{
	public ProjectAtlantaEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;

		ExtraModuleNames.AddRange(new string[] { "AtlantaGame", "AtlantaInteraction", "AtlantaWorld", "AtlantaUI", "AtlantaAmbient", "AtlantaEconomy" });
	}
}
