#pragma once
#include "CoreMinimal.h"
#include "DrivePair.h"

class FDriveLobby
{
public:
    FDriveLobby();
    ~FDriveLobby();
    void Tick(RivWay::Car& Car, RivWay::Input Keys, double Dt, bool Invite, bool Leave, bool Test);
    FString Status() const;
    const RivWay::Car* Other() const;
    bool Hosting() const;
private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};
