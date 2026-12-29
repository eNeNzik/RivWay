#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "Containers/Ticker.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

#if PLATFORM_WINDOWS
#include "GenericPlatform/GenericApplication.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "RenderSetup.h"
#include "UnrealEngine.h"
// Keep legacy Win32 memory qualifiers local to this translation unit.
// Unreal's unity build can include other source files after this one.
#pragma push_macro("near")
#pragma push_macro("far")
#include "Windows/WindowsHWrapper.h"
#pragma pop_macro("far")
#pragma pop_macro("near")

namespace
{
// Resolution is preloaded before Slate enables per-monitor DPI awareness.
// Measure the intended display again in physical pixels, before the game
// viewport opens. Never change the desktop mode or an explicit launch size.
void StartAtDesktopSize()
{
    const TCHAR* Args=FCommandLine::Get();
    FString Resolution;
    if(!FApp::IsGame() || GIsEditor || IsRunningCommandlet() || IsRunningDedicatedServer() ||
       !FPlatformApplicationMisc::IsHighDPIAwarenessEnabled() ||
       FParse::Param(Args,TEXT("Windowed")) || FParse::Param(Args,TEXT("ForceRes")) ||
       FParse::Param(Args,TEXT("NullRHI")) || FParse::Param(Args,TEXT("NoHighDPI")) ||
       FParse::Value(Args,TEXT("Res="),Resolution)) return;
    int32 Explicit=0;
    if(FParse::Value(Args,TEXT("ResX="),Explicit) || FParse::Value(Args,TEXT("ResY="),Explicit)) return;

    const bool Offscreen=FParse::Param(Args,TEXT("RenderOffscreen"));
    // The null application exposes a synthetic work area. Resolve it on
    // the same physical monitor as a normal unforced desktop launch.
    int32 W=::GetSystemMetrics(SM_CXSCREEN),H=::GetSystemMetrics(SM_CYSCREEN);
    int32 Dpi=FMath::RoundToInt(96.f*FPlatformApplicationMisc::GetDPIScaleFactorAtPoint(0,0));
    if(!Offscreen)
    {
        FDisplayMetrics Metrics;
        FDisplayMetrics::RebuildDisplayMetrics(Metrics);
        const int32 Index=GSystemResolution.MonitorIndex;
        if(Metrics.MonitorInfo.IsValidIndex(Index))
        {
            const auto& Monitor=Metrics.MonitorInfo[Index];
            W=Monitor.DisplayRect.Right-Monitor.DisplayRect.Left;
            H=Monitor.DisplayRect.Bottom-Monitor.DisplayRect.Top;
            Dpi=FPlatformApplicationMisc::GetMonitorDPI(Monitor);
        }
    }
    if(W<640 || H<360) return;
    constexpr auto Section=TEXT("/Script/Engine.GameUserSettings");
    int32 OldW=0,OldH=0,Mode=int32(EWindowMode::WindowedFullscreen);
    GConfig->GetInt(Section,TEXT("ResolutionSizeX"),OldW,GGameUserSettingsIni);
    GConfig->GetInt(Section,TEXT("ResolutionSizeY"),OldH,GGameUserSettingsIni);
    GConfig->GetInt(Section,TEXT("FullscreenMode"),Mode,GGameUserSettingsIni);
    const bool Legacy=Mode==int32(EWindowMode::Windowed) &&
        RivWay::Graphics::ScaledDesktop(OldW,OldH,W,H,Dpi);
    const bool Default=Mode==int32(EWindowMode::WindowedFullscreen) || (OldW<=0 && OldH<=0);
    if(!Default && !Legacy) return;
    UE_LOG(LogTemp,Display,TEXT("RivWay display | desktop=%dx%d dpi=%d saved=%dx%d legacy=%d"),
        W,H,Dpi,OldW,OldH,int(Legacy));
    if(!Offscreen && (Legacy || OldW!=W || OldH!=H))
    {
        // Keep the engine's next settings save in sync with the first window.
        GConfig->SetInt(Section,TEXT("FullscreenMode"),int32(EWindowMode::WindowedFullscreen),GGameUserSettingsIni);
        GConfig->SetInt(Section,TEXT("LastConfirmedFullscreenMode"),int32(EWindowMode::WindowedFullscreen),GGameUserSettingsIni);
        for(const auto* Key:{TEXT("ResolutionSizeX"),TEXT("LastUserConfirmedResolutionSizeX")})
            GConfig->SetInt(Section,Key,W,GGameUserSettingsIni);
        for(const auto* Key:{TEXT("ResolutionSizeY"),TEXT("LastUserConfirmedResolutionSizeY")})
            GConfig->SetInt(Section,Key,H,GGameUserSettingsIni);
    }
    FSystemResolution::RequestResolutionChange(W,H,Offscreen ? EWindowMode::Windowed : EWindowMode::WindowedFullscreen);
    IConsoleManager::Get().CallAllConsoleVariableSinks();
}
}
#endif

class FRivWayModule : public FDefaultGameModuleImpl
{
    FTSTicker::FDelegateHandle StopWatch;
public:
    virtual void StartupModule() override
    {
        FDefaultGameModuleImpl::StartupModule();
#if PLATFORM_WINDOWS
        StartAtDesktopSize();
#endif
#if WITH_EDITOR
        int32 Port = 0;
        if (FParse::Param(FCommandLine::Get(),TEXT("RivWayBridge")) &&
            FParse::Value(FCommandLine::Get(),TEXT("ModelContextProtocolPort="),Port) && Port>0)
        {
            const FString StopPath = FPaths::ProjectSavedDir() / TEXT("RivWayMCP")
                / FString::Printf(TEXT("stop-%d"), Port);
            StopWatch = FTSTicker::GetCoreTicker().AddTicker(
                FTickerDelegate::CreateLambda([StopPath](float)
                {
                    if (!IFileManager::Get().FileExists(*StopPath)) return true;
                    FPlatformMisc::RequestExit(false);
                    return false;
                }), 0.5f);
        }
#endif
    }
    virtual void ShutdownModule() override
    {
        FTSTicker::GetCoreTicker().RemoveTicker(StopWatch);
        FDefaultGameModuleImpl::ShutdownModule();
    }
};
IMPLEMENT_PRIMARY_GAME_MODULE(FRivWayModule, RivWay, "RivWay");
