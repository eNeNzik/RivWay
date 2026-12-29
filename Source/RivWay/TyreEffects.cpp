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

void FTyreEffects::Track(int Index,const RivWay::Car& State,int Model,double Dt)
{
    auto& Slot=Axles[Index];
    const RivWay::Point Pos{State.x,State.y};
    const auto Road=RivWay::DrivingRoad(Pos,State.mainRoad);
    const double Soil=RivWay::ShoulderLoad(Road,Pos)*RivWay::Smooth((State.speed-5.)/22.);
    const double Slide=RivWay::Smooth((FMath::Abs(State.slip)*State.speed-1.6)/9.);
    const bool Burning=State.Burnout();
    const double Energy=Burning ? 1. : FMath::Max(Slide,Soil);
    if(Energy<.026 || (!Burning && State.speed<8) || Model<0 || Model>=RivWay::CarCount)
    {
        Slot.Sliding=false;
        return;
    }
    const auto& Spec=RivWay::Fleet[Model];
    const RivWay::Point Nose{std::cos(State.heading),std::sin(State.heading)};
    const auto Rear=RivWay::Point{State.x,State.y}-Nose*(Spec.wheelbase*.5);
    FVector Edge[4];
    for(int I=0;I<4;++I)
    {
        const auto P=Rear+Nose.normal()*((I<2 ? -.5 : .5)*Spec.track+(I%2 ? .14 : -.14));
        Edge[I]=FVector(P.x,P.y,RivWay::Pavement::Height(P,State.mainRoad)+.009)*100;
    }
    const double Length=Slot.Sliding ? (Edge[0]-Slot.Edge[0]).Size()*.01 : 0.;
    if(!Burning && Slot.Sliding && Length<=.29) return;
    if(Length>.29 && Length<7. && Slide>.025 && Soil<.22)
    {
        for(int I:{0,2})
            Marks[Start++%Segments]={Slot.Edge[I],Slot.Edge[I+1],Edge[I+1],Edge[I],.08+.75*Energy,Slot.Travel,0};
        Slot.Travel+=Length;
    }
    else Slot.Travel=0;
    Slot.Sliding=true;
    for(int I=0;I<4;++I) Slot.Edge[I]=Edge[I];
    // A stationary burnout emits on a timer, with no distance travelled.
    Slot.LastPuff-=Burning ? Dt : FMath::Max(Dt,Length/State.speed);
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
                          const RivWay::Car* Friend,int FriendModel,double Dt,bool Visible)
{
    if(!Mesh) return;
    if(!Visible || Game.phase==RivWay::Phase::Intro)
    {
        if(Drawing) Mesh->SetVisibility(false);
        Drawing=false; Hit=0;
        for(auto& Axle:Axles) Axle.Sliding=false;
        for(auto& P:Puffs) P.Life=0;
        for(auto& M:Marks) M.Alpha=0;
        return;
    }
    const auto* PC=Mesh->GetWorld()->GetFirstPlayerController();
    if(!PC || !PC->PlayerCameraManager) return;
    const FRotationMatrix View(PC->PlayerCameraManager->GetCameraRotation());
    const auto Right=View.GetUnitAxis(EAxis::Y),Up=View.GetUnitAxis(EAxis::Z);
    if(Dt>0 && !Game.crash.Active())
    {
        Track(0,Local,Game.profile.selected,Dt);
        if(Friend) Track(1,*Friend,FriendModel,Dt); else Axles[1].Sliding=false;
        for(int I=0;I<RivWay::BotCount;++I)
        {
            const auto& B=Game.bots[I];
            if(B.active && (B.Pos()-RivWay::Point{Local.x,Local.y}).length()<105)
                Track(I+2,B.body,B.model,Dt);
            else Axles[I+2].Sliding=false;
        }
        if(Game.hitFlash>Hit && Local.speed>8) Burst(Local,Game.profile.selected);
    }
    Hit=Game.hitFlash;
    const auto Old=Quads;
    Quads=0;
    for(auto& M:Marks)
    {
        if(!M.Alpha) continue;
        M.Age+=Dt;
        if(M.Age>=4.8) { M.Alpha=0; continue; }
        const double Opacity=M.Alpha*RivWay::Smooth((4.8-M.Age)*.76);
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
