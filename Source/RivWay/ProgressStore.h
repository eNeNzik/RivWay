#pragma once
#include "CoreMinimal.h"
#include "SaveBlob.h"

class APadCar;
struct FRivGame;

class FProgressStore
{
public:
    using Blob=RivWay::SaveBlob;
    using Bytes=RivWay::Archive::Bytes;
    void Open(FRivGame& Game,APadCar& Car);
    void Tick(FRivGame& Game,APadCar& Car,float Dt);
    void Save(FRivGame& Game,APadCar& Car,bool Final=false);
    void Resolve(FRivGame& Game,APadCar& Car,int Choice);
    bool Disputed() const { return Alternatives[0] && Alternatives[1]; }
    const Blob& Alternative(int Which) const { return *Alternatives[Which]; }
    static bool Verify(const FRivGame& Game,const APadCar& Car,bool Cloud);
private:
    TSharedPtr<Blob> Alternatives[2];
    FString Directory,File,State;
    Bytes Pending;
    uint64 Account=0,Version=0,Serial=0,Accepted=0,CloudHead=0;
    uint64 InFlight=0,Writing=0;
    int LastGate=0;
    double SinceDisk=0,SinceCloud=0,NextAttempt=0,CheckTimer=0;
    bool bBlocked=false,bOnline=false,bStarted=false,bHadSave=false;
    bool CloudRead(Blob& Remote,bool& Exists);
    void Submit(bool Final);
    void Poll();
    void Complete(uint64 Token);
    void Load(FRivGame& Game,APadCar& Car,const Blob& Data);
    bool LocalCopy(const Blob& Data,const Bytes& Encoded);
    static Blob Snapshot(const FRivGame& Game,const APadCar& Car);
};
