using UnrealBuildTool;

// Shader types have to register before Unreal loads the global shader map.
public class RivWayRaster : ModuleRules
{
    public RivWayRaster(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.Add("Core");
        PrivateDependencyModuleNames.AddRange(new [] { "CoreUObject", "Engine", "RHI", "RenderCore", "Renderer" });
    }
}
