#pragma once
#include "CoreMinimal.h"
#include "RoadSession.h"

class UProceduralMeshComponent;
class UMaterialInterface;

// All marks, plumes and brief impact sparks share one depth-tested dynamic
// draw. No decals, particles or actors are spawned per frame.
class FTyreEffects
{
public:
    bool HasTracks() const { return Drawing && Quads>2 && Axles[0].Sliding; }
    bool Create(AActor* Owner,UMaterialInterface* Material);
    void Update(const RivWay::RoadSession& Game,const RivWay::Car& Local,
                const RivWay::Car* Friend,int FriendModel,double Dt,bool Visible);
private:
    static constexpr int Segments=480,Particles=144;
    struct FTread
    {
        FVector A,B,C,D;
        double Alpha=0,Travel=0,Age=0;
    };
    struct FEmission
    {
        FVector Centre,Velocity;
        double Life=0,Age=0,Size=0,Opacity=0;
        bool Spark=false,Gravel=false;
    };
    struct FAxle
    {
        FVector Edge[4];
        double Travel=0,LastPuff=0;
        bool Sliding=false;
    };
    FAxle Axles[RivWay::BotCount+2]{};
    FTread Marks[Segments]{};
    FEmission Puffs[Particles]{};
    int Start=0,Dust=0,Quads=0;
    bool Drawing=false;
    double Hit=0;
    FRandomStream Noise{481516};
    UProceduralMeshComponent* Mesh=nullptr;
    TArray<FVector> Points;
    TArray<FVector2D> UV;
    TArray<FColor> Tint;
    void Track(int Index,const RivWay::Car& State,int Model,double Dt);
    void Burst(const RivWay::Car& State,int Model);
    void Quad(FVector A,FVector B,FVector C,FVector D,FColor Color,double X,double Y=0,double H=1);
};
