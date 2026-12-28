using UnrealBuildTool;
public class RivWay : ModuleRules
{
    public RivWay(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new [] { "Core", "CoreUObject", "Engine", "InputCore" });
        PublicDependencyModuleNames.Add("ChaosVehicles");
        PrivateDependencyModuleNames.Add("PhysicsCore");
        PrivateDependencyModuleNames.Add("AudioExtensions");
        PrivateDependencyModuleNames.Add("ProceduralMeshComponent");
        PrivateDependencyModuleNames.Add("OnlineSubsystem");
        PrivateDependencyModuleNames.Add("Steamworks");
        PrivateDependencyModuleNames.AddRange(new [] { "Slate", "SlateCore", "RenderCore", "RHI", "Nanosvg" });
    }
}
