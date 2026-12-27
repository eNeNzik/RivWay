#pragma once

#include "CoreMinimal.h"
#include "HAL/ThreadSafeCounter.h"
#include "Sound/SoundWaveProcedural.h"
#include "MotorSound.h"
#include "RoadAudio.generated.h"

struct FRivGame;
class APadCar;
class UAudioComponent;

// Owned by UE's playing audio component. The mixer sees only immutable
// control values, never the pawn, UI, traffic array or Steam callbacks.
UCLASS(Transient)
class URivMotorWave final : public USoundWaveProcedural
{
    GENERATED_BODY()
public:
    explicit URivMotorWave(const FObjectInitializer& Initializer);
    void Submit(const RivWay::SoundFrame& Frame);
    int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio,int32 NumSamples) override;
    int Blocks() const { return Rendered.GetValue(); }
private:
    FCriticalSection Lock;
    RivWay::SoundFrame Pending;
    RivWay::MotorSound Motor;
    FThreadSafeCounter Rendered;
};

struct FRivAudio
{
    void Start(APadCar& Car,bool SilentProbe);
    void Update(const FRivGame& Game,const APadCar& Car);
    void Stop();
    bool Playing() const;
    static bool Verify(APadCar& Car);
private:
    TWeakObjectPtr<URivMotorWave> Wave;
    TWeakObjectPtr<UAudioComponent> Component;
    bool bProbe=false,bReady=false,bDriving=false,bCrash=false;
    int LastPage=-1,LastEvent=-1,LastGate=0,LastDialog=0;
    int LastFocus[9]{};
    double LastLife=0,LastService=0,LastFlash=0;
};
