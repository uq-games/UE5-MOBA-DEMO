using UnrealBuildTool;

public class MobaDemoServerTarget : TargetRules
{
	public MobaDemoServerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("MobaDemo");
	}
}
