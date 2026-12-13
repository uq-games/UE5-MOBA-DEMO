using UnrealBuildTool;
using System.Collections.Generic;
public class MobaDemoEditorTarget : TargetRules
{
    public MobaDemoEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("MobaDemo");
        ExtraModuleNames.Add("MobaTools");
    }
}
