using UnrealBuildTool;
using System.Collections.Generic;
public class MobaDemoTarget : TargetRules
{
    public MobaDemoTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("MobaDemo");
    }
}
