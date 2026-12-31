#include "RoadGame.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "RHIGlobals.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#if RIVWAY_REFLEX
#include "ReflexBlueprint.h"
#elif RIVWAY_SL_REFLEX
#include "StreamlineLibraryReflex.h"
#endif
#if RIVWAY_DLSS
#include "DLSSLibrary.h"
#endif
#if RIVWAY_DLSSG
#include "StreamlineLibraryDLSSG.h"
#endif

namespace RivRendering
{
using namespace RivWay::Graphics;
constexpr const TCHAR* Section=TEXT("RivWay.Rendering");
struct Setting
{
    const TCHAR* Key;
    int Options::*Field;
};
constexpr Setting Local[]={
    {TEXT("Distance"),&Options::distance},{TEXT("Shadows"),&Options::shadows},
    {TEXT("Filter"),&Options::filter},{TEXT("Water"),&Options::water},
    {TEXT("Scale"),&Options::scale},{TEXT("AA"),&Options::aa},
    {TEXT("Reflex"),&Options::reflex},{TEXT("Frames"),&Options::frames}
};
static_assert(UE_ARRAY_COUNT(Local)==OptionCount);
constexpr const TCHAR* Parameters[]={
    TEXT("r.ScreenPercentage"),TEXT("r.AntiAliasingMethod"),TEXT("r.MaxAnisotropy"),
    TEXT("r.Shadow.MaxCSMResolution"),TEXT("r.Shadow.CSM.MaxCascades"),TEXT("r.Shadow.DistanceScale"),
    TEXT("r.Nanite.MaxPixelsPerEdge"),TEXT("r.VolumetricFog.GridSizeZ"),
    TEXT("r.AmbientOcclusionLevels"),TEXT("r.VolumetricFog.GridPixelSize")
};

Support Probe()
{
    Support gpu;
    gpu.adaptive=GRHIGlobals.SupportsDynamicResolution;
#if RIVWAY_REFLEX
    gpu.boost=gpu.reflex=UReflexBlueprintLibrary::GetReflexAvailable();
#elif RIVWAY_SL_REFLEX
    gpu.reflex=UStreamlineLibraryReflex::IsReflexSupported() &&
        UStreamlineLibraryReflex::IsReflexModeSupported(EStreamlineReflexMode::Enabled);
    gpu.boost=gpu.reflex && UStreamlineLibraryReflex::IsReflexModeSupported(EStreamlineReflexMode::Boost);
#endif
#if RIVWAY_DLSS
    if(UDLSSLibrary::IsDLSSSupported() && UDLSSLibrary::IsDLSSModeSupported(UDLSSMode::Quality))
    {
        bool Supported=false,Fixed=false;
        float MinPct=0.f,MaxPct=0.f,Sharp=0.f;
        UDLSSLibrary::GetDLSSModeInformation(UDLSSMode::Quality,FVector2D::ZeroVector,
            Supported,gpu.quality,Fixed,MinPct,MaxPct,Sharp);
        gpu.dlss=Supported && gpu.quality>0.f && gpu.quality<=100.f;
    }
#endif
#if RIVWAY_DLSSG
    gpu.frames=gpu.reflex && UStreamlineLibraryDLSSG::IsDLSSGSupported() &&
        UStreamlineLibraryDLSSG::IsDLSSGModeSupported(EStreamlineDLSSGMode::On2X);
#endif
    return gpu;
}

int Latency(int Mode)
{
#if RIVWAY_REFLEX
    constexpr EReflexMode Values[]={EReflexMode::Disabled,EReflexMode::Enabled,EReflexMode::EnabledPlusBoost};
    UReflexBlueprintLibrary::SetReflexMode(Values[Mode]);
    return int(UReflexBlueprintLibrary::GetReflexMode());
#elif RIVWAY_SL_REFLEX
    constexpr EStreamlineReflexMode Values[]={EStreamlineReflexMode::Off,EStreamlineReflexMode::Enabled,EStreamlineReflexMode::Boost};
    UStreamlineLibraryReflex::SetReflexMode(Values[Mode]);
    return int(UStreamlineLibraryReflex::GetReflexMode());
#else
    return 0;
#endif
}

bool SuperResolution(bool Enable)
{
#if RIVWAY_DLSS
    UDLSSLibrary::EnableDLSS(Enable);
    return UDLSSLibrary::IsDLSSEnabled();
#else
    return false;
#endif
}
bool Frames(bool Enable)
{
#if RIVWAY_DLSSG
    UStreamlineLibraryDLSSG::SetDLSSGMode(Enable ? EStreamlineDLSSGMode::On2X : EStreamlineDLSSGMode::Off);
    return UStreamlineLibraryDLSSG::GetDLSSGMode()==EStreamlineDLSSGMode::On2X;
#else
    return false;
#endif
}

// Game overrides outrank project defaults, while command-line and console
// overrides remain available for diagnostic builds. Only the scene percentage
// changes. The viewport and all Canvas and vector art dimensions stay intact.
void UnbindViewport(FDelegateHandle& Handle)
{
    if(Handle.IsValid())
    {
        FViewport::ViewportResizedEvent.Remove(Handle);
        Handle.Reset();
    }
}

void Values(const Options& o,const Support& gpu,bool optimize,FDelegateHandle& OnResize,bool restore=false)
{
    static const FName Tag(TEXT("RivWayDisplay"));
    constexpr float Resolution[]={1024.f,1024.f,1536.f,2048.f};
    constexpr float DistanceRatio[]={.48f,.63f,.82f,1.f};
    constexpr float OptimizedResolution[]={768.f,896.f,1024.f,1024.f};
    constexpr float OptimizedRatio[]={.40f,.48f,.55f,.59f};
    const int shadows=o.shadows;
    const float Desired[]={
        o.Percent(gpu),o.aa==TSR ? 4.f : 2.f,float(FilterSamples[o.filter]),
        optimize ? OptimizedResolution[shadows] : Resolution[shadows],
        shadows==Low ? 2.f : shadows==Medium || optimize ? 3.f : 4.f,
        optimize ? OptimizedRatio[shadows] : DistanceRatio[shadows],
        optimize ? 1.67f : 1.f, optimize ? 96.f : 128.f,
        optimize ? 1.f : -1.f,optimize ? 10.f : 8.f
    };
    // These overrides belong only to the running game. In particular, the
    // editor, TAA and DLSS must not inherit a previous TSR configuration.
    auto Override=[restore](const TCHAR* Key,float Value,bool Enable=true)
    {
        if(auto* Var=IConsoleManager::Get().FindConsoleVariable(Key))
        {
            if(restore || !Enable) Var->Unset(ECVF_SetByGameOverride,Tag);
            else if(Var->IsVariableBool()) Var->Set(Value!=0.f,ECVF_SetByGameOverride,Tag);
            else if(Var->IsVariableInt()) Var->Set(FMath::RoundToInt(Value),ECVF_SetByGameOverride,Tag);
            else Var->Set(Value,ECVF_SetByGameOverride,Tag);
        }
    };
    static_assert(UE_ARRAY_COUNT(Desired)==UE_ARRAY_COUNT(Parameters));
    for(int32 Index=0;Index<UE_ARRAY_COUNT(Parameters);++Index) Override(Parameters[Index],Desired[Index]);

    // Opt-in only. TSR resolves the variable primary view to the fixed
    // output before the depth-aware signs and the rest of the HUD.
    const bool Adaptive=o.Adaptive(gpu);
    const bool Temporal=o.aa==TSR;
    const auto MemoryMiB=uint32(GRHIGlobals.GpuInfo.DedicatedVideoMemory >> 20);
    const int History=HistoryPercent(o.distance,optimize,MemoryMiB);
    UnbindViewport(OnResize);
    auto Fit=[Adaptive,Temporal,History,Override](FViewport* Viewport)
    {
        const auto Extent=Viewport ? Viewport->GetSizeXY() : FIntPoint::ZeroValue;
        const int MinScale=AdaptiveFloor(Extent.X,Extent.Y);
        Override(TEXT("r.DynamicRes.MinScreenPercentage"),float(MinScale),Adaptive);
        Override(TEXT("r.TSR.History.ScreenPercentage"),Adaptive && MinScale==60 ? 100.f : float(History),Temporal);
    };
    Fit(GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr);
    if(Adaptive && !restore)
        OnResize=FViewport::ViewportResizedEvent.AddLambda([Fit](FViewport* Viewport,uint32)
        {
            if(GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport==Viewport) Fit(Viewport);
        });
    Override(TEXT("r.DynamicRes.MaxScreenPercentage"),100,Adaptive);
    Override(TEXT("r.DynamicRes.FrameTimeBudget"),1000.f/60.f,Adaptive);
    Override(TEXT("r.DynamicRes.TargetedGPUHeadRoomPercentage"),12,Adaptive);
    Override(TEXT("r.DynamicRes.MinResolutionChangePeriod"),9,Adaptive);
    Override(TEXT("r.DynamicRes.ChangePercentageThreshold"),2,Adaptive);
    Override(TEXT("r.DynamicRes.OperationMode"),2,Adaptive);

    // Restrict the influence of older samples on moving silhouettes.
    // Fine, almost stationary foliage needs longer to converge.
    Override(TEXT("r.TSR.History.UpdateQuality"),optimize ? 2.f : 3.f,Temporal);
    Override(TEXT("r.TSR.RejectionAntiAliasingQuality"),optimize ? 1.f : 2.f,Temporal);
    Override(TEXT("r.TSR.Resurrection"),0,Temporal);
    Override(TEXT("r.TSR.Velocity.WeightClampingSampleCount"),6,Temporal);
    Override(TEXT("r.TSR.Velocity.WeightClampingPixelSpeed"),2,Temporal);
    Override(TEXT("r.TSR.ShadingRejection.SampleCount"),3,Temporal);
    Override(TEXT("r.TSR.ShadingRejection.Flickering"),1,Temporal);
    Override(TEXT("r.TSR.ShadingRejection.Flickering.MaxParallaxVelocity"),16,Temporal);
    Override(TEXT("r.TSR.ShadingRejection.Flickering.Period"),3,Temporal);

    // Static instances do not need to fetch last frame's transform.
    Override(TEXT("r.Nanite.StaticGeometryInstanceCull"),1,optimize);
    // Move a little more of the small-triangle workload to compute. This
    // threshold selects a rasterizer, not a mesh or a different LOD.
    Override(TEXT("r.Nanite.MinPixelsPerEdgeHW"),80,optimize);
    Override(TEXT("r.Nanite.AsyncRasterization.ShadowDepths"),1,optimize);

    // UE 5.9 drops Nanite casters on the mountain road with CSM depth
    // reuse, including in the split static/dynamic configuration.
    Override(TEXT("r.Shadow.CSMShadowDepthReuse"),0,optimize);
}
}

void FRivGame::OpenRendering()
{
    using namespace RivRendering;
    const TCHAR* Args=FCommandLine::Get();
    bRTX=GRHIAdapterName.Contains(TEXT("RTX"),ESearchCase::IgnoreCase);
    bOptimizeRendering=bRTX;
    Display.gpu=Probe();
    auto& Manual=Display.manual;
    if(Storage && GConfig && !bCheck && !bCapture && !bDemo)
    {
        GConfig->GetInt(Section,TEXT("SceneSharpness"),SceneSharpness,GGameUserSettingsIni);
        GConfig->GetInt(Section,TEXT("MotionStrength"),MotionStrength,GGameUserSettingsIni);
        GConfig->GetInt(Section,TEXT("ColourLook"),ColourLook,GGameUserSettingsIni);
        GConfig->GetInt(Section,TEXT("TimeOfDay"),Atmosphere.period,GGameUserSettingsIni);
        GConfig->GetInt(Section,TEXT("Weather"),Atmosphere.forecast,GGameUserSettingsIni);
        GConfig->GetBool(Section,TEXT("Optimize"),bOptimizeRendering,GGameUserSettingsIni);
        GConfig->GetBool(Section,TEXT("Custom"),Display.custom,GGameUserSettingsIni);
        GConfig->GetBool(Section,TEXT("Edited"),Display.edited,GGameUserSettingsIni);
        if(Display.edited)
            for(const auto& Item:Local)
                GConfig->GetInt(Section,Item.Key,Manual.*(Item.Field),GGameUserSettingsIni);
        else Display.custom=false;
    }
    int Preferred=0;
    if(FParse::Value(Args,TEXT("RivWayOptimize="),Preferred)) bOptimizeRendering=Preferred!=0;
    int Detail=-1;
    auto& Standard=Run.profile.settings.graphics;
    if(FParse::Value(Args,TEXT("RivWayGraphics="),Detail)) Display.SelectProfile(Standard,Detail);
    // Isolated reviews may exercise a manual setup without writing it back.
    if((bDemo || bCheck || bCapture) && Display.custom)
        for(const auto& Item:Local)
        {
            const FString Key=FString(TEXT("RivWay"))+Item.Key+TEXT("=");
            FParse::Value(Args,*Key,Manual.*(Item.Field));
        }
    if(bDemo || bCheck || bCapture)
    {
        RestoreReviewWeather();
        FParse::Value(Args,TEXT("RivWaySharpness="),SceneSharpness);
        FParse::Value(Args,TEXT("RivWayMotion="),MotionStrength);
        FParse::Value(Args,TEXT("RivWayGrade="),ColourLook);
    }
    SceneSharpness=RivWay::Graphics::ClampSharpness(SceneSharpness);
    MotionStrength=RivWay::DriveLight::Shutter(MotionStrength);
    ColourLook=RivWay::DriveLight::Profile(ColourLook);
    Atmosphere.Validate();
    Manual.Validate(Display.gpu);
    UE_LOG(LogTemp,Display,TEXT("RivWay GPU | %s RTX=%d optimized=%d supportsReflex=%d supportsDLSS=%d supportsFG=%d"),
        *GRHIAdapterName,int(bRTX),int(bOptimizeRendering),int(Display.gpu.reflex),int(Display.gpu.dlss),int(Display.gpu.frames));
    ApplyRendering();
}

void FRivGame::RestoreReviewWeather()
{
    const TCHAR* Args=FCommandLine::Get();
    WeatherStamp=-1.;
    bWeatherSample=false;
    Atmosphere={RivWay::Weather::Afternoon,RivWay::Weather::Clear};
    bWeatherReview=FParse::Value(Args,TEXT("RivWayTimeOfDay="),Atmosphere.period);
    bWeatherReview|=FParse::Value(Args,TEXT("RivWayWeather="),Atmosphere.forecast);
    bWeatherReview|=FParse::Value(Args,TEXT("RivWayWeatherTime="),WeatherStamp);
    Atmosphere.Validate();
}

void FRivGame::ApplySharpness(bool Restore)
{
    // The tonemapper only sees 3D scene colour. Post-tonemap markers and
    // Canvas text are already rasterised in physical viewport pixels.
    static const FName Tag(TEXT("RivWayOptics"));
    if(auto* Value=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Tonemapper.Sharpen")))
    {
        if(Restore) Value->Unset(ECVF_SetByGameOverride,Tag);
        else Value->Set(RivWay::Graphics::Sharpness(SceneSharpness),ECVF_SetByGameOverride,Tag);
    }
}

void FRivGame::ApplyRendering()
{
    using namespace RivRendering;
    auto Settings=Picture();
    auto& Cap=Display.gpu;
    // Measurement always counts real frames. Switch FG off before Reflex.
    if(FParse::Param(FCommandLine::Get(),TEXT("RivWayMeter"))) Settings.frames=0;
    if(Cap.frames && !Settings.frames) Frames(false);
    const int LatencyMode=Cap.reflex ? Latency(Settings.reflex) : 0;
    const bool UsingDLSS=Cap.dlss && SuperResolution(Settings.aa==DLSS);
    if(Settings.aa==DLSS && !UsingDLSS)
    {
        Display.manual.aa=Settings.aa=TSR;
        Cap.dlss=false;
        UE_LOG(LogTemp,Warning,TEXT("RivWay DLSS unavailable, restored native antialiasing"));
    }
    Values(Settings,Cap,bOptimizeRendering,AdaptiveViewport);
    ApplySharpness();
    const bool Generating=Settings.frames && LatencyMode!=0 && Frames(true);
    if(Settings.frames && !Generating) Display.manual.frames=0;
    UE_LOG(LogTemp,Display,TEXT("RivWay picture | preset=%d world=%d shadows=%d filter=%d water=%d aa=%d percent=%.2f reflex=%d DLSS=%d FG=%d adaptive=%d"),
        GraphicsMode(),Settings.distance,Settings.shadows,FilterSamples[Settings.filter],Settings.water,
        Settings.aa,Settings.Percent(Cap),LatencyMode,int(UsingDLSS),int(Generating),int(Settings.Adaptive(Cap)));
}

void FRivGame::StoreRendering()
{
    using namespace RivRendering;
    if(!Storage || !GConfig || bDemo || bCheck || bCapture) return;
    GConfig->SetInt(Section,TEXT("SceneSharpness"),SceneSharpness,GGameUserSettingsIni);
    GConfig->SetInt(Section,TEXT("MotionStrength"),MotionStrength,GGameUserSettingsIni);
    GConfig->SetInt(Section,TEXT("ColourLook"),ColourLook,GGameUserSettingsIni);
    GConfig->SetInt(Section,TEXT("TimeOfDay"),Atmosphere.period,GGameUserSettingsIni);
    GConfig->SetInt(Section,TEXT("Weather"),Atmosphere.forecast,GGameUserSettingsIni);
    GConfig->SetBool(Section,TEXT("Optimize"),bOptimizeRendering,GGameUserSettingsIni);
    GConfig->SetBool(Section,TEXT("Custom"),Display.custom,GGameUserSettingsIni);
    GConfig->SetBool(Section,TEXT("Edited"),Display.edited,GGameUserSettingsIni);
    for(const auto& Item:Local)
        GConfig->SetInt(Section,Item.Key,Display.manual.*(Item.Field),GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

void FRivGame::CloseRendering()
{
    using namespace RivRendering;
    UnbindViewport(AdaptiveViewport);
    if(IsEngineExitRequested()) return;
    if(Display.gpu.frames) Frames(false);
    if(Display.gpu.dlss) SuperResolution(false);
    if(Display.gpu.reflex) Latency(0);
    Values(Picture(),Display.gpu,bOptimizeRendering,AdaptiveViewport,true);
    ApplySharpness(true);
}
