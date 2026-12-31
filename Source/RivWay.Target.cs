using UnrealBuildTool;
public class RivWayTarget : TargetRules
{
    public RivWayTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("RivWay");
        ExtraModuleNames.Add("RivWayStartup");
    }
}
