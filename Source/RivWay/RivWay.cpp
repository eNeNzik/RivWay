#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"
#include "Containers/Ticker.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

class FRivWayModule : public FDefaultGameModuleImpl
{
    FTSTicker::FDelegateHandle StopWatch;
public:
    virtual void StartupModule() override
    {
        FDefaultGameModuleImpl::StartupModule();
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
