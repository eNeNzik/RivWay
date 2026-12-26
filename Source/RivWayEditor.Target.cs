using UnrealBuildTool;
public class RivWayEditorTarget : TargetRules
{
    public RivWayEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
        ExtraModuleNames.Add("RivWay");
    }
}
