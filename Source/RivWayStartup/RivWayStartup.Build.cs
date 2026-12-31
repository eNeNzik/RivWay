using UnrealBuildTool;

public class RivWayStartup : ModuleRules
{
    public RivWayStartup(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new [] {
            "Core", "CoreUObject", "Engine", "InputCore", "Slate", "SlateCore",
            "PreLoadScreen", "RenderCore", "RHI"
        });
    }
}
