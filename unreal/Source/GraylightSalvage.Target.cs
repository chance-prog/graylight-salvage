using UnrealBuildTool;

public class GraylightSalvageTarget : TargetRules
{
	public GraylightSalvageTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("GraylightSalvage");
	}
}
