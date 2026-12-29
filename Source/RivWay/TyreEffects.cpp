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
    constexpr int Count=Segments+Particles+(RivWay::BotCount+2)*JetQuads;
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

void FTyreEffects::Trail(FWheel& Wheel,const RivWay::WheelFX::Patch& Surface,EKind Kind,
                         RivWay::Point Across,double Alpha,bool Main)
{
    if(Alpha<.023) { Wheel.Writing=false; return; }
    auto Edge=[&](RivWay::Point P)
    {
        const auto Layer=RivWay::Pavement::Mesh().Find(P,Main);
        const double Z=Layer && FMath::Abs(Layer.height-Surface.z)<.21 ? Layer.height : Surface.z;
        return FVector(P.x,P.y,Z+.009)*100;
    };
    const FVector A=Edge(Surface.centre-Across),B=Edge(Surface.centre+Across);
    const bool Linked=Wheel.Writing && Wheel.Kind==Kind;
    const double Length=Linked ? (A-Wheel.A).Size()*.01 : 0.;
    if(Linked && Length<.31) return;
    if(Linked && Length<8. && FMath::Abs(A.Z-Wheel.A.Z)<45.+Length*39.)
    {
        // Don't bridge a broken verge, a ramp seam or a respawn.
        const FVector Middle=(A+B+Wheel.A+Wheel.B)*.0025;
        const auto Mid=RivWay::Pavement::Mesh().Find({Middle.X,Middle.Y},Main);
        const bool Loose=Mid && Mid.surface->kind==RivWay::Pavement::Kind::Gravel;
        if(Mid && Loose==(Kind==EKind::Rut) && FMath::Abs(Mid.height-Middle.Z)<.083)
        {
            Marks[Start]={Wheel.A,Wheel.B,B,A,Alpha,Wheel.Travel,0.,Kind};
            Start=(Start+1)%Segments;
            Wheel.Travel=FMath::Fmod(Wheel.Travel+Length,100.);
        }
    }
    else Wheel.Travel=0.;
    Wheel.A=A;
    Wheel.B=B;
    Wheel.Kind=Kind;
    Wheel.Writing=true;
}

void FTyreEffects::Spray(const RivWay::WheelFX::Trace& Path,int Wheel,double Velocity,double Smoke,
                         double Dirt,double Haze,bool Grit,const FVector& Step)
{
    using RivWay::WheelFX::Cover;
    const auto& Pad=Path.wheel[Wheel];
    const FVector Ground=FVector(Pad.centre.x,Pad.centre.y,Pad.z)*100;
    const FVector Along(Path.forward.x,Path.forward.y,0);
    const FVector Side=FVector(-Along.Y,Along.X,0)*(Wheel%2 ? 1. : -1.);
    const double SideSpeed=Noise.FRandRange(11,112)+Path.slide*164.;
    auto Seed=[&](EKind Kind,FColor Color,double Size,double Life,double Strength)->FEmission&
    {
        auto& P=Puffs[Dust];
        Dust=(Dust+1)%Particles;
        P.Kind=Kind; P.Shade=Color; P.Age=0.; P.Size=Size; P.Life=Life; P.Opacity=Strength;
        P.Base=Ground.Z;
        P.Step=Step;
        P.Angle=Noise.FRandRange(-PI,PI);
        P.Spin=Noise.FRandRange(-.63f,.63f);
        return P;
    };
    if(Dirt>.01 || Smoke>.01)
    {
        const bool Sand=Pad.bed==Cover::Sand;
        const bool Earth=Pad.bed==Cover::Soil;
        const bool Loose=Pad.Loose();
        const auto Type=!Loose ? EKind::Smoke : Sand ? EKind::Sand : Earth ? EKind::Loam : EKind::Shingle;
        const auto Shade=!Loose ? FColor(188,198,209) : Sand ? FColor(213,172,116) :
                         Earth ? FColor(137,102,70) : FColor(162,149,130);
        // Give powder a dense low base and a second, lofted component. Its
        // rise needs to clear the grass without throwing pebbles into the sky.
        const double Lift=Loose ? Noise.FRandRange(.88f,1.98f)*RivWay::Smooth(Path.speed/23.) : 0.;
        const double Radius=Loose ? Noise.FRandRange(47,73)*(Sand ? 1.12 : 1.) : Noise.FRandRange(35,51);
        auto& P=Seed(Type,Shade,Radius,Noise.FRandRange(.52f,.84f)*(Loose ? 1.47 : 1.),
                     Loose ? Dirt*(Earth ? .78 : .69) : Smoke*.30);
        P.Centre=Ground-Step*.32+FVector(0,0,14+Lift*12.)+Side*Noise.FRandRange(-5,11);
        P.Velocity=Along*(Velocity*(Loose ? 11. : 16.))+Side*SideSpeed+
                   FVector(Noise.FRandRange(-42,50),Noise.FRandRange(-34,48),Noise.FRandRange(71,147)+Lift*97.);
        if(!Loose || !Grit || Dirt<.12) return;
        // Fine, light grains follow the plume. Larger crumbs and grass
        // fragments spin separately, under gravity, close to the tyre.
        const int Count=Sand && Noise.FRand()<.64 ? 2 : 1;
        for(int I=0;I<Count;++I)
        {
            const bool Straw=Earth && Noise.FRand()<.21;
            auto& Chip=Seed(Straw ? EKind::Chaff : EKind::Chip,Straw ? FColor(160,148,64) :
                Sand ? FColor(226,184,116) : Earth ? FColor(92,65,44) : FColor(109,103,97),
                Noise.FRandRange(1.2f,3.45f)*(Sand ? .69 : 1.),Noise.FRandRange(.31f,.73f),Dirt*.96);
            Chip.Spin=Noise.FRandRange(-17,17);
            Chip.Centre=Ground+FVector(0,0,5)+Side*Noise.FRandRange(-9,8);
            Chip.Velocity=Along*(Velocity*Noise.FRandRange(-8,14))+Side*Noise.FRandRange(51,243)+
                FVector(0,0,Noise.FRandRange(126,396)*(Straw ? 1.1 : 1.));
        }
        return;
    }
    if(Haze<.01) return;
    // A light, wide wake of road dust at high speed. Kept low and faint
    // on clean pavement so it reads separately from a lock-up.
    auto& Wake=Seed(EKind::Haze,FColor(170,169,157),Noise.FRandRange(29,44),.68,Haze*.147);
    Wake.Centre=Ground-Step*.32+Side*6.+FVector(0,0,14);
    Wake.Velocity=Along*(Velocity*17.)+Side*Noise.FRandRange(56,133)+FVector(0,0,41);
}

void FTyreEffects::RearAxle(int Index,const FTransform& Body,const FVector& Left,const FVector& Right)
{
    // In a roll or on a cambered road, the chassis transforms the actual
    // wheel sockets differently from a flat projection of its heading.
    auto& Slot=Axles[Index];
    for(int I=0;I<2;++I)
    {
        const auto& Hub=I ? Right : Left;
        const auto P=Body.TransformPosition(FVector(Hub.X,Hub.Y,0.));
        Slot.Rear[I]={P.X*.01,P.Y*.01};
    }
    Slot.Placed=true;
}

void FTyreEffects::Exhaust(int Index,const FTransform& Body,const FVector* Ports,const RivWay::Car& Car,
                          double Clock,bool Boost)
{
    auto& Jet=Jets[Index];
    if(!Boost && !Jet.Burn.intensity) return;
    Jet.Seen=true;
    Jet.Boost=Boost;
    Jet.Time=Clock;
    Jet.Speed=Car.speed;
    Jet.Slip=Car.slip;
    Jet.Axis=-Body.GetUnitAxis(EAxis::X);
    Jet.Side=Body.GetUnitAxis(EAxis::Y);
    Jet.Up=Body.GetUnitAxis(EAxis::Z);
    for(int I=0;I<2;++I) Jet.Exit[I]=Body.TransformPosition(Ports[I]);
}

void FTyreEffects::Flames(const FVector& Eye,const FVector& Right,const FVector& Up,double Dt)
{
    // Same soft emissive atlas and draw as the impact sparks. Each nozzle
    // gets a hot throat, expanding blue exhaust and sparse cooling flecks.
    Burning=0;
    for(auto& Jet:Jets)
    {
        if(!Jet.Seen) { Jet.Burn={}; continue; }
        Jet.Seen=false;
        Jet.Burn.Update(Jet.Boost,Dt);
        const double Fade=RivWay::Smooth((11100.-FVector::Distance(Eye,Jet.Exit[0]))/3700.);
        if(!Jet.Burn.intensity || Fade<.001) continue;
        ++Burning;
        const FVector Along=Right*(Right|Jet.Axis)+Up*(Up|Jet.Axis);
        const auto Stretch=Along.GetSafeNormal();
        auto Draw=[&](FVector At,double Size,double Length,FColor Ink,double Alpha)
        {
            Ink.A=uint8(255.*RivWay::Limit(Alpha*Fade,0.,1.));
            if(!Ink.A) return;
            const auto X=Right*Size+Along*((Right|Stretch)*Length);
            const auto Y=Up*Size+Along*((Up|Stretch)*Length);
            Quad(At-X-Y,At+X-Y,At+X+Y,At-X+Y,Ink,double(EKind::Spark));
        };
        for(int Port=0;Port<2;++Port)
        {
            const double Phase=Port*2.72+Jet.Exit[Port].Z*.002;
            const auto Tip=Jet.Exit[Port];
            const auto Heat=Jet.Burn.intensity*RivWay::BoostPlume::Pulse(Jet.Time,Phase);
            Draw(Tip+Jet.Axis*8.,10.,8.,FColor(5,47,255),.11*Heat);
            for(int I=0;I<RivWay::BoostPlume::Parcels+RivWay::BoostPlume::Sparks;++I)
            {
                const bool Spark=I>=RivWay::BoostPlume::Parcels;
                const auto Sample=Jet.Burn.Gas(Jet.Time,Phase,Jet.Speed,Jet.Slip,
                    Spark ? I-RivWay::BoostPlume::Parcels : I,Spark);
                const auto At=Tip+Jet.Axis*Sample.axial+Jet.Side*Sample.lateral+Jet.Up*Sample.rise;
                const auto Ink=Spark ? FColor(148,185,255) :
                    Sample.axial<14. ? FColor(42,144,255) : Sample.axial<35. ? FColor(6,54,255) : FColor(31,14,159);
                Draw(At,Sample.radius,Spark ? 5.1 : 9.6,Ink,Sample.opacity*(Spark ? .91 : .29));
            }
            Draw(Tip+Jet.Axis*6.,3.3,9.,FColor(139,206,255),Heat*.73);
        }
    }
}

void FTyreEffects::Track(int Index,const RivWay::Car& State,int Model,double Dt,double Pedal,double Skid)
{
    auto& Slot=Axles[Index];
    auto Path=Slot.Observer.Read(State,Model,Dt,Pedal,Index==0);
    const bool Burn=State.Burnout();
    const double Forced=Burn ? 1. : State.Drifting() ? .56 : Path.speed>=2. ? Skid : 0.;
    // The surface observer skips slow, steady traffic, including a moving
    // starting grid and stationary burnouts. Sample the rear tyres there too.
    if(Slot.Placed && (Forced>0. || Path.slide>0.))
        for(int I=0;I<2;++I)
            Path.wheel[I+2]=RivWay::WheelFX::Sample(Slot.Rear[I],State.mainRoad);
    for(int I=0;I<4;++I)
    {
        auto& Tire=Slot.Wheels[I];
        const auto& Patch=Path.wheel[I];
        if(!Path.continuous) { Tire.Writing=false; Tire.Delay=0.; }
        if(Patch.bed==RivWay::WheelFX::Cover::Void)
        {
            Tire.Writing=false;
            Tire.Delay=0.;
            continue;
        }
        const double Streak=FMath::Max(Path.Rubber(I),I>=2 && !Patch.Loose() ? Forced : 0.);
        const double Dirt=Path.LooseDust(I);
        const double Rut=I>=2 ? Dirt*.58 : 0.;
        const double Alpha=Patch.Loose() ? Rut : Streak*.91;
        if(Alpha>.023)
        {
            const double A=State.heading+(I<2 ? State.steer : 0.);
            const auto Across=RivWay::Point{-std::sin(A),std::cos(A)}*RivWay::WheelFX::TreadHalfWidth(Model);
            const int Before=Start;
            Trail(Tire,Patch,Patch.Loose() ? EKind::Rut : EKind::Rubber,Across,Alpha,State.mainRoad);
            if(Index==0 && Streak>.023 && Start!=Before) LocalMarks=true;
        }
        else Tire.Writing=false;
        const double Wake=I>=2 ? Path.wake : 0.;
        if(FMath::Max3(Streak,Dirt,Wake)<.035) { Tire.Delay=0.; continue; }
        const bool Sweep=Tire.Delay>0. && Tire.Source.bed==Patch.bed;
        Tire.Delay-=Dt;
        if(Tire.Delay>0.) continue;
        const bool Loose=Patch.Loose();
        double Interval=(Loose ? (I>=2 ? .031 : .069) : Streak>.035 ? .042 : .079)*(Index<2 ? 1. : 1.48);
        if(!Loose && Streak>.035 && Path.speed>0.)
        {
            // At motorway speeds, crossing two metres takes less than a
            // normal emission interval. Sample more often during skids only.
            Interval=FMath::Clamp((Index<2 ? 1.94 : 2.45)/Path.speed,Index<2 ? .023 : .032,Interval);
        }
        Tire.Delay=FMath::Max(Tire.Delay,-.85*Interval)+Interval;
        // Travel between emissions, including on a bend or in a slide. Never
        // stretch a plume across a teleport, a surface change or a long hitch.
        const auto Delta=Patch.centre-Tire.Source.centre;
        const FVector Step=Sweep ? (FVector(Delta.x,Delta.y,Patch.z-Tire.Source.z)*100.).GetClampedToMaxSize(375.) :
                                   FVector::ZeroVector;
        Tire.Source=Patch;
        Spray(Path,I,State.speed,Streak,Dirt,Wake,I>=2 && (Index<2 || Noise.FRand()<.6),Step);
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
        auto& P=Puffs[Dust];
        Dust=(Dust+1)%Particles;
        P.Centre=FVector(At.x,At.y,RivWay::Pavement::Height(At,State.mainRoad)+.49)*100;
        P.Velocity=FVector(Dir.x,Dir.y,0)*State.speed*51+
            FVector(Noise.FRandRange(-650,650),Noise.FRandRange(-650,650),Noise.FRandRange(-190,432));
        P.Life=Noise.FRandRange(.13f,.44f);
        P.Age=0; P.Size=Noise.FRandRange(.76f,1.65f);
        P.Opacity=.99;
        P.Base=P.Centre.Z-49.;
        P.Kind=EKind::Spark;
        P.Shade=FColor(255,121,15);
    }
}

void FTyreEffects::Clear(bool Clean)
{
    if(Drawing) Mesh->SetVisibility(false);
    Drawing=false; LocalMarks=false; Hit=0;
    for(auto& Axle:Axles) Axle.Stop(Clean);
    for(auto& Jet:Jets) Jet={};
    Burning=0;
    for(auto& P:Puffs) P.Life=0;
    for(auto& M:Marks) M.Alpha=0;
    Start=Dust=0;
    Noise.Reset();
}

FString FTyreEffects::Summary() const
{
    int Rubber=0,Ruts=0,Live=0,DustCloud=0,Chips=0;
    for(const auto& M:Marks) if(M.Alpha>0) (M.Kind==EKind::Rut ? Ruts : Rubber)++;
    for(const auto& P:Puffs) if(P.Age<P.Life)
    {
        ++Live;
        DustCloud+=P.Kind==EKind::Sand || P.Kind==EKind::Loam || P.Kind==EKind::Shingle;
        Chips+=P.Kind==EKind::Chaff || P.Kind==EKind::Chip;
    }
    return FString::Printf(TEXT("rubber=%d ruts=%d particles=%d dust=%d debris=%d film=%.3f sand=%.3f bot=%.3f jets=%d"),
        Rubber,Ruts,Live,DustCloud,Chips,BodyFilm(0).amount,BodyFilm(0).sand,BodyFilm(2).amount,Burning);
}

void FTyreEffects::Update(const RivWay::RoadSession& Game,const RivWay::Car& Local,
                          const RivWay::Car* Friend,int FriendModel,double Dt,bool Visible,double Pedal)
{
    if(!Mesh) return;
    if(!Visible)
    {
        Clear(true);
        return;
    }
    const auto* PC=Mesh->GetWorld()->GetFirstPlayerController();
    if(!PC || !PC->PlayerCameraManager) return;
    const FRotationMatrix View(PC->PlayerCameraManager->GetCameraRotation());
    const auto Right=View.GetUnitAxis(EAxis::Y),Up=View.GetUnitAxis(EAxis::Z);
    const auto Eye=PC->PlayerCameraManager->GetCameraLocation();
    if(Dt>0)
    {
        LocalMarks=false;
        const auto& Shot=Game.crash;
        const bool Intro=Game.phase==RivWay::Phase::Intro;
        // Break the ribbon in mid-air and while resting on a side or roof.
        if(Shot.Sliding() && (Shot.lift>.001 || std::cos(Shot.roll)<.995))
            Axles[0].Stop(false);
        else Track(0,Local,Game.profile.selected,Dt,Pedal,
                   Shot.Sliding() ? .82 : Shot.tracking ? .47 : Intro ? .35 : 0.);
        if(Friend) Track(1,*Friend,FriendModel,Dt); else Axles[1].Stop(true);
        for(int I=0;I<RivWay::BotCount;++I)
        {
            const auto& B=Game.bots[I];
            if(B.active && !Game.Concealed(B) && (B.Pos()-RivWay::Point{Local.x,Local.y}).length()<140)
                Track(I+2,B.body,B.model,Dt,-1.,Intro && B.competitor ? .35 : 0.);
            else Axles[I+2].Stop(!B.active && !B.Wreck());
        }
        if(Game.hitFlash>Hit && FMath::Abs(Local.speed)>8 && !Game.crash.Active())
            Burst(Local,Game.profile.selected);
    }
    for(auto& Axle:Axles) Axle.Placed=false;
    Hit=Game.hitFlash;
    const auto Old=Quads;
    Quads=0;
    for(auto& M:Marks)
    {
        if(!M.Alpha) continue;
        M.Age+=Dt;
        const bool Rut=M.Kind==EKind::Rut;
        const double Duration=Rut ? 5.4 : 9.;
        if(M.Age>=Duration) { M.Alpha=0; continue; }
        if(FVector::DistSquared(M.A,Eye)>20000.*20000.) continue;
        const double Opacity=M.Alpha*RivWay::Smooth((Duration-M.Age)*.55);
        auto Ink=Rut ? FColor(61,42,28) : FColor(8,10,12);
        Ink.A=uint8(Opacity*255);
        Quad(M.A,M.B,M.C,M.D,Ink,double(M.Kind),M.Travel,(M.A-M.D).Size()*.01);
    }
    for(auto& P:Puffs)
    {
        if(P.Age>=P.Life) continue;
        P.Age+=Dt;
        if(P.Age>=P.Life) continue;
        const double Age=P.Age/P.Life;
        const bool Grain=P.Kind==EKind::Chip || P.Kind==EKind::Chaff;
        const bool Spark=P.Kind==EKind::Spark;
        if(Grain || Spark)
        {
            P.Velocity.Z-=981.*Dt;
            if(P.Kind==EKind::Chaff) P.Velocity*=std::exp(-Dt*2.7);
            P.Centre+=P.Velocity*Dt;
            if(P.Centre.Z<P.Base) { P.Life=0; continue; }
        }
        else
        {
            const double Drag=std::exp(-Dt*(P.Kind==EKind::Smoke ? 1.72 : 2.29));
            P.Centre+=P.Velocity*(Dt*(1.+Drag)*.5);
            P.Velocity*=Drag;
        }
        const auto C=P.Centre;
        const double RangeSq=FVector::DistSquared(C,Eye);
        if(RangeSq>(Grain ? 5500.*5500. : 17200.*17200.)) continue;
        const double Near=Grain || Spark ? 1. : RivWay::Smooth((RangeSq-2500.)/21000.);
        P.Shade.A=uint8(255*P.Opacity*Near*(1.-RivWay::Smooth(Age)));
        if(!P.Shade.A) continue;
        FVector X,Y;
        if(Spark)
        {
            X=(P.Velocity^View.GetUnitAxis(EAxis::X)).GetSafeNormal()*P.Size;
            Y=P.Velocity*.013;
        }
        else
        {
            const double Size=Grain ? P.Size : P.Size*(.71+3.06*Age);
            const double Angle=P.Angle+P.Age*P.Spin;
            const double Cos=std::cos(Angle)*Size,Sin=std::sin(Angle)*Size;
            X=Right*Cos+Up*Sin;
            Y=(Up*Cos-Right*Sin)*(P.Kind==EKind::Chaff ? .26 : Grain ? .71 : .93);
            if(!Grain)
            {
                // Stretch only on the projected travel axis. A side view gets a
                // continuous wake, a chase camera still sees two narrow plumes.
                const auto Sweep=Right*(Right|P.Step)+Up*(Up|P.Step);
                const double Length=Sweep.Size();
                if(Length>1.)
                {
                    const double K=.74*(1.-Age)*(1.-Age)/(Size*Length);
                    X+=Sweep*((Sweep|X)*K);
                    Y+=Sweep*((Sweep|Y)*K);
                }
            }
        }
        Quad(C-X-Y,C+X-Y,C+X+Y,C-X+Y,P.Shade,double(P.Kind));
    }
    Flames(Eye,Right,Up,Dt);
    if((Quads>0)!=Drawing)
    {
        Drawing=Quads>0;
        Mesh->SetVisibility(Drawing);
    }
    if(!Quads && !Old) return;
    for(int I=Quads*4;I<Points.Num();++I) Points[I]=Quads ? Points[0] : FVector::ZeroVector;
    Mesh->UpdateMeshSection(0,Points,{},UV,Tint,{});
}
