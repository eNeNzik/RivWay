#pragma once
#include "CoreMinimal.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "RenderTimer.h"
#include "RHIStats.h"
#include "ContentStreaming.h"
#include "Engine/Texture2D.h"
#include "HAL/IConsoleManager.h"
#include "UObject/UObjectIterator.h"

// Optional gallery sampler. Read completed frame counters only. There
// is no render-thread flush or blocking GPU query on the measured path.
struct FRivFrameMeter
{
    double Start=0.,Last=0.;
    TArray<double> Samples;
    int Count=0;
    double Total[6]{};
    uint64 PeakVRAM=0,Budget=0;
    int OverBudget=0;
    bool bTrace=FParse::Param(FCommandLine::Get(),TEXT("RivWayTimings"));
    struct FTiming { int32 Index; double Wall,Game,Render,RHI,GPU; int32 Draws; uint64 Triangles; };
    TArray<FTiming> Trace;
    double Maximum=0.;
    int Missed=0;
    // Asset iteration and RHI pool queries live outside the measured
    // frames. The optional audit also checks the actual cooked formats.
    static void Residency(const FString& Name)
    {
        FTextureMemoryStats Textures;
        RHIGetTextureMemoryStats(Textures);
        auto& Manager=IStreamingManager::Get();
        auto* Scale=IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
        UE_LOG(LogTemp,Display,TEXT("RivWay pool %s enabled=%d streamingMiB=%.1f fixedMiB=%.1f poolMiB=%.1f pending=%d screen=%.2f"),
            *Name,int(Manager.IsTextureStreamingEnabled()),Textures.StreamingMemorySize/1048576.,
            Textures.NonStreamingMemorySize/1048576.,Textures.TexturePoolSize/1048576.,
            Manager.IsTextureStreamingEnabled() ? Manager.GetRenderAssetStreamingManager().GetNumWantingResources() : -1,
            Scale ? Scale->GetFloat() : -1.f);
        if(!FParse::Param(FCommandLine::Get(),TEXT("RivWayTextureAudit"))) return;
        for(TObjectIterator<UTexture2D> T;T;++T)
        {
            if(!T->GetName().StartsWith(TEXT("T_")) || !T->GetPathName().StartsWith(TEXT("/Game/"))) continue;
            UE_LOG(LogTemp,Display,TEXT("RivWay texture %s %s size=%dx%d fmt=%s resident=%d total=%d fixed=%d virtual=%d"),
                *Name,*T->GetName(),T->GetSizeX(),T->GetSizeY(),GPixelFormats[T->GetPixelFormat()].Name,
                T->GetNumResidentMips(),T->GetNumMips(),int(T->NeverStream),int(T->IsCurrentlyVirtualTextured()));
        }
    }

    // A separate opt-in capture. Timestamp queries can affect timing, so
    // leave this off when collecting frame averages alone.
    static void Detail(UWorld* World,const FString& Label)
    {
#if !UE_BUILD_SHIPPING
        if(!GEngine || !World) return;
        GEngine->Exec(World,TEXT("r.ProfileGPU.ShowUI 0"));
        GEngine->Exec(World,TEXT("r.ProfileGPU.UnicodeOutput 0"));
        GEngine->Exec(World,TEXT("r.ProfileGPU.ShowEmptyQueues 0"));
        GEngine->Exec(World,TEXT("r.ProfileGPU.ThresholdPercent 0.8"));
        UE_LOG(LogTemp,Display,TEXT("RivWay frame capture %s"),*Label);
        GEngine->Exec(World,TEXT("ProfileGPU"));
#endif
    }

    void Record(const FString& Name,int Frame,int Hold)
    {
        if(Frame==0)
        {
            Count=0;
            OverBudget=Missed=0;
            PeakVRAM=Budget=0;
            Maximum=0.;
            Samples.Reset(Hold);
            if(bTrace) Trace.Reset(Hold);
            for(double& Item:Total) Item=0.;
        }
        if(Frame==Hold/3) Start=Last=FPlatformTime::Seconds();
        if(Frame==Hold-5) Residency(Name);
        if(Frame<=Hold/3 || Frame>Hold-6) return;
        const double Now=FPlatformTime::Seconds();
        Samples.Add((Now-Last)*1000.);
        Last=Now;
        // Cached driver-local usage (process, not the entire adapter).
        FRHIMemoryStats Memory;
        RHIGetMemoryStats(Memory);
        PeakVRAM=FMath::Max(PeakVRAM,Memory.UsedLocal);
        Budget=Memory.BudgetLocal;
        OverBudget+=int(Memory.IsOverBudget());
        Maximum=FMath::Max(Maximum,Samples.Last());
        Missed+=int(Samples.Last()>1000./60.);
        ++Count;
        Total[0]+=FPlatformTime::ToMilliseconds(GGameThreadTime);
        Total[1]+=FPlatformTime::ToMilliseconds(GRenderThreadTime);
        Total[2]+=FPlatformTime::ToMilliseconds(GRHIThreadTime);
        Total[3]+=FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
        Total[4]+=GNumDrawCallsRHI[0];
        Total[5]+=GNumPrimitivesDrawnRHI[0];
        if(bTrace)
        {
            Trace.Add(FTiming{Frame,Samples.Last(),FPlatformTime::ToMilliseconds(GGameThreadTime),
                FPlatformTime::ToMilliseconds(GRenderThreadTime),FPlatformTime::ToMilliseconds(GRHIThreadTime),
                FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()),int32(GNumDrawCallsRHI[0]),uint64(GNumPrimitivesDrawnRHI[0])});
        }
        if(Frame!=Hold-6) return;
        const double Duration=(Now-Start)*1000.;
        Samples.Sort();
        const auto Quantile=[&](double P) { return Samples[FMath::CeilToInt(P*Count)-1]; };
        for(double& Value:Total) Value/=Count;
        UE_LOG(LogTemp,Display,TEXT("RivWay meter %s frames=%d wall=%.2f game=%.2f render=%.2f rhi=%.2f gpu=%.2f calls=%.0f primitives=%.0f p50=%.2f p95=%.2f p99=%.2f"),
            *Name,Count,Duration/Count,Total[0],Total[1],Total[2],Total[3],Total[4],Total[5],Quantile(.5),Quantile(.95),Quantile(.99));
        UE_LOG(LogTemp,Display,TEXT("RivWay load %s fps=%.2f low1=%.2f maxMs=%.2f over16=%d peakMiB=%.1f budgetMiB=%.1f overBudget=%d"),
            *Name,1000.*Count/Duration,1000./Quantile(.99),Maximum,Missed,PeakVRAM/1048576.,Budget/1048576.,OverBudget);
        for(const auto& T:Trace)
            UE_LOG(LogTemp,Display,TEXT("RivWay frame %s index=%d ms=%.3f game=%.3f render=%.3f rhi=%.3f gpu=%.3f calls=%d primitives=%llu"),
                *Name,T.Index,T.Wall,T.Game,T.Render,T.RHI,T.GPU,T.Draws,T.Triangles);
    }
};
