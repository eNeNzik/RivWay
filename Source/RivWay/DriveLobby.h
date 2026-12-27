#pragma once
#include "CoreMinimal.h"
#include "DrivePair.h"
namespace RivWay { class RoadSession; struct DriverStyle; }

class FDriveLobby
{
public:
    FDriveLobby();
    ~FDriveLobby();
    void Control(bool Invite,bool Leave,bool Test=false);
    void Play(RivWay::RoadSession& Session,RivWay::Car& Car,RivWay::Input Keys,double Dt,bool Pause);
    void Tick(RivWay::Car& Car, RivWay::Input Keys, double Dt, bool Invite, bool Leave, bool Test);
    FString Status() const;
    FString FriendName() const;
    const RivWay::DriverStyle& Style() const;
    const RivWay::Car* Other() const;
    bool FriendBoost() const;
    bool Active() const;
    bool Visiting() const;
    bool Waiting() const;
    bool Hosting() const;
private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};
