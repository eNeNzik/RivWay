#include "PadGameMode.h"
#include "RoadGame.h"
#include "ConvoyState.h"
#include "DriveLobby.h"
#include "RivFlight.h"
#include "ForestZone.h"
#include "Graphics.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"

namespace RivFlight
{
using RivWay::Point;
using RivWay::Prefab;
using RivWay::Breeze::Shed;

struct FGroup
{
    TWeakObjectPtr<UHierarchicalInstancedStaticMeshComponent> Instances;
    Prefab Species=Prefab::Fir;
    bool Tree=false;
};
struct FSource
{
    FVector Base{};
    float Height=0,Spread=0;
    Prefab Species=Prefab::Fir;
    bool Tree=false;
};
struct FLeaf
{
    FVector Location{},Velocity{};
    FColor Tone;
    Shed Kind=Shed::None;
    double Age=0,Life=0,Seed=0,Size=0,Floor=0,Check=0;
    bool FromTree=false;
};
struct FDraught
{
    FVector Centre{},Tangent{};
    double Speed=0;
};

static FColor Pigment(Prefab Plant,Shed Form,double T)
{
    using P=Prefab;
    if(Form==Shed::Float) return FColor(227,219,179);
    if(Form==Shed::Wing) return FColor(191,146,71);
    if(Form==Shed::Husk) return FColor(197,164,97);
    if(Form==Shed::Needle) return T<.68 ? FColor(151,124,59) : FColor(89,108,59);
    switch(Plant)
    {
        case P::Poppy: return FColor(215,67,37);
        case P::Daisy: return FColor(238,224,209);
        case P::Cornflower: return FColor(97,131,214);
        case P::Buttercup:
        case P::Sunflower: return FColor(248,183,39);
        case P::Cosmos:
        case P::Fireweed: return FColor(221,101,148);
        case P::Lavender:
        case P::Lupine: return FColor(157,113,211);
        case P::Spirea:
        case P::RockRose:
        case P::Yarrow: return FColor(247,201,185);
        case P::Maple: return T<.49 ? FColor(186,68,28) : FColor(225,137,34);
        case P::Birch:
        case P::Aspen: return T<.61 ? FColor(225,163,36) : FColor(171,162,48);
        case P::Oak:
        case P::Beech: return T<.46 ? FColor(166,99,43) : FColor(191,137,47);
        default: return T<.51 ? FColor(122,148,46) : FColor(179,150,50);
    }
}

struct FCanopy
{
    TArray<FGroup> Groups;
    TArray<FSource> Trees,Plants;
    TArray<FLeaf> Fragments;
    TArray<FDraught,TInlineAllocator<RivWay::BotCount+2>> Wakes;
    double Recheck=0,NextLeaf=0,NextSeed=0;
    FVector LastPosition{};
    int Quality=-1;

    void Reset()
    {
        Trees.Reset(); Plants.Reset(); Fragments.Reset();
        Recheck=NextLeaf=NextSeed=0.;
    }

    void Bind(ARivPad& Pad,int Level)
    {
        if(Quality==Level) return;
        Quality=Level;
        Reset();
        Groups.Reset();
        if(!RivWay::Graphics::GroundCover(Level)) return;
        // This includes the extra stands created by the High & Ultra
        // planting pass. Component tags survive cooking and mesh overrides.
        TInlineComponentArray<UHierarchicalInstancedStaticMeshComponent*> Fields(&Pad);
        TMap<FName,Prefab> Names;
        for(int I=int(Prefab::Fir);I<=int(Prefab::Fireweed);++I)
            if(RivWay::Breeze::Litter(Prefab(I),.47)!=Shed::None)
                Names.Emplace(FName(ANSI_TO_TCHAR(RivWay::Prefabs[I].name)),Prefab(I));
        for(auto* Group:Fields)
        {
            for(const auto Tag:Group->ComponentTags)
            {
                const auto* Plant=Names.Find(Tag);
                if(!Plant) continue;
                Groups.Add(FGroup{Group,*Plant,*Plant<=Prefab::Palm});
                break;
            }
        }
    }

    void Query(const FVector& Eye,const FVector& Forward)
    {
        Trees.Reset(); Plants.Reset();
        LastPosition=Eye;
        Recheck=.22;
        // Query the renderer's existing cluster hierarchy. Never walk all
        // island transforms, and never treat a hidden stand as a source.
        for(const auto& Entry:Groups)
        {
            const auto* Field=Entry.Instances.Get();
            if(!Field || !Field->IsVisible() || Field->bHiddenInGame ||
               Field->IsAsyncBuilding() || !Field->IsTreeFullyBuilt() || !Field->GetStaticMesh()) continue;
            const FVector Probe=Eye+Forward*(Entry.Tree ? 23. : 13.);
            const float Range=Entry.Tree ? 41.f : 23.f;
            const auto Hits=Field->GetInstancesOverlappingSphere(Probe*100.,100.f*Range,true);
            const auto Crown=RivWay::Botany::Radius(Entry.Species);
            const auto Bounds=Field->GetStaticMesh()->GetBounds();
            auto& Sources=Entry.Tree ? Trees : Plants;
            for(int Index:Hits)
            {
                FTransform Pose;
                if(!Field->GetInstanceTransform(Index,Pose,true)) continue;
                const auto Base=Pose.GetLocation()*.01;
                const auto Scale=Pose.GetScale3D().GetAbs();
                if(FVector::DistSquared(Base,Probe)>Range*Range || Base.Z>Eye.Z+19.) continue;
                const double Height=Entry.Tree ? Crown.height : (Bounds.Origin.Z+Bounds.BoxExtent.Z)*.01;
                const double Width=Entry.Tree ? Crown.leaves : FMath::Max(Bounds.BoxExtent.X,Bounds.BoxExtent.Y)*.01;
                if(Base.Z+Height*Scale.Z<Eye.Z-8.) continue;
                Sources.Add(FSource{Base,float(Height*Scale.Z),float(Width*FMath::Min(Scale.X,Scale.Y)),
                                    Entry.Species,Entry.Tree});
            }
        }
    }

    void Trails(const APadCar& Player,const FVector& Eye)
    {
        Wakes.Reset();
        auto Sample=[&](const RivWay::Car& Vehicle)
        {
            if(std::abs(Vehicle.speed)<11.) return;
            const Point Axle{Vehicle.x,Vehicle.y};
            if((Axle-Point{Eye.X,Eye.Y}).length()>54.) return;
            const Point Axis=Vehicle.Direction();
            Wakes.Add(FDraught{FVector(Axle.x,Axle.y,RivWay::Pavement::Height(Axle,Vehicle.mainRoad)+.47),
                                  FVector(Axis.x,Axis.y,0.),std::abs(Vehicle.speed)});
        };
        Sample(Player.State);
        if(Player.Lobby && Player.Lobby->Other()) Sample(*Player.Lobby->Other());
        for(const auto& Bot:Player.Game->Run.bots) if(Bot.active) Sample(Bot.body);
    }

    void Detach(const FSource& From,double Time,double Strength,FRandomStream& R)
    {
        const Shed Type=RivWay::Breeze::Litter(From.Species,R.FRand());
        const auto Fall=RivWay::Breeze::Motion(Type);
        const double Angle=R.FRand()*TWO_PI;
        const double Spread=From.Spread*R.FRandRange(.34f,.84f);
        const double Height=From.Height*(From.Tree ? R.FRandRange(.42f,.77f) : R.FRandRange(.57f,.94f));
        const FVector Tip=From.Base+FVector(std::cos(Angle)*Spread,std::sin(Angle)*Spread,Height);
        const auto Flow=RivWay::Breeze::Wind({Tip.X,Tip.Y},Time)*Strength;
        auto& Item=Fragments.AddDefaulted_GetRef();
        Item.FromTree=From.Tree;
        Item.Kind=Type;
        Item.Size=Fall.length*R.FRandRange(.61f,1.15f);
        Item.Seed=R.FRand()*TWO_PI;
        Item.Floor=From.Base.Z;
        Item.Velocity=FVector(Flow.x,Flow.y,-Fall.sink);
        // When entering a grove at speed, some leaves are already on
        // their way down. Backfill only along this particular tree's path.
        const double AirTime=From.Tree ? FMath::Max(0.,Height-.61)/Fall.sink : 0.;
        const double Travel=From.Tree ? R.FRandRange(0.f,.93f)*FMath::Min(AirTime,7.1) : 0.;
        Item.Location=Tip+Item.Velocity*Travel;
        Item.Tone=Gradation(Pigment(From.Species,Type,R.FRand()),R.FRandRange(.83f,1.09f));
        Item.Life=FMath::Min(8.5,FMath::Max(1.3,AirTime-Travel+R.FRandRange(1.36f,2.93f)));
    }
    bool Animate(FLeaf& Item,double Time,double Dt,double Strength,const FVector& Eye,
                 const FVector& Forward,RivFlight::FBatch& Batch,bool Main)
    {
        using namespace RivWay::Breeze;
        Item.Age+=Dt;
        if(Item.Age>=Item.Life) return false;
        const double P=Item.Seed+Time*2.74;
        const auto Fall=Motion(Item.Kind);
        const bool Silk=Item.Kind==Shed::Float;
        const auto Flow=Wind({Item.Location.X,Item.Location.Y},Time)*Strength;
        const double Sway=Fall.wobble*Strength;
        const FVector Target(Flow.x+Sway*std::sin(P),Flow.y+Sway*std::cos(P*.63),
            -Fall.sink+Sway*(Silk ? .63 : .52)*std::sin(1.59*P));
        Item.Velocity+=(Target-Item.Velocity)*(1.-std::exp(-3.76*Dt));
        for(const auto& Wake:Wakes)
        {
            const FVector D=Item.Location-Wake.Centre;
            if(D.SizeSquared()>111.) continue;
            const double Along=FVector::DotProduct(D,Wake.Tangent);
            if(Along>1.7 || Along<-9.2) continue;
            const auto Whirl=D-Wake.Tangent*Along;
            const double Force=RivWay::Smooth((4.6-Whirl.Size())*.29)*RivWay::Smooth((9.2+Along)*.17)*
                RivWay::Smooth((Wake.Speed-10.)*.033);
            Item.Velocity+=(Whirl.GetSafeNormal()*7.+Wake.Tangent*11.+FVector(0.,0.,13.))*Force*Dt;
        }
        Item.Location+=Item.Velocity*Dt;
        const FVector Offset=Item.Location-Eye;
        const double Range=Offset.Size();
        if(Range>72. || FVector::DotProduct(Offset,Forward)<-6.) return false;
        // Probe the actual road deck when it is under the leaf, including
        // the upper layer of a crossing. Sparse terrain probes elsewhere.
        const Point At{Item.Location.X,Item.Location.Y};
        Item.Check-=Dt;
        const auto Deck=RivWay::Pavement::Mesh().Find(At,Main);
        if(Deck) { Item.Floor=Deck.height; Item.Check=0; }
        else if(Item.Check<=0)
        {
            Item.Floor=RivWay::Ground(At);
            Item.Check=Item.Location.Z-Item.Floor>2. ? .34 : .13;
        }
        const double Clearance=Item.Location.Z-Item.Floor;
        if(Clearance<.5*Item.Size) return false;
        const double Fade=RivWay::Smooth(Item.Age*6.2)*RivWay::Smooth((Item.Life-Item.Age)*1.57)*
            RivWay::Smooth((Clearance-.5*Item.Size)*3.9)*RivWay::Smooth((Range-.59)*1.8)*
            RivWay::Smooth(((Item.FromTree ? 54. : 29.)-Range)*.071);
        if(Fade<.015) return true;
        const double Spin=Item.Seed*5.4+Item.Age*Fall.tumble;
        const double Pitch=.95*std::sin(P+Spin*.48);
        const auto Long=FVector(std::cos(Spin)*std::cos(Pitch),std::sin(Spin)*std::cos(Pitch),std::sin(Pitch));
        const auto Axis=(Long^FVector::UpVector).GetSafeNormal();
        const double Roll=.57+1.28*std::cos(Spin*.51+P);
        auto X=(Axis*std::cos(Roll)+(Axis^Long)*std::sin(Roll))*Item.Size*Fall.aspect*.5;
        auto Y=Long*Item.Size*.5;
        if(Silk)
        {
            X=(Offset^FVector::UpVector).GetSafeNormal()*Item.Size*.61;
            Y=(X^Offset).GetSafeNormal()*Item.Size*.61;
        }
        const auto C=Item.Location;
        auto Ink=Gradation(Item.Tone,.764+.23*std::abs(std::cos(Spin)));
        Ink.A=uint8(255.*Fade);
        Batch.Face(C-X-Y,C+X-Y,C+X+Y,C-X+Y,Ink,int(Item.Kind));
        return true;
    }

    void SharedLitter(FBatch& Batch,const FVector& Eye,const FVector& Forward,
                      double Time,double Strength,bool Main)
    {
        // Stable per-plant emissions. Changing camera direction or joining
        // mid-flight cannot advance another tree's random sequence.
        Fragments.Reset();
        if(Strength<.01) return;
        const auto Emit=[&](const TArray<FSource>& Sources,double Period)
        {
            for(const auto& Source:Sources)
            {
                const uint32 Key=uint32(FMath::RoundToInt(Source.Base.X*20.))*73856093u ^
                    uint32(FMath::RoundToInt(Source.Base.Y*20.))*19349663u ^ uint32(Source.Species)*83492791u;
                const double Cycle=Time/Period+double(Key%65536u)/65536.;
                const auto Pass=uint32(Cycle);
                const double Age=(Cycle-Pass)*Period;
                if(Age>8.5) continue;
                FRandomStream Seed(int32(Key^(Pass*2654435761u)));
                if(!Source.Tree && Seed.FRand()>.27f) continue;
                Detach(Source,Time-Age,Strength,Seed);
                auto& Item=Fragments.Last();
                Item.Age=Age;
                if(Age<Item.Life)
                {
                    const auto Motion=RivWay::Breeze::Motion(Item.Kind);
                    const double Phase=Item.Seed+Time*2.74;
                    const double Sway=Motion.wobble*Strength;
                    Item.Location+=Item.Velocity*Age+FVector(std::sin(Phase),std::cos(Phase*.63),
                        .38*std::sin(1.59*Phase))*(Sway*RivWay::Smooth(Age));
                    Animate(Item,Time,0.,Strength,Eye,Forward,Batch,Main);
                }
                Fragments.Pop(EAllowShrinking::No);
            }
        };
        Emit(Trees,9.7);
        Emit(Plants,14.3);
    }
    void Update(const APadCar& Player,FBatch& Batch,const FVector& Eye,const FVector& Forward,
                double Time,double Dt,double Strength,FRandomStream& R,bool Shared)
    {
        if(!RivWay::Graphics::GroundCover(Quality)) return;
        Recheck-=Dt;
        if(Recheck<=0 || FVector::DistSquared(LastPosition,Eye)>121.) Query(Eye,Forward);
        if(Shared)
        {
            Wakes.Reset();
            SharedLitter(Batch,Eye,Forward,Time,Strength,Player.State.mainRoad);
            return;
        }
        const double Speed=std::abs(Player.State.speed);
        if(Strength>0. && Dt>0)
        {
            auto Release=[&](const TArray<FSource>& Area,double& Remaining,bool Tree)
            {
                if(Area.IsEmpty()) { Remaining=0.; return; }
                const double Density=RivWay::Limit(Area.Num()/(Tree ? 12. : 28.),.24,1.);
                const double QualityScale=Quality==RivWay::Graphics::High ? .79 : 1.;
                const double Rate=Strength*Density*QualityScale*
                    (Tree ? 14.+.58*Speed : 6.+.34*Speed);
                Remaining-=Rate*Dt;
                while(Remaining<0.)
                {
                    // Prefer nearby sources at road level without repeatedly
                    // emitting from the same trunk or grass clump.
                    const auto& One=Area[R.RandRange(0,Area.Num()-1)];
                    const auto& Two=Area[R.RandRange(0,Area.Num()-1)];
                    const auto Ahead=Eye+Forward*FMath::Min(22.,6.+Speed*.38);
                    const auto& Site=FVector::DistSquared(One.Base,Ahead)<FVector::DistSquared(Two.Base,Ahead) ?
                                     One : Two;
                    Detach(Site,Time,Strength,R);
                    Remaining+=R.FRandRange(.4f,1.65f);
                }
            };
            Release(Trees,NextLeaf,true);
            Release(Plants,NextSeed,false);
        }
        if(Fragments.IsEmpty()) return;
        Trails(Player,Eye);
        for(int I=Fragments.Num()-1;I>=0;--I)
        {
            if(!Animate(Fragments[I],Time,Dt,Strength,Eye,Forward,Batch,Player.State.mainRoad))
                Fragments.RemoveAtSwap(I,1,EAllowShrinking::No);
        }
    }
};

struct FFlock
{
    TArray<FGlider,TInlineAllocator<4>> Birds;
    double Next=14.;
    FVector LeadPosition=FVector::ZeroVector;

    static double FlightRate(bool Study,bool Swift)
    {
        return Study ? (Swift ? .101 : .22) : 1.;
    }

    void Spawn(const FVector& Eye,FVector Forward,double Speed,FRandomStream& R,int Photo)
    {
        using namespace RivWay::Breeze;
        const auto Sight=Forward;
        Forward=Forward.GetSafeNormal2D();
        if(Forward.IsNearlyZero()) return;
        const FVector Across=FVector::UpVector^Forward;
        const double Side=R.FRand()<.5 ? -1. : 1.;
        const double Range=R.FRandRange(62.f,97.f)+Speed*2.32;
        auto Kind=Species({Eye.X,Eye.Y},Eye.Z,R.FRand());
        const bool Study=Photo>=4 && Photo<=7;
        if(Study) Kind=Bird(Photo-4);
        const bool Swift=Kind==Bird::Swift;
        const auto Form=Shape(Kind);
        const double Lead=Swift ? .71 : 1.;
        const double Elevation=Swift ? 8.4 : R.FRandRange(15.f,25.f);
        const double Angle=Study ? (Swift ? -2.35 : -.93) : R.FRandRange(-.37f,.41f);
        const auto Heading=(Across*Side+Forward*Angle).GetSafeNormal();
        // Enter near one side of the lens, then cross it with a shallow
        // curving flight path. Only the regression lens starts on the bird.
        auto Centre=Eye+Forward*(Range*Lead)+FVector(0,0,Elevation)-Across*Side*(Range*.437*Lead);
        if(Study)
            Centre=Eye+Sight*(Swift ? 6.8 : Kind==Bird::Rook ? 10.3 : 14.4)-
                   Heading*(Form.cruise*FlightRate(true,Swift)*2.86);
        const Point Above{Centre.X,Centre.Y};
        double Ground=RivWay::Ground(Above);
        if(!Study && Ground>Centre.Z+17.) return;
        const int Count=Kind==Bird::Hawk ? 1 : Swift ? R.RandRange(2,4) : R.RandRange(1,3);
        for(int I=0;I<Count;++I)
        {
            auto& Member=Birds.AddDefaulted_GetRef();
            Member.Origin=Centre-Heading*(I*3.49)+Forward*(I%2 ? 3.32 : -1.48)*I+
                          FVector(0,0,I*R.FRandRange(-.49f,.86f));
            Member.Heading=Heading;
            Member.Offset=R.FRandRange(0.f,6.28f);
            Member.Life=Study ? 6. : R.FRandRange(8.8f,13.6f);
            Member.Scale=R.FRandRange(.87f,1.13f);
            Member.Clearance=FMath::Max(0.,Ground+8.-Centre.Z);
            Member.Climb=Member.Clearance;
            Member.Kind=Kind;
        }
    }

    void Update(FBatch& Batch,const FVector& Eye,const FVector& Forward,double Speed,double Dt,
                FRandomStream& R,int Photo)
    {
        const bool Study=Photo>=4 && Photo<=7;
        if(Photo>=0 && !Study) return;
        if(Birds.IsEmpty() && (Next-=Dt)<=0.)
        {
            Spawn(Eye,Forward,Speed,R,Photo);
            Next=R.FRandRange(18.f,46.f);
        }
        for(int I=Birds.Num()-1;I>=0;--I)
        {
            auto& B=Birds[I];
            B.Age+=Dt;
            const double T=B.Age;
            if(T>=B.Life)
            {
                Birds.RemoveAtSwap(I,1,EAllowShrinking::No);
                continue;
            }
            const auto Form=RivWay::Breeze::Shape(B.Kind);
            const FVector Lateral=FVector::UpVector^B.Heading;
            const double Slow=FlightRate(Study,B.Kind==RivWay::Breeze::Bird::Swift);
            const double Wave=T*1.73+B.Offset;
            const double Turn=(T*.76+B.Offset*.15);
            const double V=Form.cruise*(.93+.07*B.Scale);
            const double Drift=3.17*(std::cos(Turn)-std::cos(B.Offset*.15));
            FVector Pos=B.Origin+B.Heading*(V*T*Slow)+
                        Lateral*(Drift*Slow)+FVector(0,0,.43*std::sin(Wave)+T*.153);
            B.Probe-=Dt;
            if(B.Probe<=0)
            {
                const FVector Ahead=Pos+B.Heading*9.;
                const auto Floor=RivWay::Ground({Ahead.X,Ahead.Y});
                B.Clearance=FMath::Max(0.,Floor+8.1-Pos.Z);
                B.Probe=.33;
            }
            B.Climb+=FMath::Clamp((B.Clearance-B.Climb)*Dt*2.24,-2.1*Dt,6.3*Dt);
            Pos.Z+=B.Climb;
            if(Study && I==0) LeadPosition=Pos*100.;
            const double Distance=FVector::Distance(Eye,Pos);
            const double Fade=RivWay::Smooth(T*.98)*RivWay::Smooth((B.Life-T)*.69)*
                RivWay::Smooth((353.-Distance)*.017);
            if(Fade<.01 || FVector::DotProduct(Pos-Eye,Forward)<-2.) continue;
            const auto Facing=B.Heading*V-Lateral*(2.41*std::sin(Turn))+
                              FVector(0,0,.744*std::cos(Wave)+.153);
            B.Pose(Batch,Pos,Facing,Eye,T,Fade);
        }
    }
};

struct FDriftingBrush
{
    UStaticMeshComponent* Bush=nullptr;
    RivWay::Breeze::Roller Plant;
    double Next=1.8,Stopped=0.;
    bool Visible=false;

    void Init(ARivPad& Pad)
    {
        auto* Model=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/World/Rural/SM_Tumbleweed"));
        if(!Model) return;
        Bush=NewObject<UStaticMeshComponent>(&Pad);
        Pad.AddInstanceComponent(Bush);
        Bush->SetupAttachment(Pad.GetRootComponent());
        Bush->SetMobility(EComponentMobility::Movable);
        Bush->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Bush->SetGenerateOverlapEvents(false);
        Bush->SetCanEverAffectNavigation(false);
        Bush->SetStaticMesh(Model);
        Bush->SetCastShadow(true);
        Bush->SetVisibility(false);
        Bush->RegisterComponent();
    }

    void End()
    {
        if(Bush && Visible) Bush->SetVisibility(false);
        Visible=false;
        Plant.rolling=false;
        Next=1.8;
    }

    void Update(const APadCar& Car,const FVector& Eye,const FVector& Forward,double Time,double Dt,
                double Strength,FRandomStream& R,int Photo)
    {
        using namespace RivWay;
        const bool Study=Photo==3 || Photo==8;
        if(!Bush || (Photo>=0 && !Study)) return;
        if(!Visible)
        {
            Next-=Dt;
            if(Strength<.04 || Next>0.) return;
            Next=.87;
            const Point Here{Car.State.x,Car.State.y};
            if(!Study && Ecology::Climate(Here).arid<.36) return;
            const auto Speed=std::abs(Car.State.speed);
            const auto Ahead=Car.State.Direction();
            const auto Lead=FMath::Clamp(38.+Speed*2.43,44.,148.);
            Breeze::Crossing Route;
            bool Found=false;
            for(double Fraction:{1.,.72,1.22})
            {
                const Point Origin=Study ? Here : Here+Ahead*(Lead*Fraction);
                if(Route.PlanAt(Origin)) { Found=true; break; }
            }
            if(!Found) return;
            const double Duration=Study ? 2.98 : FMath::Clamp(Lead/FMath::Max(1.,Speed),2.71,5.32);
            const double Pace=FMath::Clamp(-Route.start/Duration,3.6,7.2);
            Plant.Begin(Route,Study ? 1.11 : R.FRandRange(.73f,1.24f),Pace,R.FRand()*TWO_PI);
            if(!Study && Speed>32.) Plant.position+=FMath::Max(0.,-Route.start-Lead/Speed*Pace);
            Stopped=0.;
            Visible=true;
        }
        Plant.Tick(Dt,Time,Strength);
        const auto P=Plant.Anchor();
        const auto Contact=Pavement::Mesh().Find(P,Plant.route.main);
        if(!Contact) { End(); return; }
        const auto Normal=FVector(-Contact.surface->grade.x,-Contact.surface->grade.y,1.).GetSafeNormal();
        const FVector Foot(P.x,P.y,Contact.height);
        const FVector Centre=Foot+Normal*(Plant.Reach()+Plant.hop);
        const FVector Travel(Plant.route.direction.x,Plant.route.direction.y,0);
        const FQuat Tilt=FRotationMatrix::MakeFromZX(Normal,Travel).ToQuat();
        const FQuat Spin(FVector::RightVector,Plant.angle);
        Bush->SetWorldTransform(FTransform(Tilt*Spin,Centre*100.,FVector(Plant.scale)));
        if(!Bush->IsVisible()) Bush->SetVisibility(true);
        if(!Plant.rolling) Stopped+=Dt;
        // A passing car catches the dry plant in its bow wave. Limit
        // vertical impulses; this lightweight dressing never steers a car.
        if(Plant.rolling)
        {
            const auto Kick=[&](const RivWay::Car& Vehicle)
            {
                const double V=std::abs(Vehicle.speed);
                if(V<5. || (Point{Vehicle.x,Vehicle.y}-P).length()>2.3) return;
                if(FMath::Abs(Pavement::Height({Vehicle.x,Vehicle.y},Vehicle.mainRoad)-Foot.Z)>1.2) return;
                Plant.lift=FMath::Max(Plant.lift,FMath::Min(3.1,V*.12));
                Plant.speed=FMath::Max(Plant.speed,FMath::Min(8.7,V*.26));
            };
            Kick(Car.State);
            if(Car.Lobby && Car.Lobby->Other()) Kick(*Car.Lobby->Other());
            for(const auto& Bot:Car.Game->Run.bots) if(Bot.active) Kick(Bot.body);
        }
        if(FVector::DistSquared(Centre,Eye)>225.*225. ||
           (Stopped>.57 && FVector::DotProduct(Centre-Eye,Forward)<-4.))
        {
            End();
            Next=R.FRandRange(9.7f,23.5f);
        }
    }
};
}

struct FRivWindScene
{
    RivFlight::FBatch Batch;
    RivFlight::FCanopy Grove;
    RivFlight::FFlock Flock;
    RivFlight::FDriftingBrush Brush;
    FRandomStream Seeds{79769},Wings{79773},Dry{79789};
    FVector LastEye{};
    int Photo=-2;
    double Clock=0.;
    bool Live=false;

    explicit FRivWindScene(ARivPad& Pad)
    {
        auto* Shader=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/World/Surfaces/M_WindLife"));
        Batch.Init(&Pad,Shader);
        Brush.Init(Pad);
        ensureAlwaysMsgf(Batch.Mesh && Brush.Bush,TEXT("RivWay wind assets missing"));
    }
    void Reset()
    {
        Brush.End();
        Grove.Reset();
        Flock.Birds.Reset();
        Flock.Next=Wings.FRandRange(7.f,18.f);
        if(Batch.Drawing) Batch.Upload();
        Live=false;
    }
    void Snapshot(RivWay::IslandMotion& Out) const
    {
        Out={};
        Out.sample=Clock;
        for(int I=0;I<Flock.Birds.Num() && I<int(Out.flock.size());++I)
        {
            const auto& B=Flock.Birds[I];
            Out.flock[I]={float(B.Origin.X),float(B.Origin.Y),float(B.Origin.Z),
                float(std::atan2(B.Heading.Y,B.Heading.X)),float(B.Offset),float(B.Scale),
                float(B.Age),float(B.Life),float(B.Climb),int32(B.Kind)};
        }
        if(!Brush.Visible || !Brush.Bush) return;
        const auto Pose=Brush.Bush->GetComponentTransform();
        const auto Site=Pose.GetLocation()*.01;
        const auto Spin=Pose.Rotator();
        Out.x=float(Site.X); Out.y=float(Site.Y); Out.z=float(Site.Z);
        Out.pitch=float(Spin.Pitch); Out.yaw=float(Spin.Yaw); Out.roll=float(Spin.Roll);
        Out.scale=float(Pose.GetScale3D().X);
    }
    void Replay(const RivWay::IslandMotion& In,const FVector& Eye,const FVector& Forward,double Dt)
    {
        Flock.Birds.Reset();
        Flock.Next=30.;
        for(const auto& Path:In.flock)
        {
            if(!Path.life) continue;
            auto& B=Flock.Birds.AddDefaulted_GetRef();
            B.Kind=RivWay::Breeze::Bird(Path.species);
            B.Origin=FVector(Path.x,Path.y,Path.z);
            B.Heading=FVector(std::cos(Path.heading),std::sin(Path.heading),0.);
            B.Offset=Path.offset; B.Scale=Path.scale; B.Life=Path.life;
            B.Age=FMath::Max(0.,Path.age+FMath::Clamp(Clock-In.sample,-.16,.15));
            B.Climb=B.Clearance=Path.climb; B.Probe=.2;
        }
        Flock.Update(Batch,Eye,Forward,0.,0.,Wings,-1);
        if(!Brush.Bush || !In.scale) { Brush.End(); return; }
        const FVector Site=FVector(In.x,In.y,In.z)*100.;
        const FQuat Spin=FRotator(In.pitch,In.yaw,In.roll).Quaternion();
        auto Target=FTransform(Spin,Site,FVector(In.scale));
        if(Brush.Visible && FVector::DistSquared(Site,Brush.Bush->GetComponentLocation())<100.*100.)
            Target.Blend(Brush.Bush->GetComponentTransform(),FTransform(Spin,Site,FVector(In.scale)),1.-std::exp(-42.*Dt));
        Brush.Bush->SetWorldTransform(Target);
        Brush.Bush->SetVisibility(true);
        Brush.Visible=true;
    }
};

void ARivPad::AnimateAir(const APadCar& Car,const APlayerController& Controller,double Dt,int Quality)
{
    if(!Car.Game || !Controller.PlayerCameraManager) return;
    const auto& Game=*Car.Game;
    if(Game.InGarage())
    {
        if(Air && Air->Live) Air->Reset();
        if(Car.Lobby && Car.Lobby->Hosting()) Car.Lobby->Wind()={};
        return;
    }
    if(!Air) Air=MakeShared<FRivWindScene>(*this);
    auto& W=*Air;
    const bool Survey=!Game.Gallery.IsEmpty();
    const int Photo=Survey ? Game.WindPlate : -1;
    const FVector Eye=(Survey ? Game.ShotEye : Controller.PlayerCameraManager->GetCameraLocation())*.01;
    const FVector Forward=Survey ? (Game.ShotTarget-Game.ShotEye).GetSafeNormal() :
        Controller.PlayerCameraManager->GetCameraRotation().Vector();
    if(!W.Live || Photo!=W.Photo || FVector::DistSquared(W.LastEye,Eye)>96.*96.)
    {
        W.Reset();
        W.Photo=Photo;
        W.Live=true;
        if(Photo>=0)
        {
            W.Wings.Reset();
            W.Seeds.Reset();
            W.Dry.Reset();
            W.Clock=0.;
            W.Flock.Next=W.Brush.Next=0.;
        }
    }
    W.LastEye=Eye;
    if(Game.bWorldPaused) Dt=0.;
    else Dt=Game.bDemo ? 1./60. : FMath::Clamp(Dt,0.,.133);
    const bool Shared=Car.Lobby && Car.Lobby->Other() && !Survey;
    if(Shared) W.Clock=WindTime;
    else W.Clock+=Dt;
    W.Grove.Bind(*this,Quality);
    W.Grove.Update(Car,W.Batch,Eye,Forward,W.Clock,Dt,WindScale*AirFlow,W.Seeds,Shared);
    if(Shared && Car.Lobby->Visiting()) W.Replay(Car.Lobby->Wind(),Eye,Forward,Dt);
    else
    {
        W.Brush.Update(Car,Eye,Forward,W.Clock,Dt,WindScale*AirFlow,W.Dry,Photo);
        W.Flock.Update(W.Batch,Eye,Forward,FMath::Abs(Car.State.speed),Dt,W.Wings,Photo);
        if(Shared) W.Snapshot(Car.Lobby->Wind());
    }
    if(Photo==8 && W.Brush.Visible) Car.Game->WindFocus=W.Brush.Bush->GetComponentLocation();
    else if(Photo>=4 && Photo<=7 && !W.Flock.Birds.IsEmpty()) Car.Game->WindFocus=W.Flock.LeadPosition;
    if(Photo>=0 && Game.WindSample)
    {
        int Leaves=0,Needles=0,Petals=0;
        for(const auto& Item:W.Grove.Fragments)
        {
            using RivWay::Breeze::Shed;
            Leaves+=Item.Kind==Shed::Broad || Item.Kind==Shed::Maple;
            Needles+=Item.Kind==Shed::Needle || Item.Kind==Shed::Wing;
            Petals+=Item.Kind==Shed::Petal;
        }
        UE_LOG(LogTemp,Display,TEXT("RivWay airborne %d level=%d sources=%d/%d live=%d leaves=%d needles=%d petals=%d brush=%d birds=%d quads=%d"),
            Photo,Quality,W.Grove.Trees.Num(),W.Grove.Plants.Num(),W.Grove.Fragments.Num(),Leaves,Needles,Petals,
            int(W.Brush.Visible),W.Flock.Birds.Num(),W.Batch.Used/4);
    }
    if(Game.WorldLight<.999f)
    {
        const double Light=.13+.87*Game.WorldLight;
        for(int I=0;I<W.Batch.Used;++I)
            W.Batch.Tint[I]=RivFlight::Gradation(W.Batch.Tint[I],Light);
    }
    W.Batch.Upload();
}
