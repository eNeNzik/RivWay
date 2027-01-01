#include "TyreEffects.h"
#include "ImpactPlume.h"
#include "WreckMotion.h"
#include "VehicleContact.h"
#include "Pavement.h"
#include "RainCover.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

bool FTyreEffects::Create(AActor* Owner,UMaterialInterface* Material,UMaterialInterface* Print)
{
    if(!Owner || !Material || !Print) return false;
    auto Batch=[&](UMaterialInterface* Surface,int Count,TArray<FVector>& Positions,
                   TArray<FVector2D>& Coords,TArray<FColor>& Colors)
    {
        auto* Component=NewObject<UProceduralMeshComponent>(Owner);
        Owner->AddInstanceComponent(Component);
        Component->SetupAttachment(Owner->GetRootComponent());
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetGenerateOverlapEvents(false);
        Component->SetCanEverAffectNavigation(false);
        Component->SetCastShadow(false);
        Component->SetMaterial(0,Surface);
        Component->SetVisibility(false);
        Component->RegisterComponent();
        Positions.Init(FVector::ZeroVector,Count*4);
        Coords.Init(FVector2D::ZeroVector,Count*4);
        Colors.Init(FColor::Transparent,Count*4);
        TArray<int32> Triangles;
        Triangles.Reserve(Count*6);
        for(int I=0;I<Count*4;I+=4) Triangles.Append({I,I+1,I+2,I,I+2,I+3});
        Component->CreateMeshSection(0,Positions,Triangles,{},Coords,Colors,{},false);
        return Component;
    };
    Mesh=Batch(Material,96+Particles+(RivWay::BotCount+2)*JetQuads+RivWay::BotCount*FireQuads,Points,UV,Tint);
    Ribbon=Batch(Print,Segments,Footprint,Pattern,Pressure);
    if(auto* Metal=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_Civil.M_Civil")))
    {
        Guardrail=NewObject<UProceduralMeshComponent>(Owner);
        Owner->AddInstanceComponent(Guardrail);
        Guardrail->SetupAttachment(Owner->GetRootComponent());
        Guardrail->SetMobility(EComponentMobility::Movable);
        Guardrail->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Guardrail->SetGenerateOverlapEvents(false);
        Guardrail->SetCanEverAffectNavigation(false);
        Guardrail->SetCastShadow(false);
        Guardrail->SetMaterial(0,Metal);
        Guardrail->RegisterComponent();
    }
    Basis.Init(FVector::UpVector,Segments*4);
    Ribs.Init(FProcMeshTangent(FVector::RightVector,true),Segments*4);
    return true;
}

void FTyreEffects::PaintMarks(double Dt,const FVector& Eye)
{
    int Count=0;
    for(auto& M:Marks)
    {
        if(!M.Alpha) continue;
        M.Age+=Dt;
        const bool Rut=M.Kind==EKind::Rut;
        const double Duration=Rut ? 5.4 : 9.;
        if(M.Age>=Duration) { M.Alpha=0; continue; }
        if(FVector::DistSquared(M.A,Eye)>20000.*20000.) continue;
        // UV.y runs along the actual travelled distance, including when a
        // car is backing up. Correct winding on reverse instead of lighting
        // both faces. Collapse a degenerate strip during a sideways spin.
        const FVector Along=(M.C+M.D-M.A-M.B)*.5;
        FVector Across=M.B+M.C-M.A-M.D;
        FVector Normal=(Along^Across).GetSafeNormal();
        if(FMath::Abs(Normal.Z)<.42) continue;
        const bool Reverse=Normal.Z<0.;
        if(Reverse) { Normal=-Normal; Across=-Across; }
        const FProcMeshTangent Tangent(Across.GetSafeNormal(),true);
        const double End=M.Travel+(M.A-M.D).Size()*.01;
        const double Opacity=M.Alpha*RivWay::Smooth((Duration-M.Age)*.55);
        const FColor Control(Rut ? 255 : 0,uint8(255.*FMath::Clamp(M.Water,0.,1.)),
                             M.Sand ? 255 : 0,uint8(255.*FMath::Clamp(Opacity,0.,1.)));
        const int I=Count++*4;
        Footprint[I]=Reverse ? M.B : M.A;
        Footprint[I+1]=Reverse ? M.A : M.B;
        Footprint[I+2]=Reverse ? M.D : M.C;
        Footprint[I+3]=Reverse ? M.C : M.D;
        Pattern[I]={0.,M.Travel}; Pattern[I+1]={1.,M.Travel};
        Pattern[I+2]={1.,End}; Pattern[I+3]={0.,End};
        for(int J=I;J<I+4;++J) { Basis[J]=Normal; Ribs[J]=Tangent; Pressure[J]=Control; }
    }
    if((Count>0)!=Writing)
    {
        Writing=Count>0;
        Ribbon->SetVisibility(Writing);
    }
    if(!Writing) return;
    for(int I=Count*4;I<Footprint.Num();++I) Footprint[I]=Footprint[0];
    Ribbon->UpdateMeshSection(0,Footprint,Basis,Pattern,Pressure,Ribs);
}

void FTyreEffects::Quad(FVector A,FVector B,FVector C,FVector D,FColor Color,double X,double Y,double H)
{
    const int I=Quads++*4;
    Points[I]=A; Points[I+1]=B; Points[I+2]=C; Points[I+3]=D;
    UV[I]={X,Y}; UV[I+1]={X+.9999,Y}; UV[I+2]={X+.9999,Y+H}; UV[I+3]={X,Y+H};
    for(int J=0;J<4;++J) Tint[I+J]=Color;
}

void FTyreEffects::Trail(FWheel& Wheel,const RivWay::WheelFX::Patch& Surface,EKind Kind,
                         RivWay::Point Across,double Alpha,bool Main,double Moisture)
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
            Marks[Start]={Wheel.A,Wheel.B,B,A,Alpha,Wheel.Travel,0.,Moisture,
                          Surface.bed==RivWay::WheelFX::Cover::Sand,Kind};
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
                         double Dirt,double Haze,double Water,bool Grit,const FVector& Step)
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
        Dust=(Dust+1)%Paths;
        P.Kind=Kind; P.Shade=Color; P.Age=0.; P.Size=Size; P.Life=Life; P.Opacity=Strength;
        P.Base=Ground.Z;
        P.Step=Step;
        P.Angle=Noise.FRandRange(-PI,PI);
        P.Spin=Noise.FRandRange(-.63f,.63f);
        return P;
    };
    if(Water>.026)
    {
        // Mist leaves the trailing edge of a rotating tyre. A short
        // coherent sheet at speed, then a wider, lighter wake.
        auto& Sheet=Seed(EKind::Mist,FColor(139,163,187),Noise.FRandRange(29,56),.465,
                         Water*Noise.FRandRange(.303f,.537f));
        Sheet.Centre=Ground-Step*.407+FVector(0,0,17)+Side*9.;
        Sheet.Velocity=Along*(Velocity*13.7)+Side*SideSpeed*1.424+
                       FVector::UpVector*Noise.FRandRange(101,207);
        if(Grit)
        {
            auto& Cloud=Seed(EKind::Mist,FColor(169,187,209),Noise.FRandRange(37,68),.638,Water*.171);
            Cloud.Centre=Ground-Step*.421+FVector(0,0,19);
            Cloud.Velocity=Along*(Velocity*7.)+Side*Noise.FRandRange(76,141)+FVector::UpVector*147.;
        }
        Smoke*=1.-Water*.87;
        Haze*=1.-Water;
        Dirt*=1.-Water*.73;
    }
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

void FTyreEffects::WreckFire(const RivWay::Motorist& Bot,const FVector& Eye,const FVector& Right,const FVector& Up)
{
    // Deterministic parcels follow the same clock on both convoy clients.
    // All smoke, embers and flame cores share the existing tyre-effects batch.
    const auto P=Bot.Pos();
    const double Ground=RivWay::Pavement::Height(P,Bot.body.mainRoad);
    const FVector Base(P.x*100.,P.y*100.,Ground*100.);
    const double Range=FVector::Distance(Eye,Base);
    if(Range>24500.) return;
    const auto Burn=RivWay::WreckMotion::At(Bot.FireLeft());
    const double T=Burn.age,Fade=RivWay::Smooth((24500.-Range)/6700.);
    const FVector Forward(std::cos(Bot.body.heading),std::sin(Bot.body.heading),0.);
    const FVector Side(-Forward.Y,Forward.X,0.);
    const auto Vertical=(Up*Up.Z+Right*Right.Z).GetSafeNormal(.0001,Up);
    const auto Horizontal=(Right*Up.Z-Up*Right.Z).GetSafeNormal(.0001,Right);
    const double Phase=Bot.model*.71;
    const double End=RivWay::WreckMotion::EngineEnd(Bot.model);
    const double Height=Bot.model<RivWay::CarCount ? RivWay::Fleet[Bot.model].roof :
        RivWay::CivilFleet[Bot.model-RivWay::CarCount].roof;
    const double Strength=std::sqrt(Burn.flame);
    const FVector Wind(57.,-23.,0.);
    for(int I=0;I<FireQuads;++I)
    {
        const bool Smoke=I<18,Ember=I>=49;
        const double Seed=I*2.39996+Phase;
        const double Life=Smoke ? 2.4+.45*std::cos(Seed) : Ember ? .97 : .61+.17*std::sin(Seed);
        const double Age=std::fmod(T/Life+I*.618034,1.);
        const double Elapsed=Life*Age;
        const double Spawn=RivWay::Smooth((T-Elapsed)/.21);
        const double Envelope=Smoke ? Burn.smoke : Burn.flame;
        const double Alpha=Fade*Envelope*Spawn*RivWay::Smooth(Age*6.)*RivWay::Smooth((1.-Age)*2.67);
        if(Alpha<.005) continue;
        const double Whirl=Seed+T*4.7;
        const double Reach=Smoke ? 62. : 34.+36.*Strength;
        const double Depth=Seed+std::sin(Whirl)*.19;
        const double Rise=Smoke ? 197.*Elapsed : Ember ? (417.-174.*Elapsed)*Elapsed :
            (46.+77.*Strength+26.*std::cos(Seed*5.))*Age;
        const double H=FMath::Clamp(Height*51.,63.,94.);
        const auto C=Base+Forward*(End*(123.+Reach*std::cos(Depth)))+
            Side*(Reach*.81*std::sin(3.21*Seed)+Age*std::sin(Whirl)*21.)+
            Wind*(Elapsed*Elapsed*.45)+FVector(0.,0.,H+Rise+(Smoke ? 74. : 0.));
        const double Roll=.31*std::sin(Whirl)+.19*std::sin(Depth);
        const double Size=Smoke ? 71.+Age*148. : Ember ? 1.25 :
            (1.-Age*.49)*(31.+12.*std::cos(Seed))*(.53+.56*Strength);
        const double Spin=Seed+.89*Elapsed;
        const auto X=(Smoke ? Right*std::cos(Spin)+Up*std::sin(Spin) : Horizontal)*Size;
        const auto Y=Smoke ? (Up*std::cos(Spin)-Right*std::sin(Spin))*Size :
            (Vertical+Horizontal*Roll)*(Size*(Ember ? 3.6 : 1.72+.47*std::sin(Seed*1.47)));
        FColor Ink=Ember ? FColor(255,uint8(174.-148.*Age),19) :
            FColor(uint8(255.*Age),uint8(255.*Burn.flame*(1.-Age)),uint8(126.+125.*std::sin(Seed)));
        Ink.A=uint8(255.*Alpha*(Smoke ? .87 : Ember ? .91 : .84));
        Quad(C-X-Y,C+X-Y,C+X+Y,C-X+Y,Ink,Smoke ? 40. : Ember ? double(EKind::Spark) : 32.);
    }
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

void FTyreEffects::Splash(const RivWay::WheelFX::Ripple& Wave,RivWay::Point Direction,bool Left,double Speed,bool Upper)
{
    const FVector At=FVector(Wave.at.x,Wave.at.y,Wave.z)*100.;
    const FVector Along(Direction.x,Direction.y,0.);
    const FVector Side=FVector(-Along.Y,Along.X,0.)*(Left ? -1. : 1.);
    const double Strength=Wave.strength;
    const double Lift=(.29+.71*Strength)*FMath::Min(1.22,.57+std::abs(Speed)*.012);
    const int Drops=6+int(31*Strength);
    for(int I=0;I<Drops+4;++I)
    {
        FEmission& P=Puffs[Paths+Shards+SplashHead];
        SplashHead=(SplashHead+1)%Spatter;
        P={};
        P.Base=At.Z;
        P.Upper=Upper;
        P.Angle=Noise.FRandRange(-PI,PI);
        const double Wake=Noise.FRandRange(-.006f,.015f);
        P.Centre=At+Along*(Speed*100.*Wake)+Side*Noise.FRandRange(4,21)+
                 FVector::UpVector*Noise.FRandRange(4,11);
        const auto Rise=FVector::UpVector*Noise.FRandRange(93,542);
        const auto Fan=Side*Noise.FRandRange(204,879);
        P.Velocity=(Rise+Fan)*Lift+Along*(Speed*Noise.FRandRange(-9.f,48.f));
        if(I<Drops)
        {
            P.Kind=EKind::Drop;
            P.Shade=I%3 ? FColor(198,222,237) : FColor(159,187,206);
            P.Size=Noise.FRandRange(.31f,.94f);
            P.Life=Noise.FRandRange(.26f,.65f);
            P.Opacity=Noise.FRandRange(.31f,.91f)*(.46+.54*Strength);
        }
        else
        {
            P.Kind=EKind::Mist;
            P.Shade=FColor(173,196,211);
            P.Size=Noise.FRandRange(11,23);
            P.Life=Noise.FRandRange(.31f,.52f);
            P.Velocity*=.61;
            P.Step=Side*(67.*Lift)+FVector::UpVector*(29.*Lift)+Along*(Speed*1.12);
            P.Opacity=.57*Strength;
        }
    }
}

void FTyreEffects::Track(int Index,const RivWay::Car& State,int Model,double Dt,double Pedal,double Skid)
{
    auto& Slot=Axles[Index];
    auto Path=Slot.Observer.Read(State,Model,Dt,Pedal,Index==0);
    double Wetness=0.,WaterFilm=0.,Rainfall=0.,Fill=0.;
    if(Wet>.006 || Precipitation>.006 || Pooled>.048)
    {
        const auto At=RivWay::Point{State.x,State.y};
        const auto Sky=RivWay::Weather::RainShare(RivWay::Ecology::Climate(At).arid);
        const double Exposure=Sky*(1.-RivWay::Weather::Cover(At,State.mainRoad).Shade(At));
        Rainfall=Precipitation*Exposure;
        WaterFilm=Wet*Exposure;
        Fill=Pooled*Exposure;
        Wetness=WaterFilm*RivWay::Smooth((Path.speed-5.)/23.);
        if((Wetness>.014 || (Fill>.048 && Path.speed>2.5)) &&
           Path.wheel[2].bed==RivWay::WheelFX::Cover::Void)
            for(int I=0;I<2;++I)
            {
                const auto Wheel=Slot.Placed ? Slot.Rear[I] :
                    At-Path.forward*(RivWay::AxleSpacing(Model)*.5)+Path.forward.normal()*
                    ((I==0 ? -.5 : .5)*RivWay::WheelFX::TrackWidth(Model));
                Path.wheel[I+2]=RivWay::WheelFX::Sample(Wheel,State.mainRoad);
            }
    }
    Slot.Water.Advance(Dt,Rainfall,WaterFilm,Path.speed,Path.continuous);
    const bool Burn=State.Burnout();
    const double Forced=Burn ? 1. : State.Drifting() ? .56 : Path.speed>=2. ? Skid : 0.;
    // The surface observer skips slow, steady traffic, including a moving
    // starting grid and stationary burnouts. Sample the rear tyres there too.
    if(Slot.Placed && (Forced>0. || Path.slide>0.))
        for(int I=0;I<2;++I)
            Path.wheel[I+2]=RivWay::WheelFX::Sample(Slot.Rear[I],State.mainRoad);
    Slot.Sound={float(FMath::Max(Forced,Path.slide)),float(Path.drag),float(WaterFilm)};
    for(int I=0;I<2;++I)
    {
        const auto Wave=Slot.Pools[I].Read(Path.wheel[2+I],Fill,Path.speed,Dt,Path.continuous);
        if(Wave.strength<.023) continue;
        Splash(Wave,Path.forward,I==0,State.speed,State.mainRoad);
        Slot.Sound.SplashSide+=float(Wave.strength)*(I==0 ? -1.f : 1.f);
        Slot.Sound.Splash=FMath::Max(float(Wave.strength),Slot.Sound.Splash);
    }
    int Surfaces=0;
    for(const auto& Bed:Path.wheel)
    {
        if(Bed.bed!=RivWay::WheelFX::Cover::Void) ++Surfaces;
        if(Bed.bed==RivWay::WheelFX::Cover::Sand) ++Slot.Sound.Sand;
        else if(Bed.Loose()) ++Slot.Sound.Dirt;
    }
    if(Surfaces)
    {
        Slot.Sound.Dirt/=float(Surfaces);
        Slot.Sound.Sand/=float(Surfaces);
    }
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
            Trail(Tire,Patch,Patch.Loose() ? EKind::Rut : EKind::Rubber,Across,Alpha,State.mainRoad,WaterFilm);
            if(Index==0 && Streak>.023 && Start!=Before) LocalMarks=true;
        }
        else Tire.Writing=false;
        const double Wake=I>=2 ? Path.wake : 0.;
        const double Water=I>=2 ? Wetness : 0.;
        if(FMath::Max3(Streak,Dirt,FMath::Max(Wake,Water))<.035) { Tire.Delay=0.; continue; }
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
        if(Water>.03) Interval=FMath::Min(Interval,Index<2 ? .035 : .059);
        Tire.Delay=FMath::Max(Tire.Delay,-.85*Interval)+Interval;
        // Travel between emissions, including on a bend or in a slide. Never
        // stretch a plume across a teleport, a surface change or a long hitch.
        const auto Delta=Patch.centre-Tire.Source.centre;
        const FVector Step=Sweep ? (FVector(Delta.x,Delta.y,Patch.z-Tire.Source.z)*100.).GetClampedToMaxSize(375.) :
                                   FVector::ZeroVector;
        Tire.Source=Patch;
        Spray(Path,I,State.speed,Streak,Dirt,Wake,Water,I>=2 && (Index<2 || Noise.FRand()<.6),Step);
    }
}

void FTyreEffects::MarkRail(const RivWay::ImpactFX::Strike& Impact)
{
    RivWay::ImpactFX::RailScar Mark;
    if(!Guardrail || !Mark.Fit(Impact)) return;
    const auto Mid=Mark.At(0,.5,0.);
    const FVector Location=FVector(Mid.p.x,Mid.p.y,Mid.z)*100.;
    for(int I=0;I<ScarCount;++I)
        if(FVector::DistSquared(Location,Scars[I])<30.*30.) return;

    TArray<FVector> Vertices,Normals;
    TArray<FVector2D> Coords,Finish,Lighting;
    TArray<FProcMeshTangent> Tangents;
    TArray<FColor> Colors;
    TArray<int32> Indices;
    // Road grime on the rolled edges, a dark groove and a bright
    // ridge of exposed metal. UV channels match the civil steel atlas.
    constexpr double Bands[]={-1.,-.69,-.45,-.17,.02,.31,.72,1.};
    constexpr int Width=int(std::size(Bands)),Steps=12;
    for(int Crown=0;Crown<2;++Crown) for(int X=0;X<=Steps;++X)
    {
        const double U=double(X)/Steps;
        for(int Y=0;Y<Width;++Y)
        {
            const auto P=Mark.At(Crown,U,Bands[Y]);
            const int32 K=Vertices.Add(FVector(P.p.x,P.p.y,P.z)*100.);
            const bool Bright=Y==2 || Y==4;
            const bool Edge=Y==0 || Y==Width-1;
            const uint8 Tone=Edge ? 145 : Bright ? 217 : Y==3 ? 28 : 65;
            Colors.Emplace(Tone,uint8(Tone+6),uint8(Tone+9),uint8(0));
            Coords.Emplace(U*(Mark.end-Mark.start)/1.65,.5*Crown+.015*Bands[Y]);
            Finish.Emplace(Bright ? .24 : .54,Bright ? .82 : .36);
            Lighting.Emplace(0.,Y==3 ? .52 : 1.);
            Normals.Add(FVector::ZeroVector);
            if(X && Y) Indices.Append({K-Width-1,K-Width,K,K-Width-1,K,K-1});
        }
    }
    for(int I=0;I<Indices.Num();I+=3)
    {
        const int A=Indices[I],B=Indices[I+1],C=Indices[I+2];
        const auto N=(Vertices[C]-Vertices[A])^(Vertices[B]-Vertices[A]);
        Normals[A]+=N;
        Normals[B]+=N;
        Normals[C]+=N;
    }
    const FVector Axis(Mark.axis.x,Mark.axis.y,Mark.grade);
    for(auto& N:Normals)
    {
        N.Normalize();
        Tangents.Emplace((Axis-N*(Axis|N)).GetSafeNormal(),false);
    }
    Guardrail->CreateMeshSection(NextScar,Vertices,Indices,Normals,Coords,Finish,Lighting,{},Colors,Tangents,false);
    if(NextScar) Guardrail->SetMaterial(NextScar,Guardrail->GetMaterial(0));
    Scars[NextScar]=Location;
    NextScar=(NextScar+1)%ScarLimit;
    ScarCount=FMath::Min(ScarCount+1,ScarLimit);
}

void FTyreEffects::Burst(const RivWay::ImpactFX::Strike& Impact,FColor Paint,FColor Other)
{
    if(Impact.rail) MarkRail(Impact);
    using Material=RivWay::ImpactFX::Material;
    const auto Type=Impact.material;
    LastMaterial=int(Type);
    const bool Body=Type==Material::Bodywork;
    const bool Sand=Type==Material::Sand,Green=Type==Material::Foliage;
    const bool Wood=Type==Material::Timber,Stone=Type==Material::Masonry;
    const double Damp=Impact.wet;
    const RivWay::ImpactFX::Plume Fx(Type,Impact.speed,Impact.scrape,Damp);
    const double Power=Fx.force;
    const FVector Point=FVector(Impact.origin.x,Impact.origin.y,
        RivWay::Pavement::Height(Impact.origin,Impact.upper))*100.;
    const FVector Source=Point+FVector(0.,0.,Impact.height*100.);
    const FVector Normal(Impact.normal.x,Impact.normal.y,0.);
    const FVector Tangent(-Normal.Y,Normal.X,0.);
    const FVector Incoming(Impact.travel.x,Impact.travel.y,0.);
    // Throw chips along the contacting face and back towards the lane.
    // Moving cars carry the burst with them. A fixed barrier does not.
    const auto Lateral=Tangent*(Incoming|Tangent);
    const FVector Motion=(Body ? Incoming : Lateral)*(Impact.scrape ? 25. : 42.);
    auto Scatter=[&](EKind Style,FColor Colour,double Radius,double Lifetime,double Alpha,double Lift)
    {
        auto& P=Puffs[Debris];
        Debris=Paths+(Debris+1-Paths)%Shards;
        P={};
        P.Kind=Style;
        P.Base=Point.Z;
        P.Upper=Impact.upper;
        P.Angle=Noise.FRandRange(-PI,PI);
        P.Spin=Noise.FRandRange(-25,25);
        P.Size=Radius;
        P.Life=Lifetime;
        P.Shade=Colour;
        P.Opacity=Alpha;
        // The contact normal points into the obstacle. Throw a fan along
        // its face, allowing fine debris to clear the body before it falls.
        const double Sign=Noise.FRand()<.5f ? -1. : 1.;
        const double Spread=Noise.FRandRange(1,Body ? 23 : 11);
        P.Centre=Source+Tangent*(Spread*Sign)-Normal*Noise.FRandRange(2,6)+
                 FVector(0.,0.,Noise.FRandRange(-6,8));
        const double Fast=Noise.FRand()<.68f ? 1. : .42;
        const auto Across=Tangent*(Sign*Noise.FRandRange(674,1332)*(Body ? 1.24 : 1.));
        const auto Bounce=Normal*Noise.FRandRange(31,Body ? 142 : 388);
        P.Velocity=Motion*Noise.FRandRange(.24f,.93f)+
            ((Across-Bounce)*Fast+FVector::UpVector*Noise.FRandRange(87.f,float(Lift)))*Power;
        // A brief second wave of chips from the same fixed origin.
        if(!Impact.scrape && Style!=EKind::Spark && Noise.FRand()<.36f)
            P.Age=-Noise.FRandRange(.016f,.067f);
        return &P;
    };
    if(Fx.pulse>0.)
    {
        auto* P=Scatter(EKind::Heat,FColor(255,146,41),14.+36.*Power,.104,Fx.pulse,100.);
        P->Age=0.;
        P->Velocity=Motion*.63;
        P->Centre=Source-Normal*6.;
    }
    for(int I=0;I<Fx.sparks;++I)
    {
        const float Hot=Noise.FRand();
        auto* Spark=Scatter(EKind::Spark,FColor(255,uint8(93+142*Hot),uint8(18+102*Hot)),
            Noise.FRandRange(.61f,1.72f),(.09+Noise.FRandRange(.21f,.59f)*Power)*(1.-.38*Damp),.997,742.);
        Spark->Velocity+=Tangent*Noise.FRandRange(-574,574)*Power;
        if(I%5==0) Spark->Velocity.Z*=-.61;
        else Spark->Velocity.Z+=Noise.FRandRange(68,234)*Power;
        // A tearing seam keeps shedding hot swarf just behind the first
        // fast shower. Maintain short contact even on a low frame rate.
        if(!Impact.scrape && I%4==2)
        {
            Spark->Age=-Noise.FRandRange(.033f,.092f);
            Spark->Velocity=Spark->Velocity*.65+Motion*.31;
            Spark->Velocity.Z+=84.*Power;
        }
    }
    for(int I=0;I<Fx.flakes;++I)
    {
        const auto Dye=Body && (I%2) ? Other : Paint;
        auto* P=Scatter(EKind::Enamel,Dye,Noise.FRandRange(1.3f,5.3f)*Power,
            Noise.FRandRange(.48f,1.32f),.98,893.);
        P->Spin*=1.79;
    }
    const FColor Earth=Sand ? FColor(226,166,88) : Wood ? FColor(184,135,81) : Green ?
        FColor(129,141,66) : Stone ? FColor(173,164,145) : Type==Material::Gravel ?
        FColor(139,102,68) : FColor(152,154,154);
    for(int I=0;I<Fx.chunks;++I)
    {
        EKind Kind=EKind::Fragment;
        FColor Dye(87,98,117);
        double Size=Noise.FRandRange(2.1f,7.35f),Up=942.;
        switch(Type)
        {
            case Material::Bodywork:
                if(Fx.glass && I%2) { Kind=EKind::Glass; Dye=FColor(166,217,235); }
                else if(I%3) { Kind=EKind::Strip; Dye=FColor(52,58,63); Size*=1.47; }
                break;
            case Material::Steel:
                if(I%4==0) Dye=FColor(206,211,221);
                break;
            case Material::Timber:
                Kind=I%3 ? EKind::Splinter : EKind::Fibre;
                Size*=1.78;
                Dye=I%3 ? (I%2 ? FColor(252,201,131) : FColor(174,96,53)) : FColor(128,79,45);
                break;
            case Material::Polymer:
                Kind=EKind::Strip;
                Size*=1.67;
                Dye=I%3 ? (I%2 ? FColor(238,111,26) : FColor(244,202,39)) : FColor(34,39,46);
                break;
            case Material::Foliage:
                Kind=I%4 ? EKind::Leaf : EKind::Husk;
                Dye=I%3 ? (I%2 ? FColor(146,173,56) : FColor(81,122,42)) : FColor(173,118,48);
                Size*=1.39;
                Up=1192.;
                break;
            case Material::Gravel:
                Kind=EKind::Spall;
                Dye=I%2 ? Earth : FColor(92,77,61);
                Size*=.79;
                break;
            default:
                Kind=EKind::Spall;
                Dye=I%3 ? FColor(119,108,97) : FColor(200,191,170);
                break;
        }
        auto* P=Scatter(Kind,Dye,Size*Power,Noise.FRandRange(.72f,1.57f),.997,Up);
        if(Kind==EKind::Leaf) { P->Life*=1.48; P->Spin*=.77; }
        if(Wood && I%2)
        {
            P->Velocity.Z+=Power*234.;
            P->Velocity-=Normal*((P->Velocity|Normal)*.72);
        }
    }
    for(int I=0;I<Fx.grains;++I)
    {
        const EKind Shape=Wood ? EKind::Fibre : Green ? EKind::Husk : EKind::Grit;
        const FColor Tinting=(Wood || Green || Sand || Stone || I%3) ? Earth : FColor(52,48,40);
        auto* P=Scatter(Shape,Tinting,Noise.FRandRange(1.1f,3.6f)*Power,
                         Noise.FRandRange(.32f,.87f),.95,1021.);
        if(I%3==0) P->Velocity.Z*=-.51;
    }
    for(int I=0;I<Fx.drops;++I)
    {
        auto* P=Scatter(EKind::Drop,FColor(197,226,243),Noise.FRandRange(.42f,1.21f),
            Noise.FRandRange(.23f,.63f),.72,857.);
        P->Centre.Z=I%3 ? Point.Z+4. : Source.Z;
        P->Velocity.Z+=164.;
    }
    for(int I=0;I<Fx.clouds;++I)
    {
        const bool Floor=I%3==0;
        const bool WetMist=Damp>.16 && I%2;
        auto* P=Scatter(WetMist ? EKind::Mist : EKind::Powder,WetMist ? FColor(166,193,206) : Earth,
            Noise.FRandRange(24,59)*Power,Noise.FRandRange(.43f,1.3f)*(Sand ? 1.42 : 1.),
            WetMist ? .44*Damp : Fx.dust*(Floor ? .56 : Wood || Green ? .55 : .7),825.);
        P->Spin*=.044;
        P->Velocity*=Floor ? .83 : .57;
        P->Velocity.Z=Floor ? 46. : FMath::Max(114.,P->Velocity.Z);
        if(Floor) P->Centre.Z=Point.Z+8.;
        P->Step=P->Velocity*.064;
    }
}

void FTyreEffects::Clear(bool Clean)
{
    HitCount=0;
    if(ScarCount && Clean)
    {
        Guardrail->ClearAllMeshSections();
        ScarCount=NextScar=0;
    }
    if(Drawing) Mesh->SetVisibility(false);
    if(Writing) Ribbon->SetVisibility(false);
    Drawing=Writing=false; LocalMarks=false; Events={}; Debris=Paths; LastMaterial=-1;
    for(auto& Axle:Axles) Axle.Stop(Clean);
    for(auto& Jet:Jets) Jet={};
    Burning=0;
    for(auto& P:Puffs) P.Life=0;
    for(auto& M:Marks) M.Alpha=0;
    Start=Dust=SplashHead=0;
    Noise.Reset();
}

FString FTyreEffects::Summary() const
{
    int Rubber=0,Ruts=0,Live=0,DustCloud=0,Chips=0;
    int Sparks=0,Fragments=0,SprayCount=0,PoolDrops=0;
    for(int I=Paths+Shards;I<Particles;++I) PoolDrops+=Puffs[I].Age<Puffs[I].Life;
    for(const auto& M:Marks) if(M.Alpha>0) (M.Kind==EKind::Rut ? Ruts : Rubber)++;
    for(const auto& P:Puffs) if(P.Age<P.Life)
    {
        ++Live;
        Sparks+=P.Kind==EKind::Spark;
        Fragments+=(P.Kind>=EKind::Fragment && P.Kind<=EKind::Strip) || P.Kind==EKind::Enamel ||
                   P.Kind==EKind::Spall || P.Kind==EKind::Fibre;
        SprayCount+=P.Kind==EKind::Mist || P.Kind==EKind::Drop;
        DustCloud+=P.Kind==EKind::Sand || P.Kind==EKind::Loam || P.Kind==EKind::Shingle || P.Kind==EKind::Powder;
        Chips+=P.Kind==EKind::Chaff || P.Kind==EKind::Chip || P.Kind==EKind::Grit || P.Kind==EKind::Husk;
    }
    return FString::Printf(TEXT("rubber=%d ruts=%d particles=%d dust=%d debris=%d film=%.3f sand=%.3f bot=%.3f sparks=%d shards=%d spray=%d material=%d jets=%d railmarks=%d pool=%d beads=%.3f"),
        Rubber,Ruts,Live,DustCloud,Chips,BodyFilm(0).amount,BodyFilm(0).sand,BodyFilm(2).amount,
        Sparks,Fragments,SprayCount,LastMaterial,Burning,ScarCount,PoolDrops,Panel(0).beads);
}

void FTyreEffects::Update(const RivWay::RoadSession& Game,const RivWay::Car& Local,
                          const RivWay::Car* Friend,int FriendModel,double Dt,bool Visible,double Pedal,double Rain,double Sunlight,int RemotePaint,float FallingRain,float StandingWater)
{
    HitCount=0;
    if(!Mesh) return;
    Wet=Rain;
    Precipitation=FallingRain;
    Pooled=StandingWater;
    Light=Sunlight;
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
            else Axles[I+2].Stop(!B.active && !B.Retained());
        }
        auto Enamel=[&](int Index)
        {
            const bool Bot=Index>=2;
            const bool Police=Bot ? Game.bots[Index-2].Cop() : Game.profile.police;
            if(Police) return FColor(208,222,233);
            const int Id=Bot ? Game.bots[Index-2].paint : Index==1 ? RemotePaint : Game.profile.Current().paint;
            const auto Colour=RivWay::Paints[FMath::Clamp(Id,0,RivWay::PaintCount-1)];
            return FColor(uint8(Colour>>16),uint8(Colour>>8),uint8(Colour));
        };
        Events.Observe(Game,Local,Friend,FriendModel,Dt,
            [&](RivWay::ImpactFX::Strike Impact)
            {
                if(Wet>.006)
                    Impact.wet=Wet*RivWay::Weather::RainShare(RivWay::Ecology::Climate(Impact.origin).arid)*
                        (1.-RivWay::Weather::Cover(Impact.origin,Impact.upper).Shade(Impact.origin));
                if(HitCount<int(UE_ARRAY_COUNT(Hits))) Hits[HitCount++]=Impact;
                Burst(Impact,Enamel(Impact.owner),Enamel(Impact.peer));
            });
    }
    for(auto& Axle:Axles) Axle.Placed=false;
    for(int I=0;I<ScarCount;++I)
    {
        const bool Near=FVector::DistSquared(Eye,Scars[I])<16000.*16000.;
        if(Guardrail->IsMeshSectionVisible(I)!=Near) Guardrail->SetMeshSectionVisible(I,Near);
    }
    const auto Old=Quads;
    Quads=0;
    PaintMarks(Dt,Eye);
    // Fine entrained grit trails a faster, translucent pressure front.
    if(Game.waveTime>0. || (Game.pulse>0. && Game.pulseRadius>0.))
    {
        const double Age=RivWay::Limit(1.-(Game.waveTime>0 ? Game.waveTime : Game.pulse)/.68,0.,1.);
        for(int J=0;J<96;++J)
        {
            const double A=J*2.399963+Age*.17;
            const double Drift=.5+.5*std::sin(J*13.8);
            const double R=(Game.waveTime>0 ? Game.waveRadius : Game.pulseRadius)*(1.-(1.-Age)*(1.-Age))*(.78+.22*Drift);
            const auto P=(Game.waveTime>0 ? Game.waveOrigin : Game.pulseOrigin)+RivWay::Point{std::cos(A),std::sin(A)}*R;
            const double Z=RivWay::Pavement::Height(P,Local.mainRoad)+.19+Age*(1.8-Drift);
            const FVector C=FVector(P.x,P.y,Z)*100.;
            const auto X=Right*(64.+109.*Age+44.*Drift),Y=Up*(26.+65.*Age);
            const auto Alpha=uint8((29.+40.*Drift)*std::sin(Age*RivWay::Pi));
            Quad(C-X-Y,C+X-Y,C+X+Y,C-X+Y,FColor(209,219,222,Alpha),double(EKind::Smoke));
        }
    }
    for(auto& P:Puffs)
    {
        if(P.Age>=P.Life) continue;
        P.Age+=Dt;
        if(P.Age<0. || P.Age>=P.Life) continue;
        const double Elapsed=FMath::Min(Dt,P.Age);
        const double Age=P.Age/P.Life;
        const bool Shard=(P.Kind>=EKind::Fragment && P.Kind<=EKind::Strip) || P.Kind==EKind::Enamel ||
                         P.Kind==EKind::Spall || P.Kind==EKind::Fibre || P.Kind==EKind::Husk;
        const bool Drop=P.Kind==EKind::Drop;
        const bool Grain=P.Kind==EKind::Chip || P.Kind==EKind::Chaff || P.Kind==EKind::Grit || Drop || Shard;
        const bool Spark=P.Kind==EKind::Spark;
        if(Grain || Spark)
        {
            const bool Flutter=P.Kind==EKind::Chaff || P.Kind==EKind::Leaf || P.Kind==EKind::Husk;
            if(Spark || Drop || P.Kind==EKind::Grit) P.Velocity*=std::exp(-Elapsed*(Drop ? 2.21 : 1.28));
            P.Velocity.Z-=(Flutter ? 513. : 981.)*Elapsed;
            if(Flutter)
            {
                P.Velocity*=std::exp(-Elapsed*2.13);
                P.Velocity.Y+=std::sin(P.Angle+P.Spin*P.Age)*Elapsed*446.;
            }
            const auto Location=P.Centre+P.Velocity*Elapsed;
            if((Spark || Shard || Drop || P.Kind==EKind::Grit) && Location.Z<P.Base+36.)
            {
                const auto Patch=RivWay::Pavement::Mesh().Find({Location.X*.01,Location.Y*.01},P.Upper);
                if(Patch) P.Base=Patch.height*100.;
            }
            P.Centre=Location;
            if(P.Centre.Z<P.Base)
            {
                if((Shard || Spark) && P.Bounces<2 && !Flutter && P.Velocity.Z<-77.)
                {
                    ++P.Bounces;
                    P.Centre.Z=P.Base+1.2;
                    const double Rebound=Spark ? .74 : P.Kind==EKind::Spall ? .53 : .47;
                    P.Velocity*=Rebound;
                    if(Spark)
                    {
                        P.Velocity.Z-=142.;
                        P.Size*=.81;
                        P.Opacity*=.87;
                    }
                    P.Velocity.Z*=-.679;
                    P.Spin*=-.43;
                }
                else { P.Life=0; continue; }
            }
        }
        else
        {
            const double Drag=std::exp(-Elapsed*(P.Kind==EKind::Smoke ? 1.72 : 2.29));
            P.Centre+=P.Velocity*(Elapsed*(1.+Drag)*.5);
            P.Velocity*=Drag;
        }
        const auto C=P.Centre;
        const double RangeSq=FVector::DistSquared(C,Eye);
        if(RangeSq>(Grain ? 5500.*5500. : 17200.*17200.)) continue;
        const double Near=Grain || Spark ? 1. : RivWay::Smooth((RangeSq-2500.)/21000.);
        P.Shade.A=uint8(255*P.Opacity*Near*(1.-RivWay::Smooth(Age)));
        if(!P.Shade.A) continue;
        FVector X,Y;
        if(Spark || Drop)
        {
            X=(P.Velocity^View.GetUnitAxis(EAxis::X)).GetSafeNormal()*P.Size;
            Y=P.Velocity*(Drop ? .0026 : .006+.011*(1.-Age));
        }
        else
        {
            const double Size=Grain ? P.Size : P.Size*(.71+3.06*Age);
            const double Angle=P.Angle+P.Age*P.Spin;
            const double Cos=std::cos(Angle)*Size,Sin=std::sin(Angle)*Size;
            X=Right*Cos+Up*Sin;
            const double Aspect=P.Kind==EKind::Fibre ? .137 : P.Kind==EKind::Husk ? .311 :
                P.Kind==EKind::Splinter ? .228 : P.Kind==EKind::Strip ? .485 :
                P.Kind==EKind::Chaff ? .26 : Grain ? .71 : .93;
            Y=(Up*Cos-Right*Sin)*Aspect;
            if(Shard)
            {
                const double Pitch=P.Angle+P.Age*P.Spin*.654;
                Y=Y*std::cos(Pitch)+View.GetUnitAxis(EAxis::X)*(Size*Aspect*std::sin(Pitch));
            }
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
        FColor Shade=P.Shade;
        if(P.Kind==EKind::Heat)
        {
            Shade.A=uint8(Shade.A*(1.-Age)*(1.-Age));
        }
        else if(Spark)
        {
            // The hot white core turns gold, then cools to a red cinder.
            Shade.G=uint8(Shade.G*(1.-.85*Age));
            Shade.B=uint8(Shade.B*(1.-Age));
        }
        else
        {
            const double Brilliance=Shard && P.Kind==EKind::Glass ?
                1.+1.38*RivWay::Smooth((std::cos(P.Angle+P.Spin*P.Age)-.786)*4.69) :
                Shard ? .724+.243*std::sin(P.Angle+P.Spin*P.Age) : 1.;
            const double Gain=(P.Kind>=EKind::Enamel ? .14+.86*Light : Light)*Brilliance;
            Shade.R=uint8(FMath::Min(255.,Shade.R*Gain));
            Shade.G=uint8(FMath::Min(255.,Shade.G*Gain));
            Shade.B=uint8(FMath::Min(255.,Shade.B*Gain));
        }
        Quad(C-X-Y,C+X-Y,C+X+Y,C-X+Y,Shade,double(P.Kind));
    }
    for(const auto& Bot:Game.bots)
        if(Bot.FireLeft()>0.) WreckFire(Bot,Eye,Right,Up);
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
