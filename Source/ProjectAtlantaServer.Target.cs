using UnrealBuildTool;

// Dedicated server. Building this target requires an engine built from source;
// the Epic Games Launcher engine can only build the Game and Editor targets.
// Until then, run a dedicated server from the editor binary: UnrealEditor.exe ProjectAtlanta.uproject -server -log
public class ProjectAtlantaServerTarget : TargetRules
{
	public ProjectAtlantaServerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;

		ExtraModuleNames.AddRange(new string[] { "AtlantaGame", "AtlantaInteraction", "AtlantaWorld", "AtlantaUI", "AtlantaAmbient", "AtlantaEconomy" });
	}
}
