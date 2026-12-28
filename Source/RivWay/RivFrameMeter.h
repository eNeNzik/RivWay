#pragma once
#include "CoreMinimal.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "RenderTimer.h"
#include "RHIStats.h"

// Optional gallery sampler. Read completed frame counters only. There
// is no render-thread flush or blocking GPU query on the measured path.
struct FRivFrameMeter
{
    double Start=0.;
    int Count=0;
    double Total[6]{};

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
            for(double& Item:Total) Item=0.;
        }
        if(Frame==Hold/3) Start=FPlatformTime::Seconds();
        if(Frame<=Hold/3 || Frame>Hold-6) return;
        ++Count;
        Total[0]+=FPlatformTime::ToMilliseconds(GGameThreadTime);
        Total[1]+=FPlatformTime::ToMilliseconds(GRenderThreadTime);
        Total[2]+=FPlatformTime::ToMilliseconds(GRHIThreadTime);
        Total[3]+=FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
        Total[4]+=GNumDrawCallsRHI[0];
        Total[5]+=GNumPrimitivesDrawnRHI[0];
        if(Frame!=Hold-6) return;
        const double Duration=(FPlatformTime::Seconds()-Start)*1000.;
        for(double& Value:Total) Value/=Count;
        UE_LOG(LogTemp,Display,TEXT("RivWay meter %s frames=%d wall=%.2f game=%.2f render=%.2f rhi=%.2f gpu=%.2f calls=%.0f primitives=%.0f"),
            *Name,Count,Duration/Count,Total[0],Total[1],Total[2],Total[3],Total[4],Total[5]);
    }
};
