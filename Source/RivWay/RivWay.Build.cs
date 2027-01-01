using UnrealBuildTool;
using System.Linq;
public class RivWay : ModuleRules
{
    public RivWay(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new [] { "Core", "CoreUObject", "Engine", "InputCore" });
        PublicDependencyModuleNames.Add("ChaosVehicles");
        PrivateDependencyModuleNames.Add("PhysicsCore");
        PrivateIncludePathModuleNames.Add("TargetPlatform"); // FSoundQualityInfo, header only.
        PrivateDependencyModuleNames.Add("ApplicationCore");
        PrivateDependencyModuleNames.Add("RivWayRaster");
        PrivateDependencyModuleNames.AddRange(new [] { "AudioExtensions", "VorbisAudioDecoder" });
        RuntimeDependencies.Add("$(ProjectDir)/Content/Audio/Radio/*.ogg", StagedFileType.UFS);
        RuntimeDependencies.Add("$(ProjectDir)/Content/Audio/Driving.rwa", StagedFileType.UFS);
        RuntimeDependencies.Add("$(TargetOutputDir)/AudioCredits.txt",
            System.IO.Path.Combine(ModuleDirectory, "../../Docs/AudioCredits.txt"), StagedFileType.NonUFS);
        PrivateDependencyModuleNames.Add("ProceduralMeshComponent");
        PrivateDependencyModuleNames.AddRange(new [] { "MeshDescription", "StaticMeshDescription" });
        PrivateDependencyModuleNames.Add("OnlineSubsystem");
        PrivateDependencyModuleNames.Add("Steamworks");
        RuntimeDependencies.Add("$(TargetOutputDir)/VehicleCredits.txt",
            System.IO.Path.Combine(ModuleDirectory, "../../Docs/VehicleCredits.txt"), StagedFileType.NonUFS);
        // Third-party modules are optional. Only depend on SDKs explicitly
        // enabled in the project after installing a matching engine build.
        var plugins = target.ProjectFile == null ? null : ProjectDescriptor.FromFile(target.ProjectFile).Plugins;
        bool Desktop(string name) => target.Platform == UnrealTargetPlatform.Win64 &&
            target.Type != TargetType.Server && target.Architecture == UnrealArch.X64 &&
            plugins != null && plugins.Any(p => p.Name == name && p.IsEnabledForPlatform(target.Platform));
        void Feature(string define, string module, bool available)
        {
            PrivateDefinitions.Add(define + (available ? "=1" : "=0"));
            if (available) PrivateDependencyModuleNames.Add(module);
        }
        bool frames = Desktop("StreamlineDLSSG");
        bool streamline = frames || Desktop("StreamlineReflex");
        Feature("RIVWAY_REFLEX", "Reflex", !streamline && Desktop("Reflex"));
        Feature("RIVWAY_SL_REFLEX", "StreamlineReflexBlueprint", streamline);
        Feature("RIVWAY_DLSS", "DLSSBlueprint", Desktop("DLSS"));
        Feature("RIVWAY_DLSSG", "StreamlineDLSSGBlueprint", frames);
        PrivateDependencyModuleNames.AddRange(new [] { "Slate", "SlateCore", "UMG", "RenderCore", "RHI", "Nanosvg" });
    }
}
