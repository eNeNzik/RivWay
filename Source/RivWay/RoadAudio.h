#pragma once

#include "CoreMinimal.h"
#include "HAL/ThreadSafeCounter.h"
#include "Sound/SoundWaveProcedural.h"
#include "MotorSound.h"
#include "PursuitCues.h"
#include "DriveMusic.h"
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
    void Prepare(const RivWay::Radio::Settings& Settings);
    void Submit(const RivWay::SoundFrame& Frame,const RivWay::Radio::Request& Music={});
    int Track() const { return PlayingTrack.GetValue()-1; }
    int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio,int32 NumSamples) override;
    int Blocks() const { return Rendered.GetValue(); }
private:
    FCriticalSection Lock;
    RivWay::SoundFrame Pending;
    RivWay::MotorSound Motor;
    TSharedPtr<struct FRivScore,ESPMode::ThreadSafe> Score;
    RivWay::Radio::Request NextSong,Song;
    FThreadSafeCounter Rendered,PlayingTrack;
};

struct FRivAudio
{
    void Start(APadCar& Car,bool SilentProbe,const RivWay::Radio::Settings& Settings);
    void StartReplay(APadCar& Car,bool Score,const RivWay::Radio::Settings& Settings);
    void Update(FRivGame& Game,const APadCar& Car,double Dt);
    void Stop();
    bool Playing() const;
    static bool Verify(APadCar& Car);
private:
    TSharedPtr<struct FRivRaceMix> Take;
    TWeakObjectPtr<URivMotorWave> Wave;
    TWeakObjectPtr<UAudioComponent> Component;
    bool bProbe=false,bReady=false,bDriving=false,bCrash=false,bGarage=false;
    int LastPage=-1,LastEvent=-1,LastGate=0,LastDialog=0;
    int LastFocus[9]{};
    TArray<RivWay::Field::Transmission> TrafficGears;
    RivWay::FX::Cues Pursuit;
    double LastLife=0,LastService=0,LastFlash=0;
};
