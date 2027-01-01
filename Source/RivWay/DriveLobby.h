#pragma once
#include "CoreMinimal.h"
#include "DrivePair.h"
namespace RivWay { class RoadSession; struct DriverStyle; struct Reward; struct AirPose; struct IslandMotion; }

class APlayerController;
struct FJoinableDrive
{
    FString Name;
    uint64 Owner=0,Room=0;
    int Seats=0,Limit=0;
};

struct FRivDriver
{
    uint64 Id=0;
    FString Name;
    RivWay::Car Car;
    int Model=0,Paint=0,Rims=0,Stripe=0;
    FString Plate;
    bool Lights=false,Boost=false;
    double Condition=1.;
};

class FDriveLobby
{
public:
    static bool CheckGroup();
    FDriveLobby();
    ~FDriveLobby();
    void Control(bool Invite,bool Leave,bool Test=false);
    void FindDrives(TArray<FJoinableDrive>& Out) const;
    void Join(const FJoinableDrive& Drive);
    void ToggleAccess();
    bool SetLimit(int Limit);
    bool SetChecks(int Mode);
    int Checks() const;
    int Members() const;
    void Roster(TArray<FString>& Names,TArray<bool>& Accepted) const;
    int Capacity() const;
    const TArray<FRivDriver>& Drivers() const;
    bool Connected() const;
    void InviteEvent(int Event);
    bool StartEvent(RivWay::RoadSession& Run,RivWay::Car& Car,int Event);
    int Respond(bool Accept);
    int PendingEvent() const;
    int InvitedEvent() const;
    FString Accepted() const;
    const TArray<FString>& ChatLines() const;
    double ChatTime() const;
    bool InputOpen() const;
    bool HandleChat(APlayerController* PC);
    bool FriendsOnly() const;
    bool Online() const;
    void Play(RivWay::RoadSession& Session,RivWay::Car& Car,RivWay::Input Keys,double Dt,bool Pause);
    void Tick(RivWay::Car& Car, RivWay::Input Keys, double Dt, bool Invite, bool Leave, bool Test);
    FString Status() const;
    FString FriendName() const;
    const RivWay::DriverStyle& Style() const;
    const RivWay::Car* Other() const;
    bool FriendBoost() const;
    RivWay::AirPose FriendBody() const;
    bool FriendLights() const;
    void Lights(bool On);
    double SceneTime(double Local);
    RivWay::IslandMotion& Wind();
    void Deploy(RivWay::RoadSession& Session,const RivWay::Car& Car,int Slot);
    bool Challenge(RivWay::RoadSession& Session,RivWay::Car& Car);
    int DuelTarget(const RivWay::RoadSession& Session,const RivWay::Car& Car) const;
    double Invitation() const;
    bool TakeResult(RivWay::Reward& Result);
    void Park(bool Enter);
    bool Parked() const;
    double FriendCondition() const;
    bool Active() const;
    bool Visiting() const;
    bool Waiting() const;
    bool Hosting() const;
private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};
