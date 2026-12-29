#include "TyreEffects.h"
#include "VehicleContact.h"
#include "Pavement.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

bool FTyreEffects::Create(AActor* Owner,UMaterialInterface* Material)
{
    if(!Owner || !Material) return false;
    Mesh=NewObject<UProceduralMeshComponent>(Owner);
    Owner->AddInstanceComponent(Mesh);
    Mesh->SetupAttachment(Owner->GetRootComponent());
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetCastShadow(false);
    Mesh->SetMaterial(0,Material);
    Mesh->SetVisibility(false);
    Mesh->RegisterComponent();
    constexpr int Count=Segments+Particles;
    Points.Init(FVector::ZeroVector,Count*4);
    UV.Init(FVector2D::ZeroVector,Count*4);
    Tint.Init(FColor::Transparent,Count*4);
    TArray<int32> Triangles;
    Triangles.Reserve(Count*6);
    for(int I=0;I<Count*4;I+=4) Triangles.Append({I,I+1,I+2,I,I+2,I+3});
    Mesh->CreateMeshSection(0,Points,Triangles,{},UV,Tint,{},false);
    return true;
}

void FTyreEffects::Quad(FVector A,FVector B,FVector C,FVector D,FColor Color,double X,double Y,double H)
{
    const int I=Quads++*4;
    Points[I]=A; Points[I+1]=B; Points[I+2]=C; Points[I+3]=D;
    UV[I]={X,Y}; UV[I+1]={X+.9999,Y}; UV[I+2]={X+.9999,Y+H}; UV[I+3]={X,Y+H};
    for(int J=0;J<4;++J) Tint[I+J]=Color;
}

void FTyreEffects::RearAxle(int Index,const FTransform& Body,const FVector& Left,const FVector& Right,double HalfWidth)
{
    // Use the same sockets as the wheel meshes, including civilian bodies.
    auto& Slot=Axles[Index];
    Slot.Patch[0]=Body.TransformPosition(FVector(Left.X,Left.Y,0.));
    Slot.Patch[1]=Body.TransformPosition(FVector(Right.X,Right.Y,0.));
    Slot.Across=Body.GetUnitAxis(EAxis::Y)*HalfWidth;
    Slot.Placed=true;
}

void FTyreEffects::Track(int Index,const RivWay::Car& State,double Dt,double Skid)
{
    auto& Slot=Axles[Index];
    const double Speed=std::abs(State.speed);
    const bool Burning=State.Burnout();
    if(!Slot.Placed || (!Burning && Speed<2.))
    {
        Slot.Sliding=Slot.Marked=false;
        return;
    }
    const RivWay::Point Pos{State.x,State.y};
    const auto Road=RivWay::DrivingRoad(Pos,State.mainRoad);
    const double Soil=RivWay::ShoulderLoad(Road,Pos)*RivWay::Smooth((Speed-5.)/22.);
    const double Sideways=FMath::Abs(std::sin(State.slip))*Speed;
    const double Slide=FMath::Max(Skid,FMath::Max(State.Drifting() ? .56 : 0.,RivWay::Smooth((Sideways-.9)/6.)));
    const double Energy=Burning ? 1. : FMath::Max(Slide,Soil);
    if(Energy<.026)
    {
        Slot.Sliding=Slot.Marked=false;
        return;
    }
    const RivWay::Point Nose{std::cos(State.heading),std::sin(State.heading)};
    FVector Edge[4];
    for(int I=0;I<4;++I)
    {
        Edge[I]=Slot.Patch[I/2]+Slot.Across*(I%2 ? 1. : -1.);
        Edge[I].Z=100.*RivWay::Pavement::Height({Edge[I].X*.01,Edge[I].Y*.01},State.mainRoad)+1.4;
    }
    const double Length=Slot.Sliding ? (Edge[0]-Slot.Edge[0]).Size()*.01 : 0.;
    if(!Burning && Slot.Sliding && Length<.35) return;
    // Do not bridge a respawn, a garage exit or a network correction.
    Slot.Marked=Length>=.35 && Length<FMath::Min(8.,1.+1.7*Speed*Dt) && Slide>.025 && Soil<.22;
    if(Slot.Marked)
    {
        for(int I:{0,2})
        {
            Marks[Start]={Slot.Edge[I],Slot.Edge[I+1],Edge[I+1],Edge[I],.19+.73*Energy,Slot.Travel,0};
            Start=(Start+1)%Segments;
        }
        Slot.Travel+=Length;
    }
    else Slot.Travel=0;
    Slot.Sliding=true;
    for(int I=0;I<4;++I) Slot.Edge[I]=Edge[I];
    // A stationary burnout emits on a timer, with no distance travelled.
    Slot.LastPuff-=Burning ? Dt : FMath::Max(Dt,Length/Speed);
    if(Slot.LastPuff>0) return;
    Slot.LastPuff=.024+.019*(1-Energy);
    for(int I:{0,2})
    {
        auto& P=Puffs[Dust++%Particles];
        P.Centre=(Edge[I]+Edge[I+1])*.5+FVector(0,0,19);
        P.Velocity=FVector(Nose.x,Nose.y,0)*(Burning ? -185. : State.speed*16)+
            FVector(Noise.FRandRange(-90,90),Noise.FRandRange(-90,90),Noise.FRandRange(83,146));
        P.Life=Noise.FRandRange(.55f,.95f)+(Burning ? .55 : 0.);
        P.Age=0; P.Size=Noise.FRandRange(38,65);
        P.Opacity=(Soil>.15 ? .447 : .335)*Energy;
        P.Spark=false;
        P.Gravel=Soil>.15;
    }
}

void FTyreEffects::Burst(const RivWay::Car& State,int Model)
{
    const auto Side=State.slip>=0 ? -1. : 1.;
    const RivWay::Point Forward{std::cos(State.heading),std::sin(State.heading)};
    const auto At=RivWay::Point{State.x,State.y}+Forward*(RivWay::HalfLengthCm[Model]*.0085)+
                  Forward.normal()*(RivWay::HalfWidthCm[Model]*.009*Side);
    const auto Dir=State.Direction();
    for(int I=0;I<18;++I)
    {
        auto& P=Puffs[Dust++%Particles];
        P.Centre=FVector(At.x,At.y,RivWay::Pavement::Height(At,State.mainRoad)+.49)*100;
        P.Velocity=FVector(Dir.x,Dir.y,0)*State.speed*51+
            FVector(Noise.FRandRange(-650,650),Noise.FRandRange(-650,650),Noise.FRandRange(-190,432));
        P.Life=Noise.FRandRange(.13f,.44f);
        P.Age=0; P.Size=Noise.FRandRange(.76f,1.65f);
        P.Opacity=.99;
        P.Spark=true;
    }
}

void FTyreEffects::Update(const RivWay::RoadSession& Game,const RivWay::Car& Local,
                          const RivWay::Car* Friend,double Dt,bool Visible)
{
    if(!Mesh) return;
    if(!Visible)
    {
        if(Drawing) Mesh->SetVisibility(false);
        Drawing=false; Hit=0;
        for(auto& Axle:Axles) Axle={};
        for(auto& P:Puffs) P.Life=0;
        for(auto& M:Marks) M.Alpha=0;
        return;
    }
    const auto* PC=Mesh->GetWorld()->GetFirstPlayerController();
    if(!PC || !PC->PlayerCameraManager) return;
    const FRotationMatrix View(PC->PlayerCameraManager->GetCameraRotation());
    const auto Right=View.GetUnitAxis(EAxis::Y),Up=View.GetUnitAxis(EAxis::Z);
    if(Dt>0)
    {
        const auto& Shot=Game.crash;
        // A rolling chassis can touch the ground with its roof or side.
        // Start a new strip only when the tyres are back on the tarmac.
        if(Shot.Sliding() && (Shot.lift>.001 || std::cos(Shot.roll)<.995))
            Axles[0].Sliding=Axles[0].Marked=false;
        else Track(0,Local,Dt,Shot.Sliding() ? .82 : Shot.tracking ? .47 :
                   Game.phase==RivWay::Phase::Intro ? .35 : 0.);
        if(Friend) Track(1,*Friend,Dt); else Axles[1].Sliding=false;
        for(int I=0;I<RivWay::BotCount;++I)
        {
            const auto& B=Game.bots[I];
            if(B.active && !Game.Concealed(B) && (B.Pos()-RivWay::Point{Local.x,Local.y}).length()<105)
                Track(I+2,B.body,Dt,Game.phase==RivWay::Phase::Intro && B.competitor ? .35 : 0.);
            else Axles[I+2].Sliding=false;
        }
        if(Game.hitFlash>Hit && Local.speed>8) Burst(Local,Game.profile.selected);
    }
    for(auto& Axle:Axles) Axle.Placed=false;
    Hit=Game.hitFlash;
    const auto Old=Quads;
    Quads=0;
    for(auto& M:Marks)
    {
        if(!M.Alpha) continue;
        M.Age+=Dt;
        if(M.Age>=7.) { M.Alpha=0; continue; }
        const double Opacity=M.Alpha*RivWay::Smooth((7.-M.Age)*.62);
        Quad(M.A,M.B,M.C,M.D,FColor(8,10,12,uint8(Opacity*255)),0,M.Travel,(M.A-M.D).Size()*.01);
    }
    for(auto& P:Puffs)
    {
        if(P.Age>=P.Life) continue;
        P.Centre+=P.Velocity*Dt;
        P.Age+=Dt;
        const double Age=FMath::Min(1.,P.Age/P.Life);
        const uint8 A=uint8(255*P.Opacity*(1-RivWay::Smooth(Age)));
        FVector X,Y;
        if(P.Spark)
        {
            P.Velocity.Z-=981*Dt;
            X=(P.Velocity^View.GetUnitAxis(EAxis::X)).GetSafeNormal()*P.Size;
            Y=P.Velocity*.013;
        }
        else
        {
            const double Size=P.Size*(.73+2.8*Age);
            X=Right*Size;
            Y=Up*Size*.84;
            P.Velocity*=std::exp(-Dt*1.9);
        }
        const auto C=P.Centre;
        Quad(C-X-Y,C+X-Y,C+X+Y,C-X+Y,P.Spark ? FColor(255,121,15,A) :
             P.Gravel ? FColor(181,147,108,A) : FColor(184,198,208,A),P.Spark ? 4 : 2);
    }
    if((Quads>0)!=Drawing)
    {
        Drawing=Quads>0;
        Mesh->SetVisibility(Drawing);
    }
    if(!Quads && !Old) return;
    for(int I=Quads*4;I<Points.Num();++I) Points[I]=Quads ? Points[0] : FVector::ZeroVector;
    Mesh->UpdateMeshSection(0,Points,{},UV,Tint,{});
}
