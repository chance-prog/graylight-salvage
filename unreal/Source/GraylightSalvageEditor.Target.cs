using UnrealBuildTool;

public class GraylightSalvageEditorTarget : TargetRules
{
	public GraylightSalvageEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("GraylightSalvage");
	}
}
