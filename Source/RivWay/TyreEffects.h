#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "TyreSurface.h"
#include "WeatherCycle.h"
#include "ImpactSurface.h"
#include "BoostPlume.h"

class UMaterialInterface;

// Two shared, independent batches across the whole fleet. Actual tyre marks
// receive surface lighting. Airborne sprites stay in the cheaper unlit pass.
class FTyreEffects
{
public:
    // Collected by the same observer that places sparks and wheel spray.
    // Read on the game thread only, for the current update.
    struct FRoadNoise
    {
        float Slip=0,Brake=0,Wet=0,Dirt=0,Sand=0,Splash=0,SplashSide=0;
    };
    const RivWay::Weather::PanelFilm& Panel(int Index) const { return Axles[Index].Water; }
    const FRoadNoise& NoiseAt(int Index) const { return Axles[Index].Sound; }
    TConstArrayView<RivWay::ImpactFX::Strike> Contacts() const { return MakeArrayView(Hits,HitCount); }
    void Clear(bool Clean);
    FString Summary() const;
    bool HasTracks() const { return Writing && LocalMarks; }
    bool Create(AActor* Owner,UMaterialInterface* Material,UMaterialInterface* Print);
    void RearAxle(int Index,const FTransform& Body,const FVector& Left,const FVector& Right);
    void Exhaust(int Index,const FTransform& Body,const FVector* Ports,const RivWay::Car& Car,
                 double Clock,bool Boost);
    void Update(const RivWay::RoadSession& Game,const RivWay::Car& Local,
                const RivWay::Car* Friend,int FriendModel,double Dt,bool Visible,double Pedal,double Rain,double Sunlight,int RemotePaint,float FallingRain,float StandingWater);
    const RivWay::WheelFX::Film& BodyFilm(int Index) const { return Axles[Index].Observer.film; }
private:
    static constexpr int Segments=1024,Paths=336,Shards=512,Spatter=208,Particles=Paths+Shards+Spatter;
    static constexpr int JetQuads=2*(RivWay::BoostPlume::Parcels+RivWay::BoostPlume::Sparks+2);
    struct FJet
    {
        RivWay::BoostPlume Burn;
        FVector Exit[2]{},Axis{},Side{},Up{};
        double Time=0.,Speed=0.,Slip=0.;
        bool Seen=false,Boost=false;
    };
    FJet Jets[RivWay::BotCount+2]{};
    int Burning=0;
    static constexpr int FireQuads=60;
    void WreckFire(const RivWay::Motorist& Bot,const FVector& Eye,const FVector& Right,const FVector& Up);
    void Flames(const FVector& Eye,const FVector& Right,const FVector& Up,double Dt);
    // U selects an airborne sprite on M_TyreFX. M_Tread has its own UVs.
    enum class EKind : uint8
    {
        Rubber=0, Smoke=2, Spark=4, Sand=6, Loam=8, Shingle=10,
        Chip=12, Chaff=14, Haze=16, Rut=18, Fragment=20, Splinter=22, Glass=24, Leaf=26, Strip=28, Mist=30,
        Heat=42, Enamel=44, Drop=46, Grit=48, Powder=50, Fibre=52, Husk=54, Spall=56
    };
    struct FTread
    {
        FVector A,B,C,D;
        double Alpha=0,Travel=0,Age=0;
        double Water=0.;
        bool Sand=false;
        EKind Kind=EKind::Rubber;
    };
    struct FEmission
    {
        FVector Centre,Velocity,Step;
        double Life=0,Age=0,Size=0,Opacity=0,Angle=0,Spin=0,Base=0;
        FColor Shade;
        uint8 Bounces=0;
        bool Upper=false;
        EKind Kind=EKind::Smoke;
    };
    struct FWheel
    {
        FVector A,B;
        RivWay::WheelFX::Patch Source{};
        double Travel=0,Delay=0;
        bool Writing=false;
        EKind Kind=EKind::Rubber;
    };
    struct FAxle
    {
        RivWay::WheelFX::Observer Observer;
        FRoadNoise Sound;
        RivWay::Weather::PanelFilm Water;
        FWheel Wheels[4];
        RivWay::WheelFX::WaterCrossing Pools[2];
        RivWay::Point Rear[2]{};
        bool Placed=false;
        void Stop(bool Clean)
        {
            Observer.Break(Clean);
            Sound={};
            for(auto& Pool:Pools) Pool={};
            if(Clean) Water={};
            Placed=false;
            for(auto& Wheel:Wheels) { Wheel.Writing=false; Wheel.Delay=0; }
        }
    };
    double Precipitation=0.,Pooled=0.;
    int SplashHead=0;
    FAxle Axles[RivWay::BotCount+2]{};
    FTread Marks[Segments]{};
    FEmission Puffs[Particles]{};
    int Start=0,Dust=0,Debris=Paths,Quads=0;
    bool Drawing=false,Writing=false,LocalMarks=false;
    UProceduralMeshComponent* Ribbon=nullptr;
    TArray<FVector> Footprint,Basis;
    TArray<FProcMeshTangent> Ribs;
    TArray<FVector2D> Pattern;
    TArray<FColor> Pressure;
    void PaintMarks(double Dt,const FVector& Eye);
    // A bounded, session-local set of guardrail marks. No edits to
    // instanced scenery or collision geometry are needed on impact.
    static constexpr int ScarLimit=16;
    UProceduralMeshComponent* Guardrail=nullptr;
    FVector Scars[ScarLimit]{};
    int NextScar=0,ScarCount=0;
    void MarkRail(const RivWay::ImpactFX::Strike& Impact);
    double Wet=0.,Light=1.;
    int LastMaterial=-1;
    RivWay::ImpactFX::Witnesses Events;
    RivWay::ImpactFX::Strike Hits[RivWay::ImpactFX::Witnesses::Slots]{};
    int HitCount=0;
    FRandomStream Noise{481516};
    UProceduralMeshComponent* Mesh=nullptr;
    TArray<FVector> Points;
    TArray<FVector2D> UV;
    TArray<FColor> Tint;
    void Track(int Index,const RivWay::Car& State,int Model,double Dt,double Pedal=-1.,double Skid=0.);
    void Trail(FWheel& Wheel,const RivWay::WheelFX::Patch& Surface,EKind Kind,
               RivWay::Point Across,double Alpha,bool Main,double Moisture);
    void Spray(const RivWay::WheelFX::Trace& Path,int Wheel,double Velocity,double Smoke,
               double Dirt,double Haze,double Water,bool Grit,const FVector& Step);
    void Splash(const RivWay::WheelFX::Ripple& Wave,RivWay::Point Direction,bool Left,double Speed,bool Upper);
    void Burst(const RivWay::ImpactFX::Strike& Impact,FColor Paint,FColor Other);
    void Quad(FVector A,FVector B,FVector C,FVector D,FColor Color,double X,double Y=0,double H=1);
};
