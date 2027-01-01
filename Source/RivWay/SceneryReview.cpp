#include "RoadGame.h"
#include "RoadAudio.h"
#include "VehicleContact.h"
#include "PadGameMode.h"
#include "Scenery.h"
#include "Waterline.h"
#include "RivFrameMeter.h"
#include "ScenarioBot.h"
#include "RivText.h"
#include "RivSurfaceTile.h"
#include "CrownReview.h"
#include "ContactReplay.h"
#include "IslandSurvey.h"
#include "FleetView.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#if WITH_EDITOR
#include "AssetCompilingManager.h"
#endif
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"

// Fixed views of actual gameplay geometry for art regression checks. As with
// Showcase, this mode never loads a driver's save or opens a Steam session.
void FRivGame::InspectScenery(APadCar& Car)
{
    using namespace RivWay;
#if WITH_EDITOR
    // Imported shaders may still be compiling in an uncooked review.
    // Wait only in this offscreen gallery, before starting its frame clock.
    if(ReplayFrame==0) FAssetCompilingManager::Get().FinishAllCompilation();
#endif
    int Hold=48;
    FParse::Value(FCommandLine::Get(),TEXT("RivWayGalleryHold="),Hold);
    Hold=FMath::Clamp(Hold,18,FParse::Param(FCommandLine::Get(),TEXT("RivWayMeter")) ? 12000 : 120);
    int First=0,LimitViews=0;
    FParse::Value(FCommandLine::Get(),TEXT("RivWayFirstView="),First);
    FParse::Value(FCommandLine::Get(),TEXT("RivWayViewCount="),LimitViews);
    // A contact sheet can compare several regions without rebuilding the
    // world and streaming the full island again. Individual spans can use
    // e.g. -RivWayGallery=RoadViews+Plots+Wayside@20x6.
    FString Reel,Following,Selection;
    if(!Gallery.Split(TEXT("+"),&Reel,&Following)) Reel=Gallery;
    if(Reel.Contains(TEXT("@")))
    {
        const FString SegmentSpec=Reel;
        FString Start,Length;
        SegmentSpec.Split(TEXT("@"),&Reel,&Selection);
        if(Selection.Split(TEXT("x"),&Start,&Length))
        {
            First=FCString::Atoi(*Start);
            LimitViews=FCString::Atoi(*Length);
        }
    }
    // Keep the wheel inspection frame available even in a short contact sheet.
    if(Reel==TEXT("WheelAudit")) Hold=FMath::Max(Hold,30);
    const int ReviewOffset=FMath::Clamp(First,0,4095);
    const int Step=ReviewOffset+ReplayFrame/Hold,Frame=ReplayFrame%Hold;
    FString Label;
    bInspectDepth=false;
    WindSample=false;
    bWeatherSample=bWeatherReview && Frame==Hold-6;
    WindPlate=-1;
    auto End=[&] {
        if(ReplaysRace() && Audio) { Audio->Stop(); Audio.Reset(); }
        UE_LOG(LogTemp,Display,TEXT("RivWay gallery %s PASS | views=%d"),*Reel,Step-ReviewOffset);
        if(Following.IsEmpty()) FPlatformMisc::RequestExit(false);
        else
        {
            if(Reel==TEXT("Climate") || Reel==TEXT("BodyReview") || Reel==TEXT("BurnReview") ||
               Reel==TEXT("BurnClip") || Reel==TEXT("FlexReview") || Reel==TEXT("FlexClip")) RestoreReviewWeather();
            Gallery=Following;
            ReplayFrame=0;
        }
    };
    if(LimitViews>0 && Step-ReviewOffset>=LimitViews) { End(); return; }
    auto View=[&](Point Anchor,Point Forward,bool Main,FVector Eye,FVector Aim,double Angle)
    {
        auto World=[&](FVector V)
        {
            const Point P=Anchor+Forward*V.X+Forward.normal()*V.Y;
            return FVector(P.x,P.y,Surface(P,Main)+V.Z)*100;
        };
        ShotEye=World(Eye);
        ShotTarget=World(Aim);
        ShotFov=Angle;
    };
    if(Reel==TEXT("WindowFilm"))
    {
        // Fixed exposure and position across the same three tint settings
        // as the player's menu. Only the gallery profile is modified.
        constexpr int Films[]={0,60,100};
        if(Step>=int(2*std::size(Films))) { End(); return; }
        Choice=9;
        Page=ERivPage::Cars;
        Run.profile.ChangeCareer(false);
        Run.profile.cars[Choice].paint=Fleet[Choice].paint;
        Run.profile.settings.tint=Films[Step%3];
        const FVector Origin(0,0,150000);
        ShotEye=Origin+(Step<3 ? FVector(76,-342,142) : FVector(372,-92,185));
        ShotTarget=Origin+FVector(7,0,86);
        ShotFov=37.;
        Label=FString::Printf(TEXT("Revuelto%s%d"),Step<3 ? TEXT("Side") : TEXT("Screen"),Run.profile.settings.tint);
    }
    else if(Reel==TEXT("RouteSigns") || Reel==TEXT("RaceContact"))
    {
        // Rewind the normal driving bot, including opponents, from the
        // starting grid. Never force a gate count or a finish result.
        struct FPass { const TCHAR* Name; int Pilot; int Tick; bool Stopped=false; };
        const FPass Shots[]={
            {TEXT("GateRush"),1,834}, {TEXT("LastRush"),76,8346},
            {TEXT("GateFar"),1,1584}, {TEXT("FastBend"),24,942},
            {TEXT("GateHold"),1,834,true}, {TEXT("LastHold"),76,8346,true},
            {TEXT("LinePassed"),1,ContactReplay::CleanFinish}, {TEXT("GateClose"),1,2052},
            {TEXT("StartBoard"),-1,0}, {TEXT("RepairTag"),-2,0}, {TEXT("HomeTag"),-3,0},
            {TEXT("DepthHide"),1,834,true}, {TEXT("DepthEdge"),1,834,true}, {TEXT("DepthOpen"),1,834,true}
        };
        // Same driving line as LinePassed, with an oncoming traffic fixture.
        const FPass Contacts[]={
            {TEXT("OncomingHit"),1,ContactReplay::BodyShot}, {TEXT("AfterContact"),1,ContactReplay::RecoveryFinish},
            {TEXT("WallHit"),1,ContactReplay::WallShot}, {TEXT("Rejoined"),1,ContactReplay::Rejoin}
        };
        const bool ContactRun=Reel==TEXT("RaceContact");
        if(Step>=int(ContactRun ? std::size(Contacts) : std::size(Shots))) { ReviewDriver.Reset(); End(); return; }
        const auto& Sample=ContactRun ? Contacts[Step] : Shots[Step];
        Label=Sample.Name;
        if(Frame==0)
        {
            Launch(Car,0);
            if(Sample.Pilot>=0)
            {
                ReviewDriver=MakeShared<ScenarioBot>(Sample.Pilot);
                ReviewDriver->frequency=60;
                // The extended first race now ends on a slow bend. Use the
                // straight finish of the time trial for both 300+ km/h samples.
                if(Sample.Pilot==76)
                {
                    auto& TrialBot=*ReviewDriver;
                    auto& TrialProfile=TrialBot.game.profile;
                    TrialProfile.selected=FirstCar(false)+8;
                    TrialProfile.Current().owned=true;
                    TrialProfile.Current().levels.fill(5);
                    TrialBot.game.Begin(TrialBot.game.event,TrialBot.player);
                }
            }
            else
            {
                ReviewDriver.Reset();
                Run.bots={};
            }
        }
        const int Offset=Frame-(Hold-6);
        if(ReviewDriver)
        {
            auto& PilotBot=*ReviewDriver;
            const int SampleFrame=FMath::Max(0,Sample.Tick+(Sample.Stopped ? 0 : Offset));
            const auto PassingMode=ContactRun ? ScenarioBot::Passing::ContactReview : Sample.Pilot==1 ?
                ScenarioBot::Passing::HoldClearLane : ScenarioBot::Passing::Wide;
            while(PilotBot.frame<SampleFrame && !PilotBot.done)
            {
                if(ContactRun || Label==TEXT("LinePassed")) ContactReplay::Drive(PilotBot,ContactRun);
                else PilotBot.Drive(PassingMode);
            }
            if(PilotBot.error)
            {
                UE_LOG(LogTemp,Error,TEXT("RivWay gallery FAIL | PilotBot %s"),ANSI_TO_TCHAR(PilotBot.error));
                FPlatformMisc::RequestExit(false);
                return;
            }
            const auto GallerySettings=Run.profile.settings;
            Run=PilotBot.game;
            Run.profile.settings=GallerySettings;
            Car.State=PilotBot.player;
            if(Sample.Stopped)
            {
                // A frozen replay can still have nitrous held on its last tick.
                // A parked car must not light up the depth test with exhaust.
                Car.State.speed=0;
                Run.boosting=false;
            }
            if(!Offset)
            {
                UE_LOG(LogTemp,Display,TEXT("RivWay sign run %s step=%d race=%d passed=%d gates=%d kmh=%.2f phase=%d crashes=%d"),
                    *Label,PilotBot.frame,Run.event,Run.cleared,Run.Mission().gates,Car.State.speed*3.6,
                    int(Run.phase),PilotBot.crashes);
                const bool Finish=Label==TEXT("LinePassed") || Label==TEXT("AfterContact");
                const bool InCrash=Label==TEXT("OncomingHit") || Label==TEXT("WallHit");
                const bool Complete=PilotBot.done && Run.phase==Phase::Results &&
                    Run.Mission().gates>0 && Run.cleared==Run.Mission().gates && !Run.result.busted;
                if((Finish && (!Complete || PilotBot.frame!=Sample.Tick)) ||
                   (ContactRun && !Finish && (Run.crash.Active()!=InCrash ||
                       Run.phase!=Phase::Running || PilotBot.frame!=Sample.Tick)) ||
                   ((Finish || ContactRun) && PilotBot.crashes!=int(ContactRun)))
                {
                    UE_LOG(LogTemp,Error,TEXT("RivWay gallery FAIL | unexpected race state at %s"),*Label);
                    FPlatformMisc::RequestExit(false);
                    return;
                }
                if(ContactRun)
                    UE_LOG(LogTemp,Display,TEXT("RivWay race contact %s %s"),*Label,*Visuals->TrailSummary());
            }
        }
        else
        {
            // Also approach an event and each kind of roadside facility.
            const auto& Stops=Roadside(false);
            const auto Site=Sample.Pilot==-1 ? StartLine(1) :
                Sample.Pilot==-2 ? Stops[GarageCount].lane : Stops[0].lane;
            auto DriverLane=Site.Ahead(-65.+Offset*.86);
            DriverLane.Place(Car.State,2.2);
            Car.State.speed=51.6;
            Run.clock=3.+Frame/60.;
        }
        int32 Language=0;
        FParse::Value(FCommandLine::Get(),TEXT("RivWaySignLanguage="),Language);
        Run.profile.settings.language=FMath::Clamp(Language,0,2);
        RivText::Use(Run.profile.settings.language);
        Page=ERivPage::Road;
        if(Step>=11)
        {
            // The exact same parked checkpoint is viewed through the rear
            // bumper of the race car, across its edge and beside the car.
            // The vehicle is real visible geometry, not a collision trace.
            bInspectDepth=true;
            const auto Lane=Run.route.At(Run.route.Gate(Run.cleared+1));
            const auto Gate=Lane.Centre();
            const auto Axis=Car.State.Direction();
            const double Side=Step==11 ? 0. : Step==12 ? 1.00 : 2.9;
            const Point At{Car.State.x,Car.State.y};
            const auto Behind=At-Axis*4.+Axis.normal()*Side;
            ShotEye=FVector(Behind.x,Behind.y,Surface(Behind,Car.State.mainRoad)+.39)*100.;
            ShotTarget=FVector(Gate.x,Gate.y,Surface(Gate,Lane.Road().main())+7.95)*100.;
            ShotFov=70.;
        }
    }
    else if(Reel==TEXT("Cars") || Reel==TEXT("Details"))
    {
        const FVector Origin(0,0,150000);
        Page=ERivPage::Cars;
        if(Reel==TEXT("Cars"))
        {
            if(Step>=CarCount*2) { End(); return; }
            const bool Rear=Step%2!=0;
            Choice=Step/2;
            Run.profile.ChangeCareer(RivWay::InGarage(true,Choice));
            const double Zoom=FMath::Max(1.,HalfLengthCm[Choice]/232.);
            // A rear camera outside the deployed pod can look through the
            // near corner of its rear bulkhead on wide cars.
            const auto Back=Run.profile.police ? FVector(-387,-624,177) : FVector(-571,-462,177);
            ShotEye=Origin+Zoom*(Rear ? Back : FVector(582,-477,191));
            ShotTarget=Origin+FVector(0,0,62);
            ShotFov=44.;
            Label=FString(ANSI_TO_TCHAR(Fleet[Choice].mesh))+(Rear ? TEXT("Rear") : TEXT("Nose"));
        }
        else
        {
            struct Detail { const TCHAR* Name; int Id; FVector Eye,Aim; double Angle; bool Police=false; };
            const Detail Shots[]={
                {TEXT("Cluster"),0,{-18,-26,100},{59,-21,63},85},
                {TEXT("Cockpit"),4,{133,-59,187},{24,0,64},67},
                {TEXT("Wheel"),1,{163,-169,52},{135,-77,35},56},
                {TEXT("Airfoil"),2,{-383,-173,211},{-155,1,83},63},
                {TEXT("RoofScoop"),7,{-329,-203,242},{-64,-8,86},52},
                {TEXT("Engine"),4,{-168,7,219},{-114,0,79},67},
                {TEXT("Roadster"),5,{-304,225,196},{-46,4,71},57},
                {TEXT("Patrol"),1,{481,-413,145},{0,2,67},52,true},
                {TEXT("Interceptor"),6,{334,-556,162},{0,0,66},52,true},
                {TEXT("LightBar"),0,{-244,-296,249},{-4,0,107},51,true},
                {TEXT("Emergency"),4,{345,-416,168},{0,-1,63},58,true}
            };
            if(Step>=int(std::size(Shots))) { End(); return; }
            const auto& D=Shots[Step];
            Choice=FirstCar(D.Police)+D.Id;
            Label=D.Name;
            ShotEye=Origin+D.Eye;
            ShotTarget=Origin+D.Aim;
            ShotFov=D.Angle;
            Run.profile.ChangeCareer(D.Police);
        }
        Run.profile.cars[Choice].paint=Fleet[Choice].paint;
    }
    else if(Reel==TEXT("Garage"))
    {
        struct Bay { const TCHAR* Name; int Model; FVector Eye,Target; double Fov; bool Cop=false; };
        const Bay Shots[]={
            {TEXT("Studio"),0,{611,-429,142},{0,0,68},43},
            {TEXT("Sunset"),9,{598,-479,124},{0,0,61},43},
            {TEXT("Carrera"),7,{629,-409,137},{0,0,63},46},
            {TEXT("Detail"),3,{-424,-398,115},{0,0,62},51},
            {TEXT("Trooper"),1,{521,-511,162},{0,0,57},45,true},
            {TEXT("Deployment"),0,{436,-470,182},{-96,72,108},69,true},
            {TEXT("Dispatch"),3,{46,-109,185},{-102,245,152},67,true},
            {TEXT("MobileDoors"),8,{-119,-166,159},{-437,-29,124},77,true},
            {TEXT("MobileSide"),6,{-117,-912,156},{-58,14,56},39,true},
            {TEXT("MobileRear"),9,{-381,-480,152},{0,2,67},52,true},
            {TEXT("WetFloor"),4,{25,-495,41},{-28,0,42},64},
            {TEXT("Gantry"),5,{834,-815,304},{-34,191,172},86},
            {TEXT("Tools"),6,{-594,-468,141},{-987,103,172},78}
        };
        if(Step>=int(std::size(Shots))) { End(); return; }
        const auto& D=Shots[Step];
        Page=ERivPage::Cars;
        Choice=FirstCar(D.Cop)+D.Model;
        Run.profile.ChangeCareer(D.Cop);
        Run.profile.cars[Choice].paint=Fleet[Choice].paint;
        Label=D.Name;
        ShotEye=FVector(0,0,150000)+D.Eye;
        ShotTarget=FVector(0,0,150000)+D.Target;
        ShotFov=D.Fov;
    }
    else if(Reel==TEXT("Tarmac"))
    {
        using E=RoadPaint::Detail;
        using K=RoadPaint::Lines;
        struct Shot { const TCHAR* Name; E Detail; K Kind; Point Find; FVector Eye,Aim; double Angle; };
        const Shot Angles[]={
            {TEXT("FreshPaint"),E::None,K::Express,{851,550},{-1.8,.4,1.26},{1,0,.09},56},
            {TEXT("RiverAsphalt"),E::None,K::Express,{582,383},{-16,4,2.18},{20,3,1.97},72},
            {TEXT("MountainLane"),E::None,K::Local,{464,222},{-7,2.5,1.75},{27,1,1.23},70},
            {TEXT("RumbleStrip"),E::None,K::Express,{1044,434},{-1.1,10.03,1.05},{.51,10.72,0},60},
            {TEXT("TransitLane"),E::None,K::OneWay,{1080,214},{-14,-2.6,1.41},{24,-3,2.6},67},
            {TEXT("BridgeSeam"),E::Joint,K::Local,{412,191},{-1.7,3,1.2},{.65,2.2,.033},53},
            {TEXT("DeckLines"),E::Joint,K::Shared,{1088,196},{-44,6,8.4},{15,3,0.},76},
            {TEXT("Crosswalk"),E::Walk,K::Local,{730,707},{-8,4,6.6},{0,0,0.},76},
            {TEXT("StopBar"),E::Stop,K::Local,{611,403},{-12,2.7,3.96},{3,2.3,0.},71},
            {TEXT("GiveWay"),E::Yield,K::Local,{818,421},{-11,2.6,4.81},{0,1.97,.3},57},
            {TEXT("SplitArrow"),E::Station,K::None,{325,754},{-88,-6,5.1},{-38,-1,1.1},49},
            {TEXT("ServicePaint"),E::Station,K::None,{442,833},{-43,-15,17},{-2,-1,0},59},
            {TEXT("DoorApron"),E::Lot,K::None,{330,187},{-6,-9,6.3},{0,-1,0},67}
        };
        if(Step>=int(std::size(Angles))) { End(); return; }
        if(!Frame) { Launch(Car,0); Run.bots={}; }
        const auto& D=Angles[Step];
        const auto Target=MapPosition(D.Find.x,D.Find.y);
        const auto& Marks=RoadPaint::Survey();
        double Best=1.e9;
        for(size_t I=0;I<Marks.size();++I)
        {
            const auto& M=Marks[I];
            if(M.detail!=D.Detail || (D.Kind!=K::None && M.pattern!=D.Kind)) continue;
            const auto& S=Roads()[I];
            Point P=M.origin,Forward=M.axis;
            if(M.detail==E::None || M.detail==E::Joint)
            {
                if(M.flags&RoadPaint::NoCentre) continue;
                if(M.detail==E::Joint && (M.span>0 || M.span+S.length<0.)) continue;
                P=M.detail==E::Joint ? S.a-S.dir*M.span : (S.a+S.b)*.5;
                if(S.sharedDeck()) P.y=CityHub.y;
                Forward=S.dir;
            }
            const double Cost=(P-Target).length();
            if(Cost<Best)
            {
                Best=Cost;
                Label=D.Name;
                View(P,Forward,S.main(),D.Eye,D.Aim,D.Angle);
            }
        }
        if(Label.IsEmpty()) { UE_LOG(LogTemp,Error,TEXT("RivWay gallery FAIL | paint %s"),D.Name); End(); return; }
    }
    else if(Reel==TEXT("Margins"))
    {
        using Facet=Margin::Kind;
        struct EdgeView { const TCHAR* Name; Facet Kind; Point Map; FVector Eye,Look; double Lens; };
        const EdgeView Angles[]={
            {TEXT("RidgeRoad"),Facet::Cliff,{314,458},{-23,-4,2.5},{13,-2,4.8},71},
            {TEXT("RockShelf"),Facet::Cliff,{346,315},{-16,-9,3.8},{7,3,4.9},63},
            {TEXT("CanyonBend"),Facet::Cliff,{654,380},{-26,-5,2.3},{18,1,6.2},70},
            {TEXT("SteepPass"),Facet::Cliff,{431,344},{-9,-14,8.45},{16,1,6.},69},
            {TEXT("Gorge"),Facet::Cliff,{228,277},{-32,-5,2.1},{9,-4,3.3},61},
            {TEXT("Cutting"),Facet::Cliff,{803,313},{-5,-12,2.01},{-2,1,3.7},74},
            {TEXT("RiseRoad"),Facet::Slope,{827,565},{-17,-5,2.01},{18,-3,3.02},67},
            {TEXT("DryBank"),Facet::Slope,{1240,330},{-19,-4.82,1.77},{11,-2,3.3},65},
            {TEXT("Dirt"),Facet::Slope,{1365,652},{-5,-5,1.39},{4,1.2,1.35},69},
            {TEXT("OpenRoad"),Facet::Slope,{564,662},{-17,-11,2.19},{45,-8,2.32},72},
            {TEXT("Heather"),Facet::Brush,{730,509},{-12,-4,1.8},{12,-1,2.},67},
            {TEXT("Brush"),Facet::Brush,{353,677},{-6,-7,1.49},{3,1.5,1.4},58},
            {TEXT("Promenade"),Facet::Walk,{755,725},{-9,-4,2.1},{13,1,2.5},67},
            {TEXT("VillageEdge"),Facet::Walk,{889,655},{-5,-8,2.16},{9,2,1.6},58},
            {TEXT("Walkway"),Facet::Walk,{278,530},{-5,-3,1.06},{1,1.55,1.42},66},
            {TEXT("FarmFence"),Facet::Timber,{1302,796},{-16,-4,2.41},{21,-1,2.12},73},
            {TEXT("Paddock"),Facet::Timber,{638,699},{-7,-5,1.5},{8,1,1.4},57},
            {TEXT("DryStone"),Facet::Stone,{376,478},{-6,-4,1.31},{9,-.4,1.73},68},
            {TEXT("LimeStone"),Facet::Stone,{1201,648},{-2,-3,1.14},{2,0.,.73},68},
            {TEXT("Guard"),Facet::Steel,{323,376},{-8,-5,1.53},{5,-.8,1.49},62},
            {TEXT("GuardNear"),Facet::Steel,{442,737},{-3,-2.22,.85},{0,0.,.78},54},
            {TEXT("BridgeEdge"),Facet::Parapet,{381,191},{-21,-4.9,2.51},{31,.06,3.3},69},
            {TEXT("BeachDrive"),Facet::Coast,{113,211},{-17,-6,1.74},{18,-3,1.8},72},
            {TEXT("CoastEdge"),Facet::Coast,{968,825},{-4,-6,1.36},{4,1.,1.33},56},
            {TEXT("Tubing"),Facet::Bore,{1200,859},{-10,-4,1.5},{7,0.,2.43},65}
        };
        if(Step>=int(std::size(Angles))) { End(); return; }
        if(!Frame) { Launch(Car,0); Run.bots={}; }
        const auto& D=Angles[Step];
        const auto Target=MapPosition(D.Map.x,D.Map.y);
        const Segment* Best=nullptr;
        int Side=1;
        double Range=1.e9;
        const auto& Segments=Roads();
        for(int I=4;I+4<int(Segments.size());++I) for(int Sign:{-1,1})
        {
            const auto& S=Segments[I];
            if(EdgeOf(S,Sign).kind!=D.Kind) continue;
            const auto Pos=(S.a+S.b)*.5;
            const double Distance=(Pos-Target).length();
            if(Distance>=Range) continue;
            double Cost=Distance;
            for(int J=-4;J<=4;++J)
                if(EdgeOf(Segments[I+J],Sign).kind!=D.Kind) Cost+=170.;
            if(Cost<Range) { Range=Cost; Best=&S; Side=Sign; }
        }
        if(!Best) { UE_LOG(LogTemp,Error,TEXT("RivWay gallery FAIL | verge")); End(); return; }
        const auto P=(MarginEdge(*Best,Side,false)+MarginEdge(*Best,Side,true))*.5;
        Label=D.Name;
        View(P,Best->dir*Side,Best->main(),D.Eye,D.Look,D.Lens);
    }
    else if(Reel==TEXT("Frontages") || Reel==TEXT("GateDetails"))
    {
        const auto& Town=TownPlan::Settlements();
        const auto& Gates=Town.Entrances();
        const bool Details=Reel==TEXT("GateDetails");
        if(Step>=(Details ? 24 : int(Gates.size()))) { End(); return; }
        int GateId=Step;
        if(Details)
        {
            const int Type=int(Prefab::GardenGate)+Step/6;
            const double Goal=(Step%6)/2==0 ? .032 : Step%6<4 ? .209 : 1.;
            double Best=10.;
            int Id=0;
            for(const auto& Lot:Town.Details())
            {
                if(Lot.model!=Prefab::YardLane && Lot.model!=Prefab::Walkway) continue;
                const auto Cost=FMath::Abs(Goal-Lot.grade.length());
                if(int(Gates[Id].model)==Type && Cost<Best) { Best=Cost; GateId=Id; }
                ++Id;
            }
        }
        Label=FString::Printf(TEXT("%s%03d"),Details ? TEXT("Gate") : TEXT("Entry"),Step);
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            const auto& Gate=Gates[GateId];
            const auto& S=Roads()[Gate.link/2];
            const double W=Gate.width;
            const double Hand=(GateId&1) ? -1. : 1.;
            if(Details && Step%2==0)
                View(Gate.lip,Gate.axis,S.main(),{W*.61,-2.4-W,.961},{0.,.11,.822},54.);
            else if(Details)
                View(Gate.lip,Gate.axis,S.main(),{-5.1*Hand,-4.6,7.1},{0.,5.2,.02},70.);
            else View(Gate.lip,Gate.axis,S.main(),{-3.8*Hand,-7.2,3.8},{0.,6.2,1.96},63.);
            UE_LOG(LogTemp,Display,TEXT("RivWay frontage | entry=%d segment=%d"),GateId,Gate.link/2);
        }
    }
    else if(Reel==TEXT("Runouts"))
    {
        // Fixed road-level views on both sides of the island. Look along
        // the tyre track, across its planted edge and through a hairpin.
        constexpr Point Goals[]={{1371,222},{1263,283},{855,148},{751,328},
            {610,663},{1281,718},{1246,552},{1412,586},
            {325,292},{413,381},{265,230},{977,146}};
        if(Step>=int(std::size(Goals))*2) { End(); return; }
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            const auto Goal=Goals[Step/2];
            const auto Target=MapPosition(Goal.x,Goal.y);
            const auto& Spans=Roads();
            const bool Arc=Step>=16;
            int Best=-1,Sign=1;
            double Cost=1.e12;
            for(int I=0;I<int(Spans.size());++I) for(int Side:{-1,1})
            {
                const auto& S=Spans[I];
                const auto W=EdgeOf(S,Side).Run(.5);
                if(Arc ? (!CurvingBeam(I,Side) || Margin::Curvature(S,Side)<.006) : W<8.) continue;
                const auto Centre=(S.a+S.b)*.5;
                const double Error=(Centre-Target).length()-(Arc ? 34000*Margin::Curvature(S,Side) : 32.*W);
                if(Error<Cost) { Best=I; Sign=Side; Cost=Error; }
            }
            if(Best<0) { UE_LOG(LogTemp,Error,TEXT("RivWay gallery FAIL | open verge")); End(); return; }
            const auto& S=Spans[Best];
            const auto Origin=(S.edge(Sign,false)+S.edge(Sign,true))*.5;
            const double W=EdgeOf(S,Sign).Run(.5);
            if(Arc && Step%2) View(Origin,S.dir*Sign,S.main(),{-6.,W-2.26,1.28},{5.,W-.34,.693},62.);
            else if(Step%2) View(Origin,S.dir*Sign,S.main(),{-7.,W*.39,1.107},{16.,W*.83,1.24},70.);
            else View(Origin,S.dir*Sign,S.main(),{-13.6,-4.35,2.54},{12.,W*.691,1.69},74.);
            UE_LOG(LogTemp,Display,TEXT("RivWay open verge | step=%d piece=%d side=%d extra=%.3f m"),Step,Best,Sign,W);
        }
        Label=FString::Printf(TEXT("Runout%02d"),Step);
    }
    else if(Reel==TEXT("Contact"))
    {
        using SideType=Margin::Kind;
        struct Test { const TCHAR* Name; SideType Kind; Point Location; int Model; double Angle; bool Patrol=false; };
        const Test Shots[]={
            {TEXT("BumperBeam"),SideType::Steel,{442,737},0,0},
            {TEXT("BumperWalk"),SideType::Walk,{755,725},8,0},
            {TEXT("BumperWood"),SideType::Timber,{638,699},1,-.33},
            {TEXT("BumperWall"),SideType::Stone,{376,478},4,.12},
            {TEXT("BumperCoast"),SideType::Coast,{968,825},5,0},
            {TEXT("BumperBridge"),SideType::Parapet,{381,191},9,-.42},
            {TEXT("BumperTunnel"),SideType::Bore,{1200,859},3,.02,true},
            {TEXT("BumperRock"),SideType::Cliff,{346,315},2,0},
            {TEXT("BumperBank"),SideType::Slope,{827,565},6,0,true},
            {TEXT("BumperScrub"),SideType::Brush,{730,509},7,0},
            {TEXT("BumperPump"),SideType::Steel,{},0,0},
            {TEXT("BumperDrums"),SideType::Steel,{},1,0},
            {TEXT("BumperApron"),SideType::Steel,{},2,0},
            {TEXT("BumperStation"),SideType::Steel,{},3,0,true},
            {TEXT("BumperT"),SideType::Coast,{},6,0}
        };
        if(Step>=int(std::size(Shots))) { End(); return; }
        const auto& D=Shots[Step];
        Label=D.Name;
        Point P,F;
        bool Upper=false;
        if(Step<10)
        {
            const auto Goal=MapPosition(D.Location.x,D.Location.y);
            double Best=1.e20;
            for(const auto& S:Roads()) for(int Sign:{-1,1})
            {
                if(EdgeOf(S,Sign).kind!=D.Kind || S.length<8. || DrivewayAt(S) || ServiceAt(S)) continue;
                const auto A=MarginEdge(S,Sign,false),B=MarginEdge(S,Sign,true);
                const auto Mid=(A+B)*.5;
                const auto Delta=Mid-Goal;
                if(Delta.dot(Delta)>=Best || Nearest(Mid,S.route).distance<47.) continue;
                Best=Delta.dot(Delta);
                P=Mid;
                F=(B-A)*(Sign/(B-A).length());
                Upper=S.main();
            }
        }
        else if(Step==10 || Step==11)
        {
            const auto& Bay=ServiceBays()[1];
            Upper=Nearest(Bay.origin).main();
            F=Step==10 ? Bay.forward : Bay.forward.normal()*(-1.);
            P=Step==10 ? Bay.Pump()+F.normal()*ServiceBay::IslandFace+F*3.432 : Bay.Fence(-ServiceBay::Divider);
        }
        else if(Step==12 || Step==13)
        {
            const auto& Stop=Roadside(D.Patrol)[0];
            const auto& S=Stop.lane.Road();
            const auto* Lot=DrivewayAt(S);
            if(!Lot) { UE_LOG(LogTemp,Error,TEXT("RivWay missing test driveway")); End(); return; }
            Upper=S.main();
            F=Lot->forward;
            P=Lot->origin+F.normal()*(S.startWidth+Lot->depth);
        }
        else
        {
            const auto& S=Roads()[0];
            P=MarginEdge(S,1,false);
            F=S.dir;
            Upper=S.main();
        }
        if(Frame==0)
        {
            auto& Profile=Run.profile;
            Profile.ChangeCareer(D.Patrol);
            Profile.selected=FirstCar(D.Patrol)+D.Model;
            Profile.Current().owned=true;
            Profile.Current().paint=Fleet[Profile.selected].paint;
            Launch(Car,0);
            Run.bots={};
            const auto Into=F.normal()*std::cos(D.Angle)+F*std::sin(D.Angle);
            const auto Start=P-Into*(Step==10 ? 4.6 : 5.4);
            auto& C=Car.State;
            C={Start.x,Start.y,Into.heading(),16.};
            C.mainRoad=Upper;
            const auto Specs=Profile.Specs();
            for(int I=0;I<60 && !C.contact;++I)
                C.Update(1./120,0,0,false,Specs.tune,false,1.,{D.Model,D.Patrol});
            if(!C.contact)
            {
                UE_LOG(LogTemp,Error,TEXT("RivWay gallery failed to contact %s"),*Label);
                FPlatformMisc::RequestExit(false);
                return;
            }
            const auto Touch=(P-Point{C.x,C.y}).dot(F.normal());
            UE_LOG(LogTemp,Display,TEXT("RivWay solid %s model=%d offset=%.3f"),*Label,D.Model,Touch);
            C.speed=C.steer=C.slip=C.yawRate=C.longitudinalG=0.;
            Car.SyncPose();
        }
        View(P,F,Upper,Step==11 ? FVector(-3.,-4.9,2.41) : FVector(-4.6,-1.17,1.41),
             {0,-.83,.57},Step==11 ? 56 : 57);
    }
    else if(Reel==TEXT("Wind"))
    {
        constexpr int Samples=5;
        const int Station=Step/Samples,Sample=Step%Samples;
        if(Station>=5) { End(); return; }
        if(!Frame && !Sample) { Launch(Car,0); Run.bots={}; }
        const TCHAR* Names[]={TEXT("Shrub"),TEXT("Straw"),TEXT("Trees"),TEXT("Sock"),TEXT("Turbine")};
        Label=FString::Printf(TEXT("Wind_%s_%d"),Names[Station],Sample);
        if(Station<3)
        {
            const Point Maps[]={{327,659},{1171,563},{316,654}};
            const Point Loc=Maps[Station];
            const auto Road=Nearest(MapPosition(Loc.x,Loc.y));
            const double Sign=Station==0 ? 1. : -1.;
            const auto Anchor=Road.centre+Road.dir.normal()*(Road.halfWidth*Sign);
            const FVector Eyes[]={{-1.,1.,.38},{-1.5,.93,.67},{-7.,-6.,1.62}};
            const FVector Look[]={{2.1,2.6,.57},{5.92,2.01,.55},{8.3,16.,8.7}};
            View(Anchor,Road.dir*Sign,Road.main(),Eyes[Station],Look[Station],Station==2 ? 52. : 65.);
        }
        else
        {
            auto Framing=[&](const Placement& P,FVector Eye,FVector Target)
            {
                const FRotator Orientation(0.,P.heading*180./Pi,0.);
                const FVector Origin(P.position.x,P.position.y,P.height);
                ShotEye=(Origin+Orientation.RotateVector(Eye))*100.;
                ShotTarget=(Origin+Orientation.RotateVector(Target))*100.;
                ShotFov=53.;
            };
            if(Station==3)
            {
                for(const auto& P:Street::Components())
                    if(P.model==Prefab::WindCone)
                    {
                        Framing(P,{4.33,7.45,5.77},{2.04,0.,4.94});
                        break;
                    }
            }
            else
            {
                for(const auto& P:TownPlan::Settlements().Lots())
                    if(P.model==Prefab::WindTower)
                    {
                        Framing(P,{54.,-152.,48.},{0.,0.,55.6});
                        break;
                    }
            }
        }
        if(Frame==Hold-6)
            UE_LOG(LogTemp,Display,TEXT("RivWay wind sample %s at %.3f"),*Label,Car.GetWorld()->GetTimeSeconds());
    }
    else if(Reel==TEXT("Street"))
    {
        using enum Prefab;
        struct Detail { Prefab Model; FVector Eye,Look; double Lens; int Skip=0; };
        const Detail Shots[]={
            {GantryEast,{-41,-8,2.35},{0,-12.63,7.2},61},
            {GantryWest,{-23,-10.5,3.85},{0,-13.91,7.1},82},
            {HighLamp,{-32,-5,2.1},{35,0,6},71,6},
            {BendPanel,{-13,-3,1.79},{16,-4,2.03},62,16},
            {CautionSlippery,{-6,-1.21,1.71},{0,0,1.98},43,5},
            {CautionAnimals,{-5,-1.35,1.37},{0,0,1.98},46,6},
            {CautionLeft,{-7,-2.04,1.88},{0,0,1.87},47,27},
            {CautionRockfall,{-6,-1.61,1.93},{0,0,1.72},45,1},
            {SignStop,{-6,-1.61,1.45},{0,0,1.86},43},
            {SignYield,{-12,-3.21,1.86},{9,-1.4,2.08},51,3},
            {Limit80,{-10,-4.2,1.78},{2,-1,1.95},47,27},
            {GuideCape,{-8,-2.73,1.83},{0,-.3,2.4},46},
            {GuideCanyon,{-11,-3.4,2.13},{4,-1.8,2.38},56},
            {GuideLake,{-9,-4.74,1.38},{0,-.04,2.51},53},
            {GuideTown,{-12,-5.53,1.78},{0,-2,1.7},53},
            {BoardPolice,{-8,-2.48,1.758},{2,-1,2.1},48,3},
            {BoardFuel,{-9,-4.13,1.85},{3,-2.62,2.16},53,16},
            {BoardDepot,{-6,-1.2,1.98},{0,0,2.14},43,17},
            {BusShelter,{-6,-8.58,2.514},{0,-.137,1.69},54,3},
            {StreetLamp,{-15,-6.71,1.68},{4,-3.5,4.38},61,19},
            {FootLamp,{-11,-3.26,1.767},{0,-2,2.54},58,9},
            {WindCone,{-10,-3.423,1.939},{1,-.51,3.6},73,3},
            {LinePole,{-16,-8.482,2.92},{34,-3.6,6.46},65,44},
            {LinePole,{-6,-3.27,8.5},{0,0,8.9},56,159},
            {Hotline,{-7,-2.429,2.18},{1,-.16,1.42},47,21},
            {CrashDrum,{-5.46,-3.41,1.47},{.165,-.739,.926},51,11},
            {ConeCluster,{-5,-5.21,2.49},{0,-.33,1.068},48,9}
        };
        if(Step>=int(std::size(Shots))) { End(); return; }
        const auto& D=Shots[Step];
        if(!Frame) { Launch(Car,0); Run.bots={}; }
        int Skip=D.Skip;
        const Placement* Find=nullptr;
        for(const auto& P:Street::Components())
        {
            if(P.model!=D.Model) continue;
            Find=&P;
            if(--Skip<0) break;
        }
        if(!Find)
        {
            UE_LOG(LogTemp,Error,TEXT("RivWay gallery FAIL | missing %hs"),Prefabs[int(D.Model)].name);
            FPlatformMisc::RequestExit(false);
            return;
        }
        const auto& P=*Find;
        const bool Main=P.height-Surface(P.position,false)>.5*DeckRise(P.position);
        Label=FString::Printf(TEXT("Road%02d_%hs"),Step,Prefabs[int(P.model)].name);
        View(P.position,{std::cos(P.heading),std::sin(P.heading)},Main,D.Eye,D.Look,D.Lens);
    }
    else if(Reel==TEXT("Wayside"))
    {
        using enum Prefab;
        struct Detail { Prefab Model; FVector Eye,Look; double Lens; int Index=1; };
        const Detail Shots[]={
            {OverheadLake,{-23,-9,2.3},{0,-4.3,6.51},54},
            {OverheadCanyon,{-44,-7,1.78},{0,-6,5.642},51},
            {OverheadTown,{-14,-7,3.5},{0,-5.9,7.95},54,0},
            {OverheadForest,{16,-9,3.3},{0,-5,6.37},61,3},
            {LodgePoster,{-21,-7,4.63},{0,0,7.786},48},
            {TyrePoster,{-26,3,2.13},{0,0,7.586},51,5},
            {LakePoster,{15,2.88,7.699},{0,0,8.135},59},
            {StaveTank,{-19,-28,4.61},{0,0,8.171},62,2},
            {StaveTank,{-12,-12,13.639},{0,0,12.219},51,7},
            {Pylon,{-37,-56,8.631},{0,0,14.962},62,17},
            {Pylon,{-26,-18,25.067},{0,0,23.346},63,23},
            {SnowMesh,{-6,-7,2.451},{4,0,1.36},62,11},
            {PaddockFence,{-6,-7,2.951},{4,0,.92},61,18},
            {RangeWire,{-4,-3,1.934},{1,0,.91},57,24},
            {OrchardGate,{-6,-6,2.849},{0,0,.93},64},
            {LogDeck,{-9,-6,2.53},{.46,0,1.4},53,5},
            {WorkStrip,{-9,-4,2.44},{1.6,0,.55},65,5},
            {HazardStrip,{-7,-4,2.23},{0,0,.84},53,10},
            {RoadDrum,{-4,-2,2.19},{.59,0,.68},59,14},
            {ArrowTrailer,{-6,-3,1.87},{0,0,1.684},55,9},
            {LightTower,{-7,-8,3.54},{0,0,3.772},74,10},
            {PipeStore,{-11,-5,3.49},{0,0,1.7},52},
            {BeamStore,{9,-6,4.322},{0,0,1.25},61},
            {WorkCabin,{-8,-8,2.846},{0,0,1.734},51,5},
            {MobileCrane,{-25,-34,6.812},{1,0,12.861},69},
            {MobileCrane,{14,-13,3.73},{0,0,2.421},58},
            {MobileCrane,{-4,5.5,5.16},{0,0,4.002},77},
            {MobileCrane,{19,-7,24.61},{9.2,0,24.06},56},
            {MobileCrane,{-41,-28,2.331},{-.39,0,9.118},68,4},
            {WorkCabin,{-17,-17,6.16},{0,0,2.186},56,2},
            {MobileCrane,{8.91,-3.122,3.576},{4.423,-.476,2.581},51},
            {MobileCrane,{3.161,-3.384,4.161},{1.213,-.72,3.637},53}
        };
        if(Step>=int(std::size(Shots))) { End(); return; }
        const auto& D=Shots[Step];
        Label=FString::Printf(TEXT("Wayside%02d_%hs"),Step,Prefabs[int(D.Model)].name);
        if(!Frame)
        {
            if(Step==ReviewOffset) { Launch(Car,0); Run.bots={}; }
            const Placement* Subject=nullptr;
            int Skip=D.Index;
            for(const auto& P:Wayside::Layout().parts)
            {
                if(P.model!=D.Model) continue;
                Subject=&P;
                if(Skip--==0) break;
            }
            if(!Subject)
            {
                UE_LOG(LogTemp,Error,TEXT("RivWay gallery FAIL | missing %hs"),Prefabs[int(D.Model)].name);
                FPlatformMisc::RequestExit(false);
                return;
            }
            auto World=[&](FVector V)
            {
                const auto Axis=Wayside::Head(*Subject);
                const auto Delta=Axis*V.X+Axis.normal()*V.Y;
                const auto PointOnMap=Subject->position+Delta;
                return FVector(PointOnMap.x,PointOnMap.y,Subject->height+Subject->grade.dot(Delta)+V.Z)*100;
            };
            ShotEye=World(D.Eye);
            const Point P{ShotEye.X*.01,ShotEye.Y*.01};
            const auto Road=Nearest(P);
            double Base=Ground(P);
            if(Road.distance<Road.halfWidth+MarginAt(Road,P)+14.)
                Base=FMath::Max(Base,Surface(P,Road.main())+.977);
            ShotEye.Z=FMath::Max(ShotEye.Z,100.*(Base+1.56));
            ShotTarget=World(D.Look);
            ShotFov=D.Lens;
        }
    }
    else if(Reel==TEXT("Structures"))
    {
        using enum Prefab;
        struct Detail { const TCHAR* Name; Prefab Model; Point Near; FVector Eye,Aim; double Lens; };
        const Point Shore=MapPosition(363,191),Water=MapPosition(414,731);
        const Detail Shots[]={
            {TEXT("Shoe"),PierCap,Shore,{2.183,8.46,-3.16},{.37,6.29,-3.32},46.},
            {TEXT("Web"),PierCap,Shore,{-8.512,8.9,-3.9},{-2.673,6.191,-2.182},59.},
            {TEXT("Drain"),DeckEdge,Shore,{2.733,3.421,-2.317},{-.75,.28,-.874},64.},
            {TEXT("PierLift"),PierSteps,Shore,{-4.879,7.145,-4.785},{.685,.137,-1.025},69.},
            {TEXT("Scour"),TideMark,Shore,{-4.376,7.386,1.39},{0,0,1.111},67.},
            {TEXT("WestSeat"),Abutment,MapPosition(334,191),{8.71,13.26,2.32},{-1.112,6.974,-.429},66.},
            {TEXT("Retaining"),SoilWall,MapPosition(499,191),{11.77,9.479,-1.192},{.195,0,-1.931},60.},
            {TEXT("RiverCrossing"),PierCap,Water,{-43.29,41.112,-6.479},{-1.66,0,-6.114},68.},
            {TEXT("Stack"),PierCap,CityHub+Point{65.77,17.21},{38.231,49.46,-19.17},{-21,0,-16.138},76.},
            {TEXT("Truss"),MedianGirder,CityHub,{-8.831,2.201,-12.117},{7.228,0,-1.721},81.},
            {TEXT("EastBend"),DeckEdge,CityHub+Point{242.,-139.},{-31.,42.,-9.118},{11.72,0,1.02},72.},
            {TEXT("HighPier"),PierCap,Overpasses[0],{-32.175,27.317,-5.711},{6.328,0,-3.481},61.}
        };
        if(Step>=int(std::size(Shots))) { End(); return; }
        const auto& D=Shots[Step];
        Label=D.Name;
        if(!Frame)
        {
            Launch(Car,0); Run.bots={};
            double Best=1.e20;
            Structures::Build([&](const Placement& P) {
                if(P.model!=D.Model) return;
                const Point F{std::cos(P.heading),std::sin(P.heading)};
                const auto Pose=[&](FVector V) {
                    const Point Spot=P.position+F*V.X+F.normal()*V.Y;
                    return FVector(Spot.x,Spot.y,P.height+V.Z);
                };
                const auto Eye=Pose(D.Eye);
                const double Quality=(P.position-D.Near).length()+
                    (Eye.Z<Ground({Eye.X,Eye.Y})+.33 ? 700. : 0.)+
                    FMath::Abs(1.-P.sx)*12.+(P.model==PierSteps ? FMath::Abs(Eye.Z-LakeLevel-7.)*8. : 0.);
                if(Quality>=Best) return;
                Best=Quality;
                ShotEye=Eye*100.;
                ShotTarget=Pose(D.Aim)*100.;
                ShotFov=D.Lens;
            });
            if(Best>=1.e19) { UE_LOG(LogTemp,Error,TEXT("RivWay gallery FAIL | %s"),*Label); End(); return; }
        }
    }
    else if(Reel==TEXT("Tunnels"))
    {
        if(Step>=22) { End(); return; }
        if(!Frame)
        {
            Launch(Car,0); Run.bots={};
            bool Found=false;
            auto Pose=[&](const Placement& Part,FVector Eye,FVector Aim,double Lens) {
                auto World=[&](FVector V) {
                    const auto P=Structures::At(Part,V.X,V.Y,V.Z);
                    return FVector(P.p.x,P.p.y,P.z)*100.;
                };
                ShotEye=World(Eye);
                ShotTarget=World(Aim);
                ShotFov=Lens;
                Found=true;
            };
            int Count=0;
            Structures::Build([&](const Placement& P) {
                if(Found) return;
                const bool Mouth=P.model==Prefab::TunnelGate || P.model==Prefab::TunnelGateWide;
                if(Step<12)
                {
                    if(Mouth && Count++==Step) Pose(P,{-38.,1.7,2.2},{0.,0.,6.78},73.);
                }
                else if(Step<17 && P.model==Prefab::TunnelFan)
                {
                    if(Step==12) Pose(P,{-5.934,4.427,6.918},{0.,.293,7.91},62.);
                    else Pose(P,{-3.372,1.829,7.872},{-2.034,1.72,7.856},61.);
                }
                else if(P.model==Prefab::TunnelHelp)
                {
                    if(Step==17) Pose(P,{1.144,-2.669,2.163},{0.,-.116,1.847},59.);
                    if(Step==18) Pose(P,{-2.528,-1.976,2.433},{.27,-.123,3.221},72.);
                }
                else if(Step>=19 && P.model==Prefab::TunnelGate)
                {
                    if(Step==19) Pose(P,{-10.,.84,9.291},{-.97,4.37,7.751},49.);
                    if(Step==20) Pose(P,{-7.181,9.634,4.652},{-.986,12.3,3.943},65.);
                    if(Step==21) Pose(P,{-49.,-24.,17.63},{-1.708,.61,10.186},69.);
                }
            });
            if(!Found) { UE_LOG(LogTemp,Error,TEXT("RivWay gallery tunnels FAIL | %d"),Step); End(); return; }
        }
        Label=FString::Printf(TEXT("BoreDetail%02d"),Step);
    }
    else if(Reel==TEXT("Landmarks"))
    {
        if(!Frame) { Launch(Car,0); Run.bots={}; }
        const auto Tower=Structures::Pylons[0];
        auto LakeShot=[&](const TCHAR* Name,FVector Eye,FVector Aim,double Lens) {
            Label=Name; View(Tower,{1,0},false,Eye,Aim,Lens);
        };
        auto Flyover=[&](const TCHAR* Name,FVector Eye,FVector Aim,double Lens) {
            Label=Name; View(CityHub,{1,0},true,Eye,Aim,Lens);
        };
        switch(Step)
        {
        case 0: LakeShot(TEXT("Sleeve"),{151.15,6.2,2.297},{150.46,8.24,1.299},47); break;
        case 1: LakeShot(TEXT("Toe"),{156.10,11.764,2.32},{150.11,8.28,.36},61); break;
        case 2: LakeShot(TEXT("Reel"),{15.7,22.171,16.55},{.107,12.899,9.91},66); break;
        case 3: LakeShot(TEXT("Crown"),{-16.361,16.571,76.843},{.71,7.191,73.9},64); break;
        case 4: LakeShot(TEXT("Telltale"),{12.712,16.89,-16.273},{5.39,13.73,-15.889},71); break;
        case 5: LakeShot(TEXT("Portal"),{26.171,-3.634,2.39},{1.23,1.488,16.9},72); break;
        case 6: Flyover(TEXT("ArcRoad"),{-151.,12.516,2.711},{-9.7,11.24,11.1},58); break;
        case 7: Flyover(TEXT("ArcSpan"),{-135.,158.014,34.938},{-4.184,6.167,3.331},70); break;
        case 8: Flyover(TEXT("ArcCross"),{21.011,-5.52,5.663},{-26.42,6.316,22.111},72); break;
        case 9: Flyover(TEXT("ArcEdge"),{64.84,33.849,2.74},{65.113,27.894,-.387},66); break;
        case 10: Flyover(TEXT("ArcSeat"),{73.991,37.117,-9.616},{64.615,23.128,-3.828},68); break;
        case 11: Flyover(TEXT("ArcWire"),{-33.962,25.642,2.613},{-32.257,28.031,1.214},76); break;
        case 12: Flyover(TEXT("ArcMast"),{-69.511,24.521,1.925},{-6.122,23.611,3.711},72); break;
        case 13: Flyover(TEXT("ArcHanger"),{75.631,-113.744,71.796},{4.29,19.683,-1.735},63); break;
        default: End(); return;
        }
    }
    else if(Reel==TEXT("Passages"))
    {
        if(!Frame) { Launch(Car,0); Run.bots={}; }
        if(Step<6)
        {
            const auto Base=Structures::Pylons[0];
            switch(Step)
            {
            case 0: Label=TEXT("NorthSpan"); View(Base,{1,0},false,{-215,-334,48},{129,0,11},72); break;
            case 1: Label=TEXT("LakeRoad"); View(Base,{1,0},false,{-97,3.1,2.9},{10,0,12},68); break;
            case 2: Label=TEXT("Stays"); View(Base,{1,0},false,{-10,4,2.1},{10,8,9},76); break;
            case 3: Label=TEXT("Tower"); View(Base,{1,0},false,{-106,-67,-12},{-4,3,18},69); break;
            case 4: Label=TEXT("Pier"); View(Base,{1,0},false,{-178,49,-12},{-231,0,-8},71); break;
            case 5: Label=TEXT("Overpass"); View(CityHub,{0,1},false,{-67,4,2.4},{19,1,5},67); break;
            }
        }
        else if(Step<18)
        {
            const int Bore=(Step-6)/2;
            const auto& Cut=TunnelHills()[Bore];
            const Point Axis=(Cut.exit-Cut.entrance)*(1./(Cut.exit-Cut.entrance).length());
            if(Step%2==0)
            {
                Label=FString::Printf(TEXT("Mouth%d"),Bore+1);
                const auto* Road=Nearest(Cut.entrance+Axis).segment;
                View(Cut.entrance,Road->dir,Road->main(),{-32,2.1,2.38},{11,0,5.06},71);
            }
            else
            {
                Label=FString::Printf(TEXT("Bore%d"),Bore+1);
                const auto RunIn=Nearest(Cut.entrance+Axis*73.);
                View(RunIn.centre,RunIn.dir,RunIn.main(),{-11,3.4,1.9},{31,1.2,4.81},68);
            }
        }
        else { End(); return; }
    }
    else if(Reel==TEXT("Harbour"))
    {
        if(!Frame) { Launch(Car,0); Run.bots={}; }
        using enum Prefab;
        struct AtSea { Prefab Model; bool LakeView; int Index; FVector Eye,Aim; double Fov; const TCHAR* Name; };
        const AtSea Samples[]={
            {FishingPier,true,0,{39,-16,6},{9,1,2.7},65,TEXT("Jetty")},
            {NetShed,true,0,{-9,1.67,3.1},{2,-.45,1.97},69,TEXT("NetShed")},
            {FishingPier,false,0,{22,15,13.4},{13,-1.9,1.31},77,TEXT("SaltWater")},
            {SeaArch,false,1,{-7,-78,13},{0,0,13},63,TEXT("Arch")},
            {SeaStack,false,4,{38,103,27},{-4,0,25},65,TEXT("SeaStack")},
            {Skerry,false,3,{-7,66,8},{0,0,5},58,TEXT("Skerries")},
            {Skiff,false,0,{3.512,1.831,2.666},{-.616,.086,.207},62,TEXT("SkiffDeck")},
            {Skiff,true,0,{-4.081,.831,1.261},{-1.923,.052,.312},56,TEXT("Outboard")},
            {Trawler,true,0,{-11.188,-6.144,6.196},{-3.929,.314,2.42},63,TEXT("Gantry")},
            {Trawler,false,1,{7.421,4.157,4.976},{1.976,0,3.218},68,TEXT("WheelHouse")},
            {Freighter,false,1,{-67.113,33.18,28.662},{-29.781,-.71,8.729},59,TEXT("SeaBridge")},
            {Freighter,false,0,{17.739,31.33,20.66},{4.927,0,9.469},64,TEXT("Holds")},
            {Sloop,true,1,{-9.728,4.121,3.493},{-2.977,.322,1.787},61,TEXT("CockpitSail")},
            {Sloop,false,0,{6.821,1.348,9.363},{.874,0,7.037},63,TEXT("Mast")},
            {Sloop,true,0,{19,19,6},{-1,0,6.78},65,TEXT("LakeSail")},
            {Sloop,false,2,{14,21,5},{.2,0,7},66,TEXT("Cutter")},
            {Trawler,false,3,{19,16,6},{-1,0,2.91},58,TEXT("Trawler")},
            {Skiff,true,0,{4,4,2.3},{0,0,.293},64,TEXT("Rowboat")},
            {Freighter,false,2,{-78,-107,28},{0,0,9},59,TEXT("Freight")},
            {Daymark,false,2,{-5,-26,9},{0,0,6},64,TEXT("Daymark")},
            {ChannelBuoy,false,3,{.8,6,1.8},{0,0,1.03},54,TEXT("Buoy")},
            {FishingPier,false,1,{69,-104,71},{3,9,12},70,TEXT("Point")},
            {FishingPier,true,0,{10.84,0,3.01},{13.82,0,3.437},73,TEXT("NetDoor")},
            {FishingPier,true,0,{3.78,.017,2.934},{1.91,1.764,1.994},58,TEXT("Lifebuoy")},
            {FishingPier,false,3,{7.313,-4.283,2.103},{6.247,-1.878,1.192},61,TEXT("JettySteps")},
            {FishingPier,true,2,{24.743,.626,2.947},{21.641,-1.549,1.816},69,TEXT("Creels")},
            {NetShed,true,1,{4.863,3.841,2.284},{1.53,0,1.751},67,TEXT("FisherNet")},
            {Daymark,false,1,{6.081,-6.432,5.562},{.262,-.411,4.273},61,TEXT("DayPorthole")},
            {Daymark,false,1,{-3.25,-2.05,13.339},{0,0,12.752},47,TEXT("Beacon")},
            {ChannelBuoy,true,0,{2.51,2.72,2.742},{.114,0,1.801},52,TEXT("Spar")},
            {SeaArch,false,1,{4,-27,1.477},{-1,3,6.422},67,TEXT("UnderArch")},
            {SeaArch,false,2,{-23,131,46},{0,0,12},64,TEXT("Cape")}
        };
        if(Step>=int(std::size(Samples))) { End(); return; }
        const auto& D=Samples[Step];
        int N=D.Index;
        const Placement* Actor=nullptr;
        for(const auto& P:Harbour::FleetAtAnchor().models)
        {
            if(P.model!=D.Model || (P.height>0.)!=D.LakeView) continue;
            if(!Actor || N>=0) Actor=&P;
            if(--N<0) break;
        }
        if(!Actor) { UE_LOG(LogTemp,Error,TEXT("RivWay gallery FAIL | no harbour model")); End(); return; }
        auto Pose=[&](FVector V) {
            const Point F{std::cos(Actor->heading),std::sin(Actor->heading)};
            const Point P=Actor->position+F*(Actor->sx*V.X)+F.normal()*(Actor->sy*V.Y);
            return FVector(P.x,P.y,Actor->height+V.Z*Actor->sz)*100.;
        };
        Label=D.Name;
        ShotEye=Pose(D.Eye);
        ShotTarget=Pose(D.Aim);
        ShotFov=D.Fov;
    }
    else if(Reel==TEXT("Weather"))
    {
        if(!Frame) { Launch(Car,0); Run.bots={}; }
        auto SurfaceView=[&](Point Start,double Level,FVector Eye,FVector Aim,double Lens) {
            const FVector Base(Start.x,Start.y,Level);
            ShotEye=(Base+Eye)*100;
            ShotTarget=(Base+Aim)*100;
            ShotFov=Lens;
        };
        const auto Coast=Nearest(MapPosition(751,788),-1,true);
        Point Water=Coast.centre+Coast.dir.normal()*78;
        for(int I=0;I<28 && Ground(Water)>SeaLevel-12.;++I) Water=Water+Coast.dir.normal()*17.;
        const Point Span=MapPosition(421,191);
        const auto RiverBank=MapPosition(414,731);
        switch(Step)
        {
        case 0: Label=TEXT("Causeway"); SurfaceView(Span,LakeLevel,{-114,-83,4.3},{35,3,14},68); break;
        case 1: Label=TEXT("Lagoon"); SurfaceView(Lake,LakeLevel,{0,-LakeRadius/LakeAspect+14,3.8},{130,200,38},66); break;
        case 2: Label=TEXT("Sound"); SurfaceView(Water,SeaLevel,{74,168,17},{-133,-143,46},62); break;
        case 3: Label=TEXT("Tide"); SurfaceView(Water,SeaLevel,{0,0,3.25},{-358,540,36},70); break;
        case 4: Label=TEXT("Upstream"); SurfaceView(RiverBank,RiverLevel(RiverBank),{29,74,6},{-18,-39,12},76); break;
        case 5: Label=TEXT("Shoals"); SurfaceView(Lake,LakeLevel,{-LakeRadius+26,0,3.75},{-LakeRadius-3,7,0},72); break;
        case 6: Label=TEXT("Overlook"); SurfaceView(Span,LakeLevel,{190,57,70},{-285,-565,74},73); break;
        case 7: Label=TEXT("AlpineAir"); {
            const auto Summit=Nearest(PassSummit);
            View(Summit.centre,Summit.dir,false,{3,3,31},{113,-128,49},69);
            break;
        }
        case 8: Label=TEXT("Grove"); View({0,0},{1,0},true,{28,2,2.1},{-50,6,4.53},68); break;
        default: End(); return;
        }
    }
    else if(Reel==TEXT("Climate"))
    {
        namespace W=RivWay::Weather;
        struct Snapshot { const TCHAR* Name; Point At; double Side; int Period,Forecast; double Stamp; };
        static constexpr Snapshot Shots[]={
            {TEXT("ClearValley"),{1171,563}, 1,W::Afternoon,W::Clear,63.},
            {TEXT("Downpour"),{1171,563}, 1,W::Afternoon,W::Showers,134.},
            {TEXT("WetNight"),{1171,563}, 1,W::Night,W::Showers,144.},
            {TEXT("HarvestMoon"),{1171,563}, 1,W::Night,W::Clear,192.},
            {TEXT("Rye"),{1171,563}, 1,W::Morning,W::Windy,59.},
            {TEXT("HillWind"),{311.77,278.28},-1,W::Afternoon,W::Windy,321.},
            {TEXT("PassRain"),{316,654},-1,W::Afternoon,W::Showers,152.},
            {TEXT("VioletPass"),{316,654},-1,W::Night,W::Clear,232.},
            {TEXT("CrossSand"),{1088,196}, 1,W::Afternoon,W::Windy,57.},
            {TEXT("RainShadow"),{1088,196}, 1,W::Afternoon,W::Showers,152.},
            {TEXT("RedDusk"),{1088,196},-1,W::Sundown,W::Windy,49.},
            {TEXT("RainPool"),{1171,563},1,W::Afternoon,W::Showers,175.},
            {TEXT("DryPool"),{1171,563},1,W::Afternoon,W::Clear,175.},
            {TEXT("WestLight"),{1171,563},1,W::Sundown,W::Clear,233.},
            {TEXT("BlueHour"),{1171,563},1,W::Night,W::Clear,328.},
            {TEXT("ColdFront"),{1171,563},1,W::Afternoon,W::Showers,162.},
            {TEXT("AfterRain"),{1171,563},1,W::Afternoon,W::Variable,248.},
            {TEXT("BayRain"),{0,0},1,W::Afternoon,W::Showers,157.},
            {TEXT("InsideBore"),{0,0},1,W::Afternoon,W::Showers,153.},
            {TEXT("CommandSunrise"),{772,756},1,W::Morning,W::Clear,87.},
            {TEXT("Sodium"),{1088,196},1,W::Night,W::Clear,88.},
            {TEXT("LampRain"),{316,654},-1,W::Night,W::Showers,139.},
            {TEXT("Drizzle"),{1171,563},1,W::Afternoon,W::Drizzle,45.},
            {TEXT("StormFront"),{1171,563},1,W::Afternoon,W::Thunderstorm,43.},
            {TEXT("CloudLight"),{1171,563},1,W::Night,W::Thunderstorm,29.},
            {TEXT("DustFront"),{1088,196},1,W::Afternoon,W::Sandstorm,43.},
            {TEXT("Grit"),{1088,196},1,W::Afternoon,W::Sandstorm,39.},
            {TEXT("BlowingSand"),{1088,196},-1,W::Sundown,W::Sandstorm,32.},
            {TEXT("Anvil"),{1171,563},1,W::Afternoon,W::Thunderstorm,57.},
            {TEXT("FastRain"),{1171,563},1,W::Afternoon,W::Thunderstorm,42.},
            {TEXT("FastDust"),{1088,196},1,W::Afternoon,W::Sandstorm,41.},
            {TEXT("NightStorm"),{1171,563},1,W::Night,W::Thunderstorm,44.},
            {TEXT("BoreStorm"),{0,0},1,W::Afternoon,W::Thunderstorm,157.},
            {TEXT("PoolWake"),{1171,563},1,W::Afternoon,W::Showers,139.},
            {TEXT("DryWake"),{1171,563},1,W::Afternoon,W::Clear,139.}
        };
        if(Step>=int(std::size(Shots))) { End(); return; }
        const auto& S=Shots[Step];
        Label=S.Name;
        bWeatherReview=true;
        bWeatherSample=Frame==Hold-6;
        Atmosphere={S.Period,S.Forecast};
        const bool LitCell=Step==24 || Step==28;
        WeatherStamp=S.Stamp+(LitCell ? .18-(Hold-5)/60. : 0.);
        if(Frame==0)
        {
            auto& P=Run.profile;
            P.ChangeCareer(false);
            P.selected=Step<5 ? 4 : Step<8 ? 1 : 0;
            P.Current().owned=true;
            P.Current().paint=Fleet[P.selected].paint;
            Launch(Car,0);
            Run.bots={};
        }
        // ARivPad may read the new camera/weather after the pawn ticks.
        // The first wheel update at a cut can see the previous forecast.
        // Seed the film again from the new weather on the next gallery tick.
        if(Frame<=1) Visuals->ResetTrails();
        auto Road=Nearest(MapPosition(S.At.x,S.At.y));
        auto D=Road.dir*S.Side,At=Road.centre+D.normal()*2.48;
        if(Step==17)
        {
            const auto& Bay=ServiceBays()[0];
            At=Bay.Pump();
            Road=Nearest(Bay.origin);
            D=Bay.forward;
        }
        if(Step==18 || Step==32) for(const auto& T:Roads()) if(T.tunnel()==6)
        {
            At=(T.a+T.b)*.5;
            Road=Nearest(At);
            D=T.dir;
            if(Nearest(At-D*12.).segment->tunnel()) break;
        }
        const bool Low=Step==11 || Step==12 || Step==26;
        const bool Vault=(Step>=13 && Step<=16) || Step==28;
        const bool Basin=Step==33 || Step==34;
        const bool Moving=Step==29 || Step==30 || Basin;
        const double Velocity=Basin ? 24. : Moving ? 60. : 0.;
        if(Moving)
        {
            // A matched wet/dry wheel pass on the same measured section.
            // Both back wheels enter a basin about four frames before capture.
            const double Along=(Basin ? 16. : 0.)+double(Frame-(Hold-6))*Velocity/60.;
            Road=Nearest(Road.centre+D*Along);
            D=Road.dir*S.Side;
            At=Road.centre+D.normal()*2.48;
        }
        if(Vault)
        {
            const auto Sun=W::Illumination::At(W::Hour(S.Stamp,S.Period));
            const auto Yaw=Step==28 ? std::fmod(S.Stamp*.151,2.*Pi) :
                (Sun.azimuth+(Step==14 ? 182. : 4.))*Pi/180.;
            D={std::cos(Yaw),std::sin(Yaw)};
        }
        const auto Pos=Low || Vault ? At-D*15. : At;
        Car.State={Pos.x,Pos.y,D.heading(),Velocity};
        Car.State.mainRoad=Road.main();
        if(Basin)
        {
            View(At,D,Road.main(),{-5.52,-3.38,1.11},{.54,0.,.48},53.);
            if(Frame==Hold-6)
                UE_LOG(LogTemp,Display,TEXT("RivWay crossing %s %s"),*Label,*Visuals->TrailSummary());
        }
        else if(Low) View(At,D,Road.main(),{-3.53,.26,.289},{4.8,1.83,.514},72.);
        else if(Vault)
        {
            ShotEye=FVector(At.x,At.y,Surface(At,Road.main())+36.)*100.;
            ShotTarget=ShotEye+FVector(D.x,D.y,Step==14 ? .536 : .212)*10000.;
            ShotFov=82.;
        }
        else View(At,D,Road.main(),{-6.11,0.,1.852},{8.,0.,.47},74.);
    }
    else if(Reel==TEXT("Strikes"))
    {
        // Positions from a survey of the real fitted guard faces. Move
        // through the regular correction and observer, never inject sparks.
        struct Target { const TCHAR* Name; Point Origin; double Yaw; };
        constexpr Target Targets[]={
            {TEXT("SteelRail"),{-7900.34302647,-1073.03992612},0.84697276426},
            {TEXT("TwoCars"),{0,0},0},
            {TEXT("Masonry"),{-1042.32429883,594.21641175},-1.73610781263},
            {TEXT("Timber"),{-5358.55990625,1287.70494260},-.73836740023},
            {TEXT("EarthBank"),{-8109.50582299,-904.33202518},0.73762223883},
            {TEXT("GreenBank"),{-1861.07501637,1004.60697926},-2.5361955845},
            {TEXT("SandBank"),{8206.96375659,-4228.28707934},-2.05375451022},
            {TEXT("CrashDrum"),{-3747.93597685,1225.57915573},-1.98328930785},
            {TEXT("WorkZone"),{-1650.03566599,817.16667448},-2.13396399275},
        };
        if(Step>=int(std::size(Targets))) { End(); return; }
        const auto& Mark=Targets[Step];
        const bool Pair=Step==1;
        if(!Frame)
        {
            auto& P=Run.profile;
            P.ChangeCareer(false);
            P.selected=0;
            P.Current().owned=true;
            P.Current().paint=2;
            Launch(Car,0);
            Run.bots={};
        }
        if(Frame<=1) Visuals->ResetTrails();
        Label=Mark.Name;
        const auto Mid=Nearest(MapPosition(1171.,563.));
        const Point D=Pair ? Mid.dir : Point{std::cos(Mark.Yaw),std::sin(Mark.Yaw)};
        const int Stamp=Frame-FMath::Max(2,Hold-17);
        const double T=FMath::Min(Stamp,0)/60.;
        constexpr int Rival=1;
        const double Front=Body::Outline({0,false},.5).reach[0];
        const Point Site=Pair ? Mid.centre : Mark.Origin+D*(Front-.13);
        const auto At=(Pair ? Site-D*(Front-.105) : Mark.Origin)+D*(T*33.);
        const bool Main=Pair && Mid.main();
        Car.State={At.x,At.y,D.heading(),33.};
        Car.State.mainRoad=Main;
        if(Pair)
        {
            auto& Other=Run.bots[0];
            const double Nose=Body::Outline({Rival,false},.5).reach[0];
            const auto Approach=Site+D*(Nose-.102-17.*T);
            Other.model=Rival;
            Other.role=Role::Racer;
            Other.active=true;
            Other.paint=4;
            Other.body={Approach.x,Approach.y,D.heading()+Pi,17.};
            Other.body.mainRoad=Main;
            if(Stamp>=0)
            {
                Contact::PairImpact(Car.State,0,Other.body,Rival,1./60.);
                Other.impact=.41;
                Run.hitFlash=.46;
            }
        }
        else if(Stamp>=0)
        {
            Car.State.Confine(1./60.,{0,false},D*(33./60.),false);
            if(Stamp>0) { Car.State.contact=false; Car.State.railSpeed=0.; }
        }
        View(Site,D,Main,Pair ? FVector(-1.02,-7.31,2.12) : FVector(-2.12,-5.72,1.96),
              {-.85,0.,.722},Pair ? 72. : 61.);
        if(Frame==Hold-6)
            UE_LOG(LogTemp,Display,TEXT("RivWay strike %s %s"),*Label,*Visuals->TrailSummary());
    }
    else if(Reel==TEXT("Wildlife"))
    {
        // At 192 frames the thermal and saltwort samples are centred
        // near the lens. The foliage sites use the cooked island stands.
        static constexpr const TCHAR* Samples[]={TEXT("OrchardFall"),TEXT("ConiferSeeds"),TEXT("WaysideSilk"),
            TEXT("DryWind"),TEXT("Gulls"),TEXT("Rooks"),TEXT("Swifts"),TEXT("Hawk"),TEXT("Saltwort")};
        if(Step>=int(std::size(Samples))) { End(); return; }
        WindPlate=Step;
        WindSample=Frame==Hold-6;
        Label=Samples[Step];
        if(!Frame) { Launch(Car,0); Run.bots={}; }
        if(Step<3)
        {
            constexpr Point Bank[]={{-482.53338,-2943.58469},{-2616.66192,-710.66131},{475.86693,-3223.63408}};
            constexpr Point Axis[]={{.999677,.0254133},{.7179565,-.6960879},{.9974366,-.0715554}};
            const auto Focus=Bank[Step],D=Axis[Step],Away=Focus-D*52.;
            Car.State={Away.x,Away.y,D.heading()};
            Car.State.mainRoad=false;
            if(Step==2) View(Focus,D,false,{-1.,.81,.69},{4.,5.7,1.01},45.);
            else View(Focus,D,false,{-3.7,-.34,1.45},{4.38,9.65,5.45},48.);
        }
        else if(Step==3 || Step==8)
        {
            const auto Road=Nearest({2398.1933,-4220.0139});
            const auto Middle=Road.centre,D=Road.dir;
            const Point Away=Middle-D.normal()*25.;
            Car.State={Away.x,Away.y,D.heading()};
            Car.State.mainRoad=Road.main();
            if(Step==3) View(Middle,D,Road.main(),{-7.91,-.36,1.16},{.51,.04,.81},54.);
            else View(Middle,D,Road.main(),{3.84,.73,.71},{0,.11,.56},43.);
        }
        else
        {
            const auto At=Step==4 ? Lake : Step==7 ? MapPosition(1081,282) : MapPosition(1091,565);
            const auto Level=Step==4 ? LakeLevel+61. : Ground(At)+94.;
            ShotEye=FVector(At.x,At.y,Level)*100.;
            ShotTarget=ShotEye+FVector(1800.,-926.,1080.);
            ShotFov=Step==6 ? 13. : 19.;
        }
        // The inspection lens follows the lead bird or the rolling plant.
        // Use the last simulated pose, independent of the requested hold.
        if(!Frame) WindFocus=FVector::ZeroVector;
        if(Step>=4 && !WindFocus.IsZero()) ShotTarget=WindFocus;
    }
    else if(Reel==TEXT("WheelAudit"))
    {
        if(Step>=BodyCount) { End(); return; }
        const bool Civil=Step>=CarCount;
        const char* Mesh=Civil ? CivilFleet[Step-CarCount].mesh : Fleet[Step].mesh;
        Label=FString::Printf(TEXT("WheelAudit_%02d_%s"),Step,ANSI_TO_TCHAR(Mesh));
        constexpr Point Station{-3998.250261,1359.696387},D{.87242178,-.48875376};
        auto& Bot=Run.bots[0];
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            const Point Away=Station-D*26.;
            Car.State={Away.x,Away.y,D.heading()};
            Car.State.mainRoad=false;
            Bot.model=Step;
            Bot.role=Civil ? Role::Civilian : RivWay::InGarage(true,Step) ? Role::Patrol : Role::Racer;
            Bot.paint=Civil ? CivilFleet[Step-CarCount].paint : Fleet[Step].paint;
            Bot.health=Bot.Specs(Run.profile).armour;
            Bot.active=true;
        }
        // At 60 Hz this short arc moves 0.60 m between frames 4 and 24.
        // Even the largest tyre turns over 90 degrees between the two views.
        // Longer holds let the source atlases stream in before the
        // first screenshot. The measured motion is always 30 frames.
        Run.clock=FMath::Max(0,Frame-(Hold-30))/60.;
        Bot.progress=1.8*Run.clock;
        constexpr double Steer=.24;
        const double Radius=AxleSpacing(Step)/std::tan(Steer);
        const double Turn=(Bot.progress-.72)/Radius;
        const Point At=Station+D*(Radius*std::sin(Turn))+D.normal()*(Radius*(1.-std::cos(Turn)));
        const Point Forward=D*std::cos(Turn)+D.normal()*std::sin(Turn);
        Bot.body={At.x,At.y,Forward.heading()};
        Bot.body.mainRoad=false;
        Bot.body.speed=1.8;
        Bot.body.steer=Steer;
        Bot.body.RollWheels(Bot.progress,RollingRadius(Step));
        const double Zoom=HalfLengthCm[Step]/232.;
        View(At,Forward,false,{2.9*Zoom,-5.55*Zoom,1.05},{.23,0,.62},48.);
    }
    else if(Reel==TEXT("Tracks") || Reel==TEXT("WheelPass"))
    {
        // Real collision triangles. The two straight run-outs can take
        // over 400 m of continuous travel without a lane change. Record
        // 240 frames per shot to compare a dirty vehicle to its wash pass.
        static constexpr const TCHAR* Shots[]={TEXT("CleanRun"),TEXT("Lockup"),TEXT("Rotation"),
            TEXT("FarmlandDust"),TEXT("DuneDust"),TEXT("ConvoyDust"),TEXT("PatrolSlide"),
            TEXT("PassingWake"),TEXT("MudClose"),TEXT("Washed"),TEXT("SandClose"),TEXT("SplitTyres")};
        // Pairs from a broadside camera at 82 m/s reveal gaps between
        // emissions that would be hidden in a normal chase view.
        static constexpr const TCHAR* Passes[]={TEXT("FreeRoll"),TEXT("SlideBy"),
            TEXT("PatrolRoll"),TEXT("PatrolBy")};
        const bool Fast=Reel==TEXT("WheelPass");
        if(Step>=int(Fast ? std::size(Passes) : std::size(Shots))) { End(); return; }
        Label=Fast ? Passes[Step] : Shots[Step];
        const int Shot=Fast ? (Step<2 ? 2 : 6) : Step;
        const bool Wash=Shot==9;
        const bool Side=Shot>=8 && Shot<=10;
        const bool Bot=Shot==5 || Shot==6;
        const bool Sliding=Fast ? (Step%2==1) : Shot==2 || Shot==6;
        const bool Sand=Shot==4 || Shot==10;
        const bool Soft=Sand || Shot==3 || Shot==5 || Shot==8 || Wash || Shot==11;
        const int Id=Shot==2 ? 2 : Shot==4 || Shot==10 ? 1 : 0;
        if(!Frame)
        {
            auto& P=Run.profile;
            P.ChangeCareer(false);
            P.selected=Id;
            P.Current().owned=true;
            P.Current().paint=Shot==10 || Shot==4 ? 6 : Shot>=8 ? 5 : 0;
            Launch(Car,0);
            Run.bots={};
            Visuals->ResetTrails();
        }
        const Point Station=Sand ? Point{2397.738815,-4447.177403} :
                            Soft ? Point{4950.883794,-1107.746795} : Point{-3998.250261,1359.696387};
        Point D=Sand ? Point{.06777573,-.99770058} :
                Soft ? Point{-.99968433,-.02512466} : Point{.87242178,-.48875376};
        // Put both close-ups at exactly the same inspection point. Only
        // the second replay traverses the actual repair trigger.
        const double V=Fast ? 82. : Side ? 52. : Shot==7 ? 68. : Shot==5 ? 21. : 33.;
        const double T=(Frame-Hold+6)/60.;
        const double Span=Soft ? 194. : 228.;
        double Speed=V;
        double Advance=T*V;
        if(Shot==1 && T>-.85)
        {
            const double Seconds=T+.85;
            Advance-=5.7*Seconds*Seconds;
            Speed-=11.4*Seconds;
        }
        bool Main=Sand;
        // Only the road loops. Keep the wheel phase continuous at the seam.
        auto At=Station+D*FMath::Fmod(Advance,Span);
        if(Shot==11)
        {
            const auto Lane=DrivingRoad(At,Main);
            At=Lane.centre-D.normal()*Lane.halfWidth;
        }
        if(Side && T>-.91)
        {
            const auto& Pump=Roadside()[GarageCount+3];
            D=Pump.bay->forward;
            Main=Pump.lane.Road().main();
            const double Approach=Wash ? FMath::Min(11.,-10.+40.*(T+.91)) : -10.;
            At=Pump.Centre()+D*Approach;
            Advance=-.91*V+(Approach+10.);
            Speed=Wash && Approach<11. ? 40. : 0.;
            if(T>-.37)
            {
                D={.87242178,-.48875376};
                At={-3998.250261,1359.696387};
                Speed=0.;
                Main=false;
            }
        }
        const double Slip=Sliding ? .29*Smooth((T+1.)/.51) : 0.;
        auto& TestCar=Bot ? Run.bots[0].body : Car.State;
        TestCar={At.x,At.y,D.heading()-Slip};
        TestCar.mainRoad=Main;
        TestCar.speed=Speed;
        TestCar.slip=Slip;
        TestCar.steer=Slip*.69;
        if(Shot==1 && T>-.85) TestCar.longitudinalG=-1.16;
        if(Bot)
        {
            auto& Vehicle=Run.bots[0];
            Vehicle.model=Shot==5 ? CarCount : FirstCar(true)+1;
            Vehicle.paint=Shot==5 ? 3 : 5;
            Vehicle.role=Shot==5 ? Role::Civilian : Role::Patrol;
            Vehicle.active=true;
            const Point Local=At-D*35.+D.normal()*3.3;
            Car.State={Local.x,Local.y,D.heading()};
            Car.State.mainRoad=Main;
        }
        TestCar.RollWheels(Advance,RollingRadius(Bot ? Run.bots[0].model : Id));
        if(Fast) View(At,D,Main,{-8.1,-10.8,2.67},{-4.75,0,.63},70.);
        else if(Side) View(At,D,Main,{-3.8,-4.94,1.16},{-.38,0,.58},47.);
        else if(Shot==7 || Shot==0) View(At,D,Main,{-6.2,0,2.1},{1.5,0,.91},70.);
        else View(At,D,Main,{-9.34,Soft ? 4.1 : -3.21,2.37},{-1.51,0,.46},56.);
        if(Frame==Hold-6)
            UE_LOG(LogTemp,Display,TEXT("RivWay %s %s %s"),Fast ? TEXT("wheelpass") : TEXT("tracks"),
                *Label,*Visuals->TrailSummary());
    }
    else if(Reel==TEXT("FlexReview") || Reel==TEXT("FlexClip"))
    {
        // Freeze the spring clock at each sample during temporal AA warm-up.
        // For slow-motion video use Hold=120, Burst=90, playback at 30 fps.
        const bool Movie=Reel==TEXT("FlexClip");
        static constexpr double Samples[]={-1.,0.,1./60.,.05,.1,.2,.5};
        constexpr int Phases=int(std::size(Samples));
        static constexpr int Bodies[]={6,15,21};
        const int Which=Movie ? Step : Step/Phases;
        if(Which>=int(std::size(Bodies))) { End(); return; }
        Label=Movie ? FString::Printf(TEXT("FlexMovie%02d"),Which) :
            FString::Printf(TEXT("Flex%02d_%02d"),Which,Step%Phases);
        bWeatherReview=true;
        bWeatherSample=Frame==Hold-6;
        Atmosphere={RivWay::Weather::Afternoon,RivWay::Weather::Clear};
        WeatherStamp=63.;
        auto& Subject=Run.bots[Which==2 ? 0 : CivilCount];
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            const auto RoadSample=Roadside(false)[0].lane.Ahead(108);
            RoadSample.Ahead(-24).Place(Car.State,1.75);
            Subject.lane=RoadSample;
            RoadSample.Place(Subject.body,1.6);
            Subject.model=Bodies[Which];
            Subject.role=Which==2 ? Role::Civilian : Which==1 ? Role::Patrol : Role::Racer;
            Subject.paint=3;
            Subject.health=Subject.Specs(Run.profile).armour;
            Subject.active=true;
            View(Subject.Pos(),RoadSample.Dir(),RoadSample.Road().main(),
                 FVector(1.84,-2.36,1.09),FVector(.12,-.91,.58),44.);
        }
        const int SinceHit=Frame-(Movie ? Hold-82 : 5);
        if(SinceHit==0 && (Movie || Step%Phases))
        {
            const RivWay::Car::ContactPatch Print({.17,-.94},.59,.72,.42);
            Subject.body.Dent(Subject.lane.Dir().normal()*(-1.),.39,Print);
            Subject.health*=.61;
        }
        Run.clock=SinceHit<=0 ? 0. : Movie ? SinceHit/120. : FMath::Max(0.,Samples[Step%Phases]);
    }
    else if(Reel==TEXT("BodyReview"))
    {
        namespace W=RivWay::Weather;
        static constexpr const TCHAR* Frames[]={
            TEXT("StopWide"),TEXT("StopBoot"),TEXT("MetalDay"),TEXT("MetalNight"),
            TEXT("FlankClean"),TEXT("FlankRail"),TEXT("FlankBumper"),TEXT("FlankSlide"),
            TEXT("BeamSenna"),TEXT("BeamDivo"),TEXT("BeamF8"),TEXT("BeamUtopia")
        };
        if(Step>=int(std::size(Frames))) { End(); return; }
        Label=Frames[Step];
        bWeatherReview=true;
        bWeatherSample=Frame==Hold-6;
        Atmosphere={Step==3 ? W::Night : W::Afternoon,W::Clear};
        WeatherStamp=Step==3 ? 192. : 63.;
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            const auto ReviewRoad=Roadside(false)[0].lane.Ahead(108);
            ReviewRoad.Ahead(-24).Place(Car.State,1.75);
            auto& Subject=Run.bots[CivilCount];
            Subject.lane=ReviewRoad;
            ReviewRoad.Place(Subject.body,1.6);
            static constexpr int Models[]={17,18,6,15};
            Subject.model=Step>=8 ? Models[Step-8] : 1;
            Subject.role=Step>=8 && Step!=10 ? Role::Patrol : Role::Racer;
            Subject.paint=3;
            Subject.health=Subject.Specs(Run.profile).armour;
            Subject.active=Step>=2;
            Subject.arrested=Step<2;
            Subject.retired=Step<2 ? 1. : 0.;
            const auto D=ReviewRoad.Dir();
            if(Step>=5 && Step<=7)
            {
                const RivWay::Car::ContactPatch Print({.12,-.926},Step==5 ? .61 : .48,
                    Step==5 ? .12 : .98,Step==7 ? .93 : 0.);
                Subject.body.Dent(D.normal()*(-1.),.28,Print);
                Subject.health*=.72;
            }
            const bool Close=Step>=8;
            const bool Side=Step>=4 && Step<=7;
            const auto Eye=Step==1 ? FVector(2.3,-2.23,.65) : Close ? FVector(3.85,-2.19,1.01) :
                Side ? FVector(1.62,-2.63,1.05) : FVector(4.77,-4.51,1.6);
            const auto Aim=Step==1 ? FVector(1.38,-.91,.36) : Close ? FVector(1.75,-.71,.57) :
                Side ? FVector(.12,-.91,.54) : FVector(0.,0.,.62);
            View(Subject.Pos(),D,ReviewRoad.Road().main(),Eye,Aim,Close ? 34. : Side ? 46. : 48.);
        }
        Run.clock=Frame/60.;
    }
    else if(Reel==TEXT("BurnReview") || Reel==TEXT("BurnClip"))
    {
        static constexpr double Times[]={0.,.36,.68,1.04,1.26,1.86,3.6,7.5,11.8,13.8,14.64,15.};
        // For motion review, four consecutive 120-frame bursts at 30 Hz.
        // Hold=150 leaves a warm-up period before each captured sequence.
        const bool WreckMovie=Reel==TEXT("BurnClip");
        if(Step>=(WreckMovie ? 4 : int(std::size(Times)))) { End(); return; }
        Label=WreckMovie ? FString::Printf(TEXT("WreckClip%02d"),Step) : FString::Printf(TEXT("Burn%02d"),Step);
        bWeatherReview=true;
        bWeatherSample=Frame==Hold-6;
        Atmosphere={RivWay::Weather::Afternoon,RivWay::Weather::Clear};
        WeatherStamp=63.;
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            const auto LaneSample=Roadside(false)[0].lane.Ahead(108);
            LaneSample.Ahead(-24).Place(Car.State,1.75);
            auto& WreckCar=Run.bots[CivilCount];
            WreckCar.lane=LaneSample;
            LaneSample.Place(WreckCar.body,1.6);
            WreckCar.role=Role::Racer;
            WreckCar.model=1;
            WreckCar.paint=3;
            WreckCar.active=false;
            WreckCar.health=0.;
            WreckCar.body.Dent(LaneSample.Dir().normal()*(-1.),.41,{.86,-.91});
            View(WreckCar.Pos(),LaneSample.Dir(),LaneSample.Road().main(),
                 FVector(4.82,-6.21,2.26),FVector(.06,-.13,1.03),47.);
        }
        const double WreckStamp=WreckMovie ?
            Limit((120*Step+FMath::Clamp(Frame-Hold+125,0,119)-10)/30.,0.,Motorist::FireSeconds) : Times[Step];
        Run.bots[CivilCount].retired=1.+Motorist::FireSeconds-WreckStamp;
        Run.clock=WreckMovie ? WreckStamp : Frame/60.;
    }
    else if(Reel==TEXT("DispatchReview"))
    {
        if(Step>=3) { End(); return; }
        Label=Step==0 ? TEXT("Patrol") : Step==1 ? TEXT("Gate") : TEXT("Wave");
        if(!Frame)
        {
            Run.profile.ChangeCareer(true);
            Launch(Car,0);
            Run.bots={};
            const auto Lane=Roadside(false)[0].lane.Ahead(108);
            Lane.Ahead(Step==2 ? 0. : -18.).Place(Car.State,0.);
            const bool Main=Lane.Road().main();
            if(Step==0) Run.traps[5]={Lane.Centre(),1.,0,Main,false};
            if(Step==1)
            {
                Run.traps[2]={Lane.At(3.),10.,1,Main,false};
                Run.traps[3]={Lane.At(-2.),30.,1,Main,false};
                Run.traps[4]={Lane.Ahead(-5.).At(-2.),10.,2,Main,true};
            }
            if(Step==2) { Run.pulseOrigin=Lane.Centre(); Run.pulseRadius=14.; Run.pulse=.43; }
            const FVector Shots[]={{12.,-13.,18.},{-13.,-2.,3.},{-16.,-7.,9.}};
            View(Lane.Centre(),Lane.Dir(),Main,Shots[Step],{0.,0.,Step ? .46 : 16.},Step==2 ? 76. : 47.);
        }
        Run.clock=Frame/60.;
    }
    else if(Reel==TEXT("PatrolLights"))
    {
        if(Step>=3) { End(); return; }
        Label=FString::Printf(TEXT("Lamps%d"),Step);
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            const auto Lane=Roadside(false)[0].lane.Ahead(108);
            Lane.Ahead(-44.).Place(Car.State,1.75);
            auto& Vehicle=Run.bots[BotCount-1];
            Vehicle.lane=Lane; Vehicle.role=Role::Patrol; Vehicle.model=18;
            Lane.Place(Vehicle.body,1.6);
            Vehicle.health=Vehicle.Specs(Run.profile).armour;
            Vehicle.paint=3; Vehicle.active=true;
            Vehicle.body.longitudinalG=Step==1 ? -.55 : 0.;
            const FVector Cameras[]={{-7.8,.22,2.1},{-5.4,-2.2,1.38},{-15.,1.,2.4}};
            View(Vehicle.Pos(),Lane.Dir(),Lane.Road().main(),Cameras[Step],{0.,0.,.7},40.);
        }
        Run.clock=Frame/60.;
    }
    else if(Reel==TEXT("DamageReview"))
    {
        // Matched views at normal driving distance, after recoil has settled.
        const int Pair=Step/2;
        if(Pair>=4) { End(); return; }
        const bool Damaged=Step%2!=0;
        Label=FString::Printf(TEXT("Body%d_%s"),Pair,Damaged ? TEXT("After") : TEXT("Before"));
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            Run.profile.settings.tint=36;
            const auto Lane=Roadside(false)[0].lane.Ahead(108);
            Lane.Ahead(-44).Place(Car.State,1.75);
            auto& Vehicle=Run.bots[Pair==3 ? 0 : CivilCount];
            Vehicle.lane=Lane;
            Lane.Place(Vehicle.body,1.6);
            Vehicle.role=Pair==3 ? Role::Civilian : Pair==2 ? Role::Racer : Role::Patrol;
            Vehicle.model=Pair==3 ? CarCount+3 : Pair==2 ? 1 : 19;
            Vehicle.health=Vehicle.Specs(Run.profile).armour;
            Vehicle.paint=3;
            Vehicle.active=true;
            if(Damaged)
            {
                const double EndSign=Pair==2 ? -1. : 1.;
                const bool Side=Pair==3;
                const Point Local=Side ? Point{.18,-HalfWidthCm[Vehicle.model]*.01} :
                    Point{HalfLengthCm[Vehicle.model]*.01*EndSign,-.19};
                Vehicle.body.Dent(Side ? Lane.Dir().normal()*(-1.) : Lane.Dir()*EndSign,
                    .21,RivWay::Car::ContactPatch(Local,.51,.86,.23));
                Vehicle.health*=.79;
            }
            const FVector Cameras[]={{7.3,0.,2.05},{5.7,-3.5,2.2},{-7.3,.22,2.25},{1.8,-6.7,1.63}};
            View(Vehicle.Pos(),Lane.Dir(),Lane.Road().main(),Cameras[Pair],{0.,0.,.7},40.);
        }
        Run.clock=Frame/60.;
    }
    else if(Reel==TEXT("ContactReview"))
    {
        const TCHAR* Names[]={TEXT("DoorClean"),TEXT("DoorRear"),TEXT("DoorFront"),TEXT("WreckFire"),
            TEXT("WreckCold"),TEXT("Squat"),TEXT("Dive"),TEXT("PatrolSTO"),TEXT("PatrolPanamera"),TEXT("WreckGlass"),TEXT("WreckWheels")};
        if(Step>=int(std::size(Names))) { End(); return; }
        Label=Names[Step];
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            Run.profile.settings.tint=36;
            const auto ReviewLane=Roadside(false)[0].lane.Ahead(108);
            ReviewLane.Ahead(-24).Place(Car.State,1.75);
            auto& Vehicle=Run.bots[CivilCount];
            Vehicle.lane=ReviewLane;
            ReviewLane.Place(Vehicle.body,1.6);
            Vehicle.role=Step==7 || Step==8 ? Role::Patrol : Role::Racer;
            Vehicle.model=Step==7 ? 19 : Step==8 ? 12 : 1;
            Vehicle.health=Vehicle.Specs(Run.profile).armour;
            Vehicle.paint=3;
            Vehicle.active=true;
            if((Step>=1 && Step<=4) || Step>=9)
            {
                Vehicle.body.Dent(ReviewLane.Dir().normal()*(-1.),.34,{Step==1 ? -.6 : .58,-.91});
                Vehicle.health*=.66;
            }
            if(Step==3 || Step==4 || Step>=9)
            {
                Vehicle.active=false;
                Vehicle.retired=Step==3 ? 12. : 1.;
                Vehicle.health=0.;
            }
            if(Step>=5 && Step<7) Vehicle.body.longitudinalG=Step==5 ? 1. : -1.15;
            View(Vehicle.Pos(),ReviewLane.Dir(),ReviewLane.Road().main(),
                Step==9 ? FVector(2.4,-2.9,1.52) : Step==10 ? FVector(3.3,-3.1,.75) :
                Step<3 ? FVector(1.83,-3.21,.89) : Step<5 ? FVector(5.2,-6.1,2.2) :
                Step<7 ? FVector(0.,-6.6,.9) : FVector(5.6,-4.9,1.95),
                Step==9 ? FVector(.34,-.4,.96) : Step==10 ? FVector(1.35,-.82,.46) :
                FVector(0.,0.,Step<3 ? .57 : Step<5 ? 1.17 : .71),Step>=9 ? 37. : Step<3 ? 38. : 48.);
        }
        Run.clock=Frame/60.;
        if(Step==3) Run.bots[CivilCount].retired=12.-Run.clock;
    }
    else if(Reel==TEXT("FleetFilm"))
    {
        // Matched camera pairs for the installed body, including traffic.
        const int Id=Step/2;
        if(Id>=BodyCount) { End(); return; }
        const bool Civil=Id>=CarCount;
        const int Tint=(Step%2)*100;
        const char* Mesh=Civil ? CivilFleet[Id-CarCount].mesh : Fleet[Id].mesh;
        Label=FString::Printf(TEXT("Film_%s_%d"),ANSI_TO_TCHAR(Mesh),Tint);
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            Run.profile.settings.tint=Tint;
            const auto Lane=Roadside(false)[0].lane.Ahead(108);
            Lane.Ahead(-44).Place(Car.State,1.75);
            auto& Vehicle=Run.bots[0];
            Vehicle.lane=Lane;
            Lane.Place(Vehicle.body,1.6);
            Vehicle.role=Civil ? Role::Civilian : RivWay::InGarage(true,Id) ? Role::Patrol : Role::Racer;
            Vehicle.model=Id;
            Vehicle.health=Vehicle.Specs(Run.profile).armour;
            Vehicle.paint=Civil ? CivilFleet[Id-CarCount].paint : Fleet[Id].paint;
            Vehicle.active=true;
            View(Vehicle.Pos(),Lane.Dir(),Lane.Road().main(),{1.62,-3.45,1.49},{0.,0.,.955},40.);
        }
    }
    else if(Reel==TEXT("MotorPool"))
    {
        struct RoadModel { const TCHAR* Name; int Id,Paint; double X,Y,H; bool Police=false; };
        const RoadModel Shots[]={
            {TEXT("RoadMaverickNose"),CarCount+3,2,6.18,-5.31,1.92},
            {TEXT("RoadMaverickTail"),CarCount+3,2,-6.34,-5.33,1.92},
            {TEXT("RoadClioNose"),CarCount+1,1,4.94,-4.25,1.58},
            {TEXT("RoadClioTail"),CarCount+1,1,-5.07,-4.26,1.58},
            {TEXT("RoadE450Nose"),CarCount+4,8,6.01,-5.17,1.61},
            {TEXT("RoadE450Tail"),CarCount+4,8,-6.16,-5.19,1.61},
            {TEXT("RoadOctaviaNose"),CarCount+2,5,5.72,-4.91,1.61},
            {TEXT("RoadOctaviaTail"),CarCount+2,5,-5.86,-4.94,1.61},
            {TEXT("RoadCorollaNose"),CarCount+0,8,5.65,-4.85,1.58},
            {TEXT("RoadCorollaTail"),CarCount+0,8,-5.79,-4.87,1.58},
            {TEXT("RoadCRVNose"),CarCount+5,4,5.62,-4.83,1.86},
            {TEXT("RoadCRVTail"),CarCount+5,4,-5.76,-4.85,1.86},
            {TEXT("RoadLeafNose"),CarCount+6,1,5.45,-4.68,1.73},
            {TEXT("RoadLeafTail"),CarCount+6,1,-5.59,-4.70,1.73},
            {TEXT("RoadGolfNose"),CarCount+7,9,5.19,-4.45,1.62},
            {TEXT("RoadGolfTail"),CarCount+7,9,-5.32,-4.47,1.62},
            {TEXT("RoadSoulNose"),CarCount+8,0,5.11,-4.39,1.76},
            {TEXT("RoadSoulTail"),CarCount+8,0,-5.24,-4.41,1.76},
            {TEXT("RoadZAZNose"),CarCount+9,5,4.58,-3.93,1.51},
            {TEXT("RoadZAZTail"),CarCount+9,5,-4.69,-3.95,1.51},
            {TEXT("County"),2,5,5.45,-4.71,1.46,true},
            {TEXT("RoadChallenger"),0,3,5.26,-4.87,1.38},
            {TEXT("RoadM4"),1,1,-6.41,4.19,1.39},
            {TEXT("RoadRevuelto"),9,9,-6.12,-5.06,1.57},
            {TEXT("RoadM750"),7,8,5.9,5.16,2.01},
            {TEXT("RoadStingray"),4,0,-5.39,-5.18,1.41},
            {TEXT("RoadChiron"),8,2,6.22,-4.49,1.42}
        };
        if(Step>=int(std::size(Shots))) { End(); return; }
        const auto& Shot=Shots[Step];
        Label=Shot.Name;
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            const auto Lane=Roadside(false)[Step%GarageCount].lane.Ahead(108);
            Lane.Ahead(-44).Place(Car.State,1.75);
            auto& PhotoCar=Run.bots[0];
            PhotoCar.lane=Lane;
            Lane.Place(PhotoCar.body,1.6);
            PhotoCar.role=Shot.Police ? Role::Patrol : Shot.Id>=CarCount ? Role::Civilian : Role::Racer;
            PhotoCar.model=FirstCar(Shot.Police)+Shot.Id;
            PhotoCar.paint=Shot.Paint;
            PhotoCar.active=true;
            View(PhotoCar.Pos(),Lane.Dir(),Lane.Road().main(),{Shot.X,Shot.Y,Shot.H},{0,0,.659},47);
        }
    }
    else if(Reel==TEXT("Pilings"))
    {
        // Back directly up to a forested site. Long landscape shots can
        // put the lens inside a nearby canopy, concealing the abutment.
        constexpr int Indices[]={0,3,7,12,15,19,25,28,35,36,42,43,47,48,49,52,53,55,56,57,66,70};
        if(Step>=int(std::size(Indices))) { End(); return; }
        const auto& Site=SiteSockets()[Indices[Step]];
        const Foundations::Slab Box(Site.model);
        Label=FString::Printf(TEXT("Masonry%02d"),Indices[Step]);
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            const auto Eye=Structures::At(Site,-Box.half+2.,Box.back+3.84,1.02);
            const auto Aim=Structures::At(Site,1.07,Box.back,-.53);
            ShotEye=FVector(Eye.p.x,Eye.p.y,Eye.z)*100.;
            ShotTarget=FVector(Aim.p.x,Aim.p.y,Aim.z)*100.;
            ShotFov=79.;
        }
    }
    else if(Reel==TEXT("Foundations") || Reel==TEXT("Decks"))
    {
        if(Step>=int(SiteSockets().size())) { End(); return; }
        const bool Below=Reel==TEXT("Foundations");
        const auto& Site=SiteSockets()[Step];
        const Foundations::Slab Dimensions(Site.model);
        Label=FString::Printf(TEXT("%s%02d_%s"),Below ? TEXT("Base") : TEXT("Lot"),Step,
                              ANSI_TO_TCHAR(Prefabs[int(Site.model)].name));
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            const double Relief=Dimensions.Height(Site);
            const double Mid=(Dimensions.front+Dimensions.back)*.5;
            const auto Aim=Structures::At(Site,0.,Below ? Mid+5.:Mid,
                Below ? -std::min(Relief*.317,13.) : 1.741);
            double Best=1.e10;
            for(double Side:{1.,-1.})
            for(int K=0;K<7;++K)
            {
                const double Theta=Below ? .252+.217*K : -.64+.11*K;
                const double Reach=Below ? 19.+Dimensions.half+.527*Relief : 17.+Dimensions.half;
                const auto Corner=Structures::At(Site,Side*Dimensions.half,
                    Below ? Dimensions.back : Dimensions.front,0.);
                const auto Eye=Structures::At(Site,Side*std::cos(Theta)*Reach,Mid+std::sin(Theta)*Reach,0.);
                const double Want=Below ? Aim.z+3.1 : Eye.z+4.52;
                double H=std::max({Want,Ground(Eye.p)+2.2,SeaLevel+2.5});
                for(int J=1;J<=8;++J)
                {
                    const double T=J/10.;
                    const double Floor=Ground(Eye.p+(Aim.p-Eye.p)*T)+.88;
                    if(Floor>Eye.z-2. || J<7)
                        H=std::max(H,Aim.z+(Floor-Aim.z)/(1.-T));
                }
                const double Penalty=(H-Want)*1.3+std::abs(K-2.2)*.22-
                                      .463*std::min(Corner.z-Ground(Corner.p),40.);
                if(Penalty>=Best) continue;
                Best=Penalty;
                ShotEye=FVector(Eye.p.x,Eye.p.y,H)*100.;
                ShotTarget=FVector(Aim.p.x,Aim.p.y,Aim.z)*100.;
                ShotFov=Below ? 72. : 66.;
            }
        }
    }
    else if(Reel==TEXT("Sites"))
    {
        struct StopShot { const TCHAR* Name; int Index; bool Cop; FVector Eye,Target; double Lens; };
        constexpr int Bay=GarageCount;
        const StopShot Shots[]={
            {TEXT("Workshop"),0,false,{-17,-15,4.1},{0,8,3.29},68},
            {TEXT("Shutters"),0,false,{.06,-5.721,2.864},{.0,6.33,3.892},63},
            {TEXT("Precinct"),0,true,{-9,-6,2.741},{0,7.5,2.147},53},
            {TEXT("PoliceApron"),2,true,{18.84,-13.31,4.57},{0,6.36,2.75},72},
            {TEXT("Repair"),Bay,false,{-24,-7.1,3.04},{0,3.9,3.25},64},
            {TEXT("Pumps"),Bay+20,false,{-6,-1,1.36},{.1,5.16,1.71},78},
            {TEXT("Dispenser"),Bay+20,false,{-4.148,2.295,1.782},{-3.432,4.543,1.641},57},
            {TEXT("KickPlate"),Bay+20,false,{-5.831,2.480,.497},{-2.641,4.373,.634},62},
            {TEXT("RepairGrade"),Bay+33,false,{8.71,-2.81,1.594},{-2,-4.9,1.375},70},
            {TEXT("Access"),Bay+38,false,{41,-12.5,6.18},{0,2.6,2.27},56},
            {TEXT("LakeBase"),1,false,{-34,-7,4.65},{-1,9,2.55},65},
            {TEXT("PassBase"),3,false,{29,-6,2.49},{0,9,3.34},67}
        };
        if(Step>=int(std::size(Shots))) { End(); return; }
        const auto& Shot=Shots[Step];
        Label=Shot.Name;
        const auto& Stop=Roadside(Shot.Cop)[Shot.Index];
        const auto Socket=SiteSocket(Stop,Shot.Cop);
        if(Frame==0)
        {
            Run.profile.ChangeCareer(Shot.Cop);
            Launch(Car,0);
            Stop.lane.Ahead(-4).Place(Car.State,1.65);
            Run.bots={};
        }
        View(Socket.position,Stop.lane.Dir(),Stop.lane.Road().main(),Shot.Eye,Shot.Target,Shot.Lens);
    }
    else if(Reel==TEXT("City"))
    {
        struct CivicShot { const TCHAR* Name; FVector Eye, Target; double Fov; };
        const CivicShot Shots[]={
            {TEXT("FromWest"),{-667.,-7.,24.},{143.,0,51.},68},
            {TEXT("FromEast"),{675.,9.,24.},{-156.,0,51.},68},
            {TEXT("FromNorth"),{9.,-610.,19.},{5.,40,22.},68},
            {TEXT("FromSouth"),{-9.,602.,19.},{-4.,-11,23.},68},
            {TEXT("Underpass"),{-102.3,2.7,11.522},{44.,.783,4.51},71},
            {TEXT("Interchange"),{-83.328,-126.117,75.861},{179.41,10.587,9.11},83},
            {TEXT("Stacked"),{-2.5,-237.,72.291},{-122.1,6.,18.},78},
            {TEXT("WestRamp"),{-328.,-7.,49.},{-91.,-145.,17.},78},
            {TEXT("DryBasin"),{344.8,-255.2,172.35},{-21.,68.,0},68}
        };
        if(Step>=int(std::size(Shots))) { End(); return; }
        const auto& S=Shots[Step];
        Label=S.Name;
        if(ReplayFrame==0) { Launch(Car,0); Run.bots={}; }
        const FVector Floor(CityHub.x,CityHub.y,Civic::Datum());
        ShotEye=(Floor+S.Eye)*100.;
        ShotTarget=(Floor+S.Target)*100.;
        ShotFov=S.Fov;
    }
    else if(Reel==TEXT("Architecture"))
    {
        struct DetailShot { const TCHAR* Name; Prefab Model; FVector From, To; double Lens; };
        using enum Prefab;
        const DetailShot Frames[]={
            {TEXT("Dispatch"),Precinct,{6.622,-6.319,2.371},{-.215,7.24,2.241},51},
            {TEXT("Teller"),Precinct,{-8.436,1.495,1.683},{-4.546,5.567,1.831},63},
            {TEXT("Aerials"),Precinct,{6.449,2.961,8.8},{2.076,7.799,3.945},61},
            {TEXT("WorkshopBooth"),Workshop,{-9.,1.541,2.147},{-4.412,6.891,2.321},60},
            {TEXT("WorkshopHinge"),Workshop,{.453,3.246,2.381},{-.5,5.91,1.597},59},
            {TEXT("Store"),Fuel,{-5.623,4.951,1.888},{-5.638,6.714,1.76},83},
            {TEXT("StoreLeft"),Fuel,{-6.681,4.971,1.888},{-5.638,6.714,1.76},83},
            {TEXT("StoreRight"),Fuel,{-4.744,4.982,1.888},{-5.638,6.714,1.76},83},
            {TEXT("Canopy"),Fuel,{-8.824,7.01,10.79},{-.7,1.141,6.184},73},
            {TEXT("HouseGlass"),Farmhouse,{-3.118,-7.31,4.826},{-3.421,-5.241,5.106},76},
            {TEXT("Slates"),LakeCottage,{6.044,-4.218,7.304},{2.55,-2.189,5.06},72},
            {TEXT("Pantile"),DuneHouse,{7.673,-5.467,6.472},{4.442,-1.822,4.04},69},
            {TEXT("Daisies"),TimberHouse,{2.223,-6.61,1.714},{3.19,-4.34,1.174},54},
            {TEXT("BarnCupola"),RedBarn,{5.17,-6.33,14.87},{0,0,12.57},56},
            {TEXT("StreetCafe"),HarborCafe,{5.91,-11.8,1.55},{3.883,-5.,1.581},66},
            {TEXT("Arcade"),Market,{-7.45,-10.78,1.671},{-5.95,-6.81,1.743},72},
            {TEXT("Clerks"),CityHall,{-.624,-16.8,15.729},{-.644,-8.5,15.816},64},
            {TEXT("LoftWall"),BrickLoft,{-4.22,-14.5,8.13},{-2.547,-7.,8.911},62},
            {TEXT("Lobby"),TideHotel,{-2.612,-17.75,2.058},{-5.891,-8.,1.9},62},
            {TEXT("Hotel"),TideHotel,{6.219,-18.553,10.33},{1.01,-9.18,11.346},60},
            {TEXT("BuildingServices"),CityHall,{-10.181,-10.67,31.4},{1.59,1.931,23.05},62},
            {TEXT("Reserve"),WaterTank,{5.921,-12.391,17.71},{-1.711,-5.645,16.769},68},
            {TEXT("Millhouse"),WindTower,{9.73,9.874,70.914},{0,1.37,66.331},54},
            {TEXT("Receiver"),Precinct,{-6.336,2.837,2.653},{-4.327,5.539,2.37},56},
            {TEXT("Rubber"),Precinct,{-2.963,2.676,.732},{-3.464,4.713,.789},61},
            {TEXT("Breakers"),Precinct,{8.759,8.516,1.964},{4.179,9.153,1.92},54},
            {TEXT("Camp"),Precinct,{10.799,3.658,1.534},{8.46,12.01,1.446},61},
            {TEXT("Rafters"),Workshop,{-1.471,2.606,5.478},{0,6.221,5.247},64},
            {TEXT("ClayArch"),Workshop,{-8.532,4.863,8.64},{-4.019,9.,6.058},57},
            {TEXT("Tyres"),Workshop,{-3.141,2.743,.889},{-4.536,5.611,1.162},62},
            {TEXT("Brickwork"),Workshop,{-8.52,9.786,1.147},{-5.481,10.38,1.261},57},
            {TEXT("BarnApproach"),Workshop,{13.694,-13.468,3.941},{-.226,9.777,3.387},53},
            {TEXT("Apron"),Fuel,{-15.325,.097,1.98},{0,1.557,2.624},65},
            {TEXT("Rates"),Fuel,{21.517,-.61,2.383},{11.911,7.658,4.518},59},
            {TEXT("Fascia"),Fuel,{3.294,-13.125,3.758},{0,-5.787,5.593},57}
        };
        if(Step>=int(std::size(Frames))) { End(); return; }
        const auto& D=Frames[Step];
        Label=D.Name;
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            const Placement* Plot=nullptr;
            auto Find=[&](const auto& Entries)
            {
                double Best=1.e30;
                for(const auto& P:Entries)
                {
                    if(P.model!=D.Model) continue;
                    const double Cost=std::abs(P.sz-1.)+.3*P.grade.length()+.000001*(P.position-CityHub).length();
                    if(Cost<Best) { Best=Cost; Plot=&P; }
                }
            };
            if(D.Model<=Fuel) Find(SiteSockets());
            else Find(TownPlan::Settlements().Lots());
            if(!Plot)
            {
                UE_LOG(LogTemp,Error,TEXT("RivWay gallery architecture FAIL | missing %s"),*Label);
                End();
                return;
            }
            auto Pose=[&](FVector V)
            {
                const Point Axis{std::cos(Plot->heading),std::sin(Plot->heading)};
                const Point Offset=Axis*V.X+Axis.normal()*V.Y;
                const Point P=Plot->position+Offset;
                return FVector(P.x,P.y,Plot->height+V.Z*Plot->sz+Offset.dot(Plot->grade))*100.;
            };
            ShotEye=Pose(D.From);
            ShotTarget=Pose(D.To);
            ShotFov=D.Lens;
        }
    }
    else if(Reel==TEXT("Districts"))
    {
        struct LandmarkShot { Prefab Model; double Height,Lens; };
        using enum Prefab;
        const LandmarkShot Shots[]={
            {LakeCottage,7,47},{Farmhouse,11,50},{AlpineInn,14,50},
            {TimberHouse,12,45},{DuneHouse,6,49},{RedBarn,14,54},{PackingShed,7,53},
            {GrainSilo,20,59},{HarborCafe,5,46},{Market,7,50},{RoadMotel,9,56},
            {BrickLoft,21,61},{CityHall,32,67},{TideHotel,34,68},{Containers,8,53},
            {Lookout,22,59},{LightHouse,37,61},{WaterTank,27,62},{WindTower,98,62}
        };
        const int Num=int(std::size(Shots));
        if(Step>=Num+2) { End(); return; }
        if(Frame==0) { Launch(Car,0); Run.bots={}; }
        if(Step<Num)
        {
            const auto& Shot=Shots[Step];
            Label=ANSI_TO_TCHAR(Prefabs[int(Shot.Model)].name);
            if(Frame==0)
            {
                const auto& Homes=TownPlan::Settlements().Lots();
                double Best=-1.e20;
                for(const auto& Site:Homes)
                {
                    if(Site.model!=Shot.Model) continue;
                    const auto Street=Nearest(Site.position);
                    const Point F{std::cos(Site.heading),std::sin(Site.heading)};
                    const double Facing=F.normal().dot(Site.position-Street.centre)/Street.distance;
                    const double MinRange=std::max(30.,Shot.Height*Site.sz*1.87);
                    const double Range=std::max(Limit(Street.distance,31.,41.),MinRange);
                    for(double Angle:{-.367,.361,-.154,.194})
                    {
                        const Point D=F*Angle*Range-F.normal()*Range;
                        const Point Eye=Site.position+D;
                        const double H=Site.height+2.6+Shot.Height*(Shot.Model==WaterTank ? .59 : .206);
                        double Cost=std::abs(Street.distance-Range)*.099+
                            std::abs(Site.height-Surface(Street.centre,Street.main()))*.05;
                        // Avoid placing the camera inside a neighbouring block.
                        for(const auto& Neighbour:Homes)
                        {
                            if(&Site==&Neighbour) continue;
                            const Point V=Neighbour.position-Site.position;
                            const double T=Limit(V.dot(D)/D.dot(D),0.,1.);
                            const double Radius=PlotSize(Neighbour.model);
                            const double Distance=(V-D*T).length();
                            if(Distance<Radius) Cost+=35.+Radius-Distance;
                        }
                        for(int I=1;I<=8;++I)
                        {
                            const auto Q=Site.position+D*(I/8.);
                            if(Ground(Q)>H-1.6) Cost+=19.;
                        }
                        const double Score=Facing*13.-Cost+std::abs(Angle)*4.;
                        if(Score<Best) continue;
                        Best=Score;
                        ShotEye=FVector(Eye.x,Eye.y,std::max(H,Ground(Eye)+2.1))*100;
                        ShotTarget=FVector(Site.position.x,Site.position.y,Site.height+Shot.Height*Site.sz*.473)*100;
                        ShotFov=Shot.Lens;
                    }
                }
                if(Best<-1.e19)
                {
                    UE_LOG(LogTemp,Error,TEXT("RivWay gallery FAIL | no subject"));
                    FPlatformMisc::RequestExit(false);
                    return;
                }
            }
        }
        else if(Step==Num)
        {
            Label=TEXT("Village");
            View({0,0},{1,0},true,{28,2,2.1},{-50,6,4.53},68);
        }
        else
        {
            Label=TEXT("Skyline");
            View(CityHub,{1,0},true,{-240,-7,28},{50,13,33.3},74);
        }
    }
    else if(Reel==TEXT("Trees") || Reel==TEXT("Twigs") || Reel==TEXT("Leaves") ||
            Reel==TEXT("GroundCover") || Reel==TEXT("Boulders") || Reel==TEXT("Cuttings"))
    {
        // Photograph actual instances on a road edge. The camera takes the
        // uphill or sun-facing side where practical. This also catches
        // wrongly scaled assets, missing LODs and exposed roots in situ.
        using enum Prefab;
        const bool Foliage=Reel==TEXT("Leaves");
        const bool Detail=Foliage || Reel==TEXT("Twigs");
        const bool Grass=Reel==TEXT("GroundCover");
        const bool Edge=Reel==TEXT("Cuttings");
        const bool Stone=Edge || Reel==TEXT("Boulders");
        const int Index=int(Grass ? BentGrass : Edge ? WBeam : Stone ? Granite : Fir)+Step;
        if(Index>int(Grass ? Fireweed : Edge ? LavaRock : Stone ? MossPatch : Palm)) { End(); return; }
        const FName Tag(ANSI_TO_TCHAR(Prefabs[Index].name));
        Label=Reel+TEXT("_")+Tag.ToString();
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            double Best=1.e20;
            for(TActorIterator<ARivPad> It(Car.GetWorld());It;++It)
            {
                TArray<UInstancedStaticMeshComponent*> Sets;
                It->GetComponents(Sets);
                TArray<UInstancedStaticMeshComponent*> Outcrops;
                TArray<UInstancedStaticMeshComponent*> Trees;
                if(!Detail && !Stone && !Grass)
                    for(auto* Group:Sets)
                        for(int TreeId=int(Fir);TreeId<=int(Palm);++TreeId)
                            if(Group->GetStaticMesh() && Group->ComponentHasTag(FName(ANSI_TO_TCHAR(Prefabs[TreeId].name))))
                            {
                                Trees.Add(Group);
                                break;
                            }
                if(!Stone && !Grass)
                    for(auto* Group:Sets)
                        for(auto Id:{SlateCut,SandCut,PaleCut,BasaltCut,Schist,Fold,Chalk,Gneiss,Mesa,
                                      DuneRock,Banded,LavaRock,Scree,RedScree,ShaleScree,
                                      Granite,Basalt,Limestone,RedRock,Shale,Quartz,MossStone,Sandstone})
                            if(Group->GetStaticMesh() && Group->ComponentHasTag(FName(ANSI_TO_TCHAR(Prefabs[int(Id)].name))))
                            {
                                Outcrops.Add(Group);
                                break;
                            }
                for(auto* Set:Sets)
                {
                    if(!Set->ComponentHasTag(Tag) || !Set->GetStaticMesh()) continue;
                    const auto Bounds=Set->GetStaticMesh()->GetBoundingBox();
                    const double Height=Bounds.Max.Z*.01;
                    const int Limit=FMath::Min(1600,Set->GetInstanceCount());
                    for(int I=0;I<Limit;++I)
                    {
                        FTransform Pose;
                        if(!Set->GetInstanceTransform(I,Pose,true)) continue;
                        const FVector Pivot=Pose.GetLocation()*.01;
                        auto P=Point{Pivot.X,Pivot.Y};
                        const auto Road=Nearest(P);
                        if(!Stone && !Grass && (Road.segment->bridge() || Road.segment->tunnel())) continue;
                        const Point Out=(P-Road.centre)*(1./FMath::Max(.001,Road.distance));
                        const Point Sunward{.64,-.77};
                        const double H=Height*Pose.GetScale3D().Z;
                        const double Grade=SampleGround(P).grade.length();
                        const double Offset=Road.distance-Road.halfWidth-MarginAt(Road,P);
                        const bool Clear=!(Grass || Stone) ||
                            (Offset>3.6 && Street::CanPlant(*Road.segment,P-Out*2.2,1.51));
                        const bool Wall=Edge && Index>=int(Schist);
                        const bool Escarpment=EdgeOf(*Road.segment,1).kind==Margin::Kind::Cliff ||
                                              EdgeOf(*Road.segment,-1).kind==Margin::Kind::Cliff;
                        const double Cost=FMath::Abs(Offset-(Grass ? 6.2 : Stone ? 4.2 : 9.))
                            +12.*Grade+7.1*(1.-Out.dot(Sunward))+FMath::Abs(H-Height)*.37
                            +(Clear ? 0. : 4.8)+(Grass && Road.segment->route==0 ? 11. : 0.)
                            +(!Grass && !Stone && Escarpment ? 45. : 0.)
                            +(Edge ? FMath::Abs(1.-Pose.GetScale3D().X)*4. : 0.)
                            +(Stone && H<2. ? FMath::Max(0.,Ground(P)-Pivot.Z)*18. : 0.);
                        if(Cost>=Best) continue;
                        const bool Twig=Detail && (Foliage || Step%2==0 || Index==int(Spruce) ||
                                                   Index==int(Larch) || Index==int(Willow));
                        const double Canopy=Botany::Radius(Prefab(Index)).leaves*Pose.GetScale3D().X;
                        double Focus=Twig ? .65*H : Detail ? 1.69 : .472*H;
                        double Range=Twig ? FMath::Max(6.6,Canopy+1.79) : Detail ? 2.85 : 1.592*H;
                        double Rise=Twig ? -.91 : Detail ? -.21 : -.105*H;
                        auto Normal=Out;
                        FVector Anchor=Pivot;
                        if(Foliage)
                        {
                            Focus=Index==int(Palm) ? .88*H : Index>=int(Oak) ? .687*H : .571*H;
                            Range=Canopy*1.08+.516;
                            Rise=.382;
                        }
                        if(Grass || Stone)
                        {
                            const auto Box=Bounds.TransformBy(Pose);
                            const auto Span=Box.GetSize()*.01;
                            const double Width=FMath::Max(Span.X,Span.Y);
                            Anchor=Box.GetCenter()*.01;
                            Focus=FMath::Max(0.,Pivot.Z+H*.309-Anchor.Z);
                            Range=FMath::Max(.829*Width,H*1.3);
                            Rise=(Stone ? .496 : .411)*Range;
                            if(Edge)
                            {
                                const bool Small=Index<=int(SlateWall);
                                Range=Wall ? FMath::Min(22.,.911*Width) : Small ? FMath::Clamp(.463*Width,1.92,6.) : 8.7;
                                Focus=Wall ? .176*H : .128;
                                Rise=Wall ? -.174*H : Small ? .864 : 1.411;
                                Anchor=Wall ? Pivot : Box.GetCenter()*.01;
                            }
                            Normal=Stone && (Width>8. || Edge) ?
                                Point{Pose.GetUnitAxis(EAxis::Y).X,Pose.GetUnitAxis(EAxis::Y).Y} : Out;
                        }
                        if(!Grass && !Stone && !Detail)
                            Rise=.085*H;
                        if(Edge) Normal=Normal*.938+Normal.normal()*.346;
                        const FVector Aim=Anchor+FVector(0,0,Focus);
                        const FVector Eye=Aim+FVector(-Range*Normal.x,-Range*Normal.y,Rise);
                        // A tree on the river bank can have the same planar
                        // coordinates as a high bridge approach. Keep the
                        // entire viewing ray clear of embankments and decks.
                        bool Hidden=false;
                        for(int K=0;K<=8 && !Hidden;++K)
                        {
                            const FVector V=Eye+(Aim-Eye)*(.105*K);
                            const Point XY{V.X,V.Y};
                            const auto Hit=Nearest(XY);
                            // A lens examining bark at 1.48 m cannot clear
                            // the 2.17 m guard used by the higher canopy shots.
                            const double Clearance=Grass ? .076 : Stone ? .12 : Detail && !Twig ? .51 : 2.171;
                            const bool Near=Hit.distance<Hit.halfWidth+MarginAt(Hit,XY)+(Grass || Stone ? 3. : 14.);
                            Hidden=V.Z<Ground(XY)+Clearance ||
                                (Near && V.Z<Surface(XY,Hit.main())+Clearance);
                        }
                        // Cliff meshes sit above the survey surface. Reject
                        // cameras and sight lines buried inside those rocks.
                        for(auto* Rocks:Outcrops)
                        {
                            if(Hidden) break;
                            const FVector A=Eye*100.,B=(Eye*.064+Aim*.936)*100.;
                            for(int Instance:Rocks->GetInstancesOverlappingSphere((A+B)*.5,float((B-A).Size()*.5+25.),true))
                            {
                                FTransform Transform;
                                if(!Rocks->GetInstanceTransform(Instance,Transform,true)) continue;
                                const auto Box=Rocks->GetStaticMesh()->GetBoundingBox().ExpandBy(12.);
                                const auto Start=Transform.InverseTransformPosition(A);
                                const auto Finish=Transform.InverseTransformPosition(B);
                                if(FMath::LineBoxIntersection(Box,Start,Finish,Finish-Start))
                                {
                                    Hidden=true;
                                    break;
                                }
                            }
                        }
                        // Keep the lens out of a neighbouring crown. A
                        // branch next to the camera can obscure a whole
                        // grove even if its trunk is behind the camera.
                        for(auto* Grove:Trees)
                        {
                            if(Hidden) break;
                            for(int Neighbor:Grove->GetInstancesOverlappingSphere(Eye*100.,710.f,true))
                            {
                                if(Set==Grove && Neighbor==I) continue;
                                FTransform PoseAtEye;
                                if(!Grove->GetInstanceTransform(Neighbor,PoseAtEye,true)) continue;
                                const auto Box=Grove->GetStaticMesh()->GetBoundingBox().ExpandBy(74.);
                                const auto Start=PoseAtEye.InverseTransformPosition(Eye*100.);
                                const auto Finish=PoseAtEye.InverseTransformPosition((Eye*.707+Aim*.293)*100.);
                                if(Box.IsInsideOrOn(Start) || FMath::LineBoxIntersection(Box,Start,Finish,Finish-Start))
                                {
                                    Hidden=true;
                                    break;
                                }
                            }
                        }
                        if(Hidden && Best<1.e19) continue;
                        Best=Cost+(Hidden ? 1.e18 : 0.);
                        ShotTarget=Aim*100.;
                        ShotEye=Eye*100.;
                        ShotFov=Grass || Stone ? 73. : Foliage ? 34. : Detail ? 51. : 68.;
                    }
                }
            }
            if(Best>=1.e19) { UE_LOG(LogTemp,Error,TEXT("RivWay gallery FAIL | %s"),*Label); End(); return; }
        }
    }
    else if(Reel==TEXT("Bluffs"))
    {
        // Select real hillside ledges rather than repeating the roadside
        // mesh on a flat studio floor. Look back along the bedding plane
        // and then along its toe, at the exact same world-space point.
        if(Step>=8) { End(); return; }
        const auto Id=Prefab(int(Prefab::SlateCut)+Step/2);
        const bool Face=(Step%2)==0;
        const FName Tag(ANSI_TO_TCHAR(Prefabs[int(Id)].name));
        Label=(Face ? TEXT("Scarp_") : TEXT("Beds_"))+Tag.ToString();
        if(Frame==0)
        {
            if(!Step) { Launch(Car,0); Run.bots={}; }
            double Best=-1.e19;
            for(TActorIterator<ARivPad> It(Car.GetWorld());It;++It)
            {
                TArray<UInstancedStaticMeshComponent*> Sets;
                It->GetComponents(Sets);
                for(auto* Set:Sets)
                {
                    if(!Set->ComponentHasTag(Tag)) continue;
                    for(int I=0;I<Set->GetInstanceCount();++I)
                    {
                        FTransform T;
                        if(!Set->GetInstanceTransform(I,T,true)) continue;
                        const FVector Org=T.GetLocation()*.01;
                        const FVector Along=T.GetUnitAxis(EAxis::X),Up=T.GetUnitAxis(EAxis::Y);
                        const auto Size=T.GetScale3D();
                        const Point P{Org.X,Org.Y},N{Up.X,Up.Y};
                        const double Height=Org.Z+8.2*Size.Z-Ground(P+N*(Size.Y*2.5));
                        if(Height<7.3 || Size.Z<1.753 || Nearest(P).distance<85.) continue;
                        const double Sun=Point{.643,-.766}.dot(N);
                        const double Grade=SampleGround(P).grade.dot(N);
                        if(Grade<.76) continue;
                        const double Score=Sun*12.+Height*.516+Grade*3.-FMath::Abs(Size.X-2.8)*4.;
                        if(Score<=Best) continue;
                        const FVector Target=Org+FVector(0,0,Size.Z*4.224)+Up*(1.515*Size.Y);
                        FVector Eye=Target-Up*(Size.Y*(Face ? 27.3 : 5.911));
                        Eye+=Along*(Size.X*(Face ? 9. : -10.1));
                        Eye.Z+=Size.Z*(Face ? 7. : -1.22);
                        if(Eye.Z<Ground({Eye.X,Eye.Y})+3.) continue;
                        Best=Score;
                        ShotEye=Eye*100.;
                        ShotTarget=Target*100.;
                    }
                }
            }
            if(Best< -1.e16) { UE_LOG(LogTemp,Error,TEXT("RivWay gallery FAIL | no %s"),*Label); End(); return; }
            ShotFov=Face ? 57. : 59.;
        }
    }
    else if(Reel==TEXT("Crowns") || Reel==TEXT("Passing"))
    {
        if(Step>=RivCrownReview::Views) { End(); return; }
        Label=FString::Printf(TEXT("%s%d_%02d"),*Reel,GraphicsMode(),Step);
        if(!ReplayFrame)
        {
            Launch(Car,0);
            Run.bots={};
            if(!RivCrownReview::Plant(Car.GetWorld()))
            {
                UE_LOG(LogTemp,Error,TEXT("RivWay gallery FAIL | missing canopy specimens"));
                End();
                return;
            }
        }
        RivCrownReview::Lens(Step,Frame,Hold,Reel==TEXT("Passing"),ShotEye,ShotTarget,ShotFov);
    }
    else if(Reel==TEXT("RoadViews") || Reel==TEXT("Quality") || Reel==TEXT("Rolling") || Reel==TEXT("Traverse") ||
            Reel==TEXT("Cabins") || Reel==TEXT("FleetChase"))
    {
        // The first four camera stations were surveyed from the roads and
        // north bearings on the driver's minimap. Keep the same tyre patch
        // and lens for all four detail levels.
        struct RoadView { const TCHAR* Name; Point Coord; double Heading; int Model; };
        const RoadView Views[]={
            {TEXT("Fork"),{553.9769,408.1875},1.062458,3},
            {TEXT("RedCut"),{583.1536,352.9819},2.624142,3},
            {TEXT("FirShoulder"),{104.6357,474.6188},1.023671,9},
            {TEXT("ChalkBank"),{242.8172,491.2586},2.504713,9},
            {TEXT("Meadow"),{1171,563},10.,1},
            {TEXT("Conifers"),{316,654},-10.,2},
            {TEXT("Highway"),{1088,196},10.,7},
            {TEXT("Estuary"),{772,756},-10.,0}
        };
        constexpr int Count=int(std::size(Views));
        const bool Compare=Reel==TEXT("Quality");
        const bool Traverse=Reel==TEXT("Traverse");
        const bool Cabin=Reel==TEXT("Cabins");
        const bool FleetChase=Reel==TEXT("FleetChase");
        const bool PerCar=Cabin || FleetChase;
        constexpr int Samples=40;
        if(Step>=(PerCar ? CarCount : Traverse ? Count+Samples : Count*(Compare ? Graphics::Count : 1))) { End(); return; }
        auto V=Views[Step%Count];
        const int Level=Compare ? Step/Count : GraphicsMode();
        const bool Moving=Reel==TEXT("Rolling") || Traverse || FleetChase;
        Label=FString::Printf(TEXT("%s%d_%s"),Traverse ? TEXT("Traffic") : Moving ? TEXT("Rolling") : TEXT("View"),Level,V.Name);
        if(PerCar)
        {
            V.Model=Step;
            Label=FString(Cabin ? TEXT("Cabin_") : TEXT("Chase_"))+ANSI_TO_TCHAR(Fleet[Step].mesh);
        }
        if(Traverse && Step>=Count)
        {
            const int ViewIndex=Step-Count;
            const auto& Track=Roads();
            const auto& Road=Track[(2*ViewIndex+1)*Track.size()/(2*Samples)];
            V.Coord=Plan((Road.a+Road.b)*.5);
            V.Heading=ViewIndex%2 ? -10. : 10.;
            V.Model=ViewIndex%ModelsPerCareer;
            Label=FString::Printf(TEXT("Route%d_%02d"),Level,ViewIndex);
        }
        if(Frame==0)
        {
            auto& P=Run.profile;
            if(Compare) { Display.SelectProfile(P.settings.graphics,Level); ApplyRendering(); }
            P.ChangeCareer(RivWay::InGarage(true,V.Model));
            P.selected=V.Model;
            P.Current().owned=true;
            P.Current().paint=Fleet[V.Model].paint;
            Launch(Car,0);
            Run.bots={};
            Point At=MapPosition(V.Coord.x,V.Coord.y);
            const auto S=Nearest(At);
            const bool Along=std::abs(V.Heading)>Pi;
            const Point D=Along ? S.dir*(V.Heading>0 ? 1. : -1.) :
                                      Point{std::cos(V.Heading),std::sin(V.Heading)};
            if(Along) At=S.centre+D.normal()*2.3;
            Car.State={At.x,At.y,D.heading()};
            if(Cabin) Car.State.speed=32.;
            Car.State.mainRoad=S.main();
            const double Pitch=std::atan(Gradient(At,S.main()).dot(D))-6.6*Pi/180.;
            const FVector Aim(D.x*std::cos(Pitch),D.y*std::cos(Pitch),std::sin(Pitch));
            ShotTarget=FVector(At.x,At.y,Surface(At,S.main())+.98)*100.;
            ShotEye=ShotTarget-Aim*616.;
            ShotFov=74.;
            UE_LOG(LogTemp,Display,TEXT("RivWay detail frame %s error=%.3f heading=%.4f"),*Label,S.distance,D.heading());
        }
        if(Moving)
        {
            // Repeat exactly the same road samples on every GPU, with the
            // normal chase lens, Nanite streaming and water reflections.
            const auto Station=Nearest(MapPosition(V.Coord.x,V.Coord.y));
            const auto Heading=std::abs(V.Heading)>Pi ? Station.dir.heading()+(V.Heading<0 ? Pi : 0.) : V.Heading;
            auto CameraLane=Lane::From(Station,Heading);
            // Drive the whole roster through the same surveyed stations as
            // the cabin reel, at 32 m/s in the 60 Hz inspection timeline.
            const double Travel=FleetChase ? 32.*Hold/60. : Traverse ? 1.08*Hold : 206.;
            CameraLane.Advance(Travel*(double(Frame)/Hold-.639));
            auto Ahead=CameraLane,Behind=CameraLane;
            Ahead.Advance(7.);
            Behind.Advance(-7.);
            const auto At=CameraLane.At(2.3);
            const auto Track=Ahead.At(2.3)-Behind.At(2.3);
            const Point D=Track*(1./std::max(.001,Track.length()));
            Car.State={At.x,At.y,D.heading()};
            Car.State.mainRoad=CameraLane.Road().main();
            Car.State.RollWheels(Travel*double(Frame)/Hold,RollingRadius(V.Model));
            if(FleetChase) Car.State.speed=32.;
            if(Traverse)
            {
                // Keep the lens path deterministic while exercising the real
                // HUD, traffic planner and bot models in an isolated review.
                Car.State.speed=64.8;
                if(Frame==0)
                {
                    Run.Begin(0,Car.State,true);
                    UE_LOG(LogTemp,Display,TEXT("RivWay traverse %s x=%.2f y=%.2f model=%d"),
                        *Label,V.Coord.x,V.Coord.y,V.Model);
                }
                auto TestBody=Car.State;
                Run.Drive(TestBody,1./60.,1,0.,false,false,Run.profile.Specs().tune);
            }
            const double Slope=(Surface(Ahead.At(2.3),Ahead.Road().main())-
                                Surface(Behind.At(2.3),Behind.Road().main()))/14.;
            const double Pitch=std::atan(Slope)-6.6*Pi/180.;
            ShotTarget=FVector(At.x,At.y,Surface(At,Car.State.mainRoad)+.98)*100.;
            ShotEye=ShotTarget-FVector(D.x*std::cos(Pitch),D.y*std::cos(Pitch),std::sin(Pitch))*616.;
            ShotFov=74.;
        }
    }
    else if(Reel==TEXT("Rural"))
    {
        using enum Prefab;
        // Each lens uses a real placement, at its surveyed scale and
        // orientation. Close lenses reveal seams at the foot of a wall.
        struct Shot { Prefab Model; FVector Eye,Aim; double Fov; Point Near; };
        const Shot Shots[]={
            {WindPump,{9.,-19.,5.9},{0.,0.,5.74},65.,{5472.,-846.}},
            {WindPump,{3.,-5.2,11.23},{0.,-.53,10.55},69.,{5472.,-846.}},
            {FieldWall,{-3.82,-4.78,1.86},{.2,0.,.53},67.,{5527.,-1297.}},
            {FieldWall,{17.,-26.,6.48},{0.,0.,.56},79.,{3280.,-802.}},
            {GrapeTrellis,{-3.71,-2.47,1.46},{-.91,0.,1.16},66.,{4661.,-113.}},
            {GrapeTrellis,{21.,-14.,9.6},{1.,0.,1.17},79.,{4661.,-113.}},
            {HayRoll,{2.38,-1.58,1.1},{.1,0.,.74},64.,{5863.,-1731.}},
            {HayRoll,{36.,-21.,7.84},{-.6,0.,.82},76.,{5507.,-1517.}},
            {JoshuaTree,{8.06,-9.61,1.91},{0.,0.,3.76},68.,{6038.,-6346.}},
            {JoshuaTree,{-2.21,-4.05,5.77},{0.,0.,5.15},58.,{4053.,-7098.}},
            {SilverSnag,{-8.,-16.31,5.58},{0.,0.,4.33},65.,{-1815.,-5507.}},
            {Saguaro,{-4.71,-8.58,2.7},{0.,0.,3.52},65.,{3539.,-5518.}},
            {BarrelCactus,{1.23,-1.39,.96},{0.,0.,.34},58.,{6782.,-6388.}},
            {PricklyPear,{-1.72,-1.49,1.29},{0.,0.,.58},62.,{-1961.,-5164.}},
            {Ocotillo,{1.13,-3.54,1.36},{0.,0.,1.08},62.,{1761.,-6147.}},
            {GrapeTrellis,{-42.,14.,26.1},{0.,0.,1.7},71.,{6312.,-1814.}}
        };
        if(Step>=int(std::size(Shots))) { End(); return; }
        const auto& D=Shots[Step];
        Label=FString::Printf(TEXT("Rural%02d_%hs"),Step,Prefabs[int(D.Model)].name);
        if(!Frame)
        {
            Launch(Car,0); Run.bots={};
            double Best=1.e20;
            const FName Key(ANSI_TO_TCHAR(Prefabs[int(D.Model)].name));
            for(TActorIterator<ARivPad> It(Car.GetWorld());It;++It)
            {
                TArray<UInstancedStaticMeshComponent*> Sets;
                It->GetComponents(Sets);
                for(auto* Set:Sets)
                {
                    if(!Set->ComponentHasTag(Key) || !Set->GetStaticMesh()) continue;
                    for(int I=0;I<Set->GetInstanceCount();++I)
                    {
                        FTransform T;
                        if(!Set->GetInstanceTransform(I,T,true)) continue;
                        const auto XY=T.GetLocation()*.01;
                        const Point P{XY.X,XY.Y};
                        double Cost=(P-D.Near).length()+std::abs(T.GetScale3D().Z-1.)*1471.;
                        if(Cost>=Best) continue;
                        const auto Eye=T.TransformPosition(D.Eye*100.);
                        const auto Aim=T.TransformPosition(D.Aim*100.);
                        for(int K=0;K<10;++K)
                        {
                            const auto Q=FMath::Lerp(Eye,Aim,.099*K)*.01;
                            if(Q.Z<Ground({Q.X,Q.Y})+.266) { Cost+=4440.; break; }
                        }
                        if(Cost>=Best) continue;
                        Best=Cost; ShotEye=Eye; ShotTarget=Aim; ShotFov=D.Fov;
                    }
                }
            }
            if(Best>=1.e19) { UE_LOG(LogTemp,Error,TEXT("RivWay gallery FAIL | %s"),*Label); End(); return; }
        }
    }
    else if(Reel==TEXT("CoastMerge"))
    {
        // Inspect the steel bend, the opposite sea wall and the full fork.
        struct FMergeView { const TCHAR* Name; FVector Eye,Aim; double Fov; };
        const FMergeView Views[]={
            {TEXT("CoastMergeRail"),{-4,-17,2.1},{11.5,-3,.55},72.},
            {TEXT("CoastMergeWall"),{3,15,2.1},{-12,2,.55},72.},
            {TEXT("CoastMergeFork"),{0,12,59},{0,-13,0},76.}
        };
        if(Step>=int(std::size(Views))) { End(); return; }
        const auto& Shot=Views[Step];
        Label=Shot.Name;
        if(!Frame) { Launch(Car,0); Run.bots={}; }
        View(SouthCoastMerge,{1,0},false,Shot.Eye,Shot.Aim,Shot.Fov);
    }
    else if(Reel==TEXT("Forks"))
    {
        // Both sides of the four interchange splays. Look back along
        // the cut edge where the wide shoulder meets a narrower ramp.
        constexpr Point Joints[]={{3047.5,-6083.5},{4266.5,-6083.5},{3657.,-5474.},{3657.,-6693.}};
        constexpr Point Approach[]={{1.,0.},{-1.,0.},{0.,-1.},{0.,1.}};
        if(Step>=int(std::size(Joints))*2) { End(); return; }
        Label=FString::Printf(TEXT("Fork%02d"),Step);
        if(!Frame)
        {
            Launch(Car,0); Run.bots={};
            const auto C=Joints[Step/2],D=Approach[Step/2],N=D.normal()*(Step%2 ? -1. : 1.);
            const auto P=C+N*15.,A=C+D*13.+N*25.;
            ShotEye=100.*FVector(A.x,A.y,FMath::Max(Ground(A)+7.5,Surface(C,true)+5.));
            ShotTarget=100.*FVector(P.x,P.y,Surface(C,true)-.84);
            ShotFov=62.;
        }
    }
    else if(Reel==TEXT("Gaps"))
    {
        // Worst uncovered distances from DiversityTests. Include an
        // oblique view of the margins beyond the city and dry sand flats.
        constexpr Point Locations[]={{4152,-888},{2984,-3128},{3320,-120},{-6632,-3976},
            {-40,-6664},{3064,-6072},{4040,56},{7784,-152},{856,-152},{-6968,-4856},
            {-3992,-7352},{-5496,-4056},{1240,-2040},{-3578,-5928},{4050,-6090},
            {4820,-5230},{6954,-6282},{2227,-6550}};
        if(Step>=int(std::size(Locations))) { End(); return; }
        const auto P=Locations[Step];
        Label=FString::Printf(TEXT("Gaps%02d"),Step);
        if(!Frame)
        {
            Launch(Car,0); Run.bots={};
            const auto G=SampleGround(P);
            const auto D=G.grade.length()>.09 ? G.grade*(1./G.grade.length()) :
                Point{std::cos(Step*2.107),std::sin(Step*2.107)};
            const auto A=P-D*49.+D.normal()*9.;
            double Height=FMath::Max3(Ground(A)+14.,Ground((A+P)*.5)+8.,G.height+6.);
            for(const auto& Lot:TownPlan::Settlements().Lots())
            {
                const Point V=P-A;
                const double T=Limit((Lot.position-A).dot(V)/V.dot(V),0.,1.);
                if((Lot.position-(A+V*T)).length()>PlotSize(Lot.model)) continue;
                if(T<.68) Height=FMath::Max(Height,G.height+(Lot.height+25.-G.height)/(1.-T));
            }
            for(int I=1;I<24;++I)
            {
                const double T=I/24.;
                Height=FMath::Max(Height,G.height+(Ground(A+(P-A)*T)+1.9*(1.-T)-G.height)/(1.-T));
            }
            // Clear the taller rock formations on steep walls. Ground
            // samples alone do not include the visible face of the ledge.
            const double Talus=41.*Smooth((G.grade.length()-1.1)/.35);
            ShotEye=100.*FVector(A.x,A.y,Height+Talus);
            ShotTarget=100.*FVector(P.x,P.y,G.height+.71+Talus*.35);
            ShotFov=79.;
        }
    }
    else if(Reel==TEXT("Plots"))
    {
        // Actual field locations, well clear of the race surface. The last
        // four stations are on the steeper planted shoulder itself.
        struct Habitat { const TCHAR* Name; Point Soil; double Angle; };
        const Habitat Stations[]={
            {TEXT("Meadow"),{-1178.08,-1688.48},-.6},
            {TEXT("Forest"),{-5578.08,-40.48},-1.24},
            {TEXT("Alpine"),{-4762.08,-4408.48},2.8},
            {TEXT("Snow"),{-4826.08,-5624.48},1.728},
            {TEXT("Scree"),{-4586.08,-4248.48},-1.78},
            {TEXT("Reeds"),{-3578.08,-5928.48},1.39},
            {TEXT("Strand"),{2085.92,1479.52},-.932},
            {TEXT("Orchard"),{3557.92,-1016.48},.628},
            {TEXT("Barley"),{5557.92,-1256.48},-.41},
            {TEXT("Badlands"),{-2090.08,-4456.48},-.189},
            {TEXT("Sand"),{3733.92,-5384.48},-.299},
            {TEXT("Common"),{3221.92,-5832.48},.884},
            {TEXT("Verge"),{-5913.0254,-1987.0309},-1.617},
            {TEXT("Gravel"),{-936.6417,-3945.5428},-2.246},
            {TEXT("Roadcut"),{-6060.6458,-2694.8128},-2.079},
            {TEXT("Saltgrass"),{-1518.0607,760.9939},-2.006}
        };
        if(Step>=int(std::size(Stations))) { End(); return; }
        const auto& Site=Stations[Step];
        Label=FString::Printf(TEXT("Plot%d_%s"),GraphicsMode(),Site.Name);
        if(Frame==0)
        {
            Launch(Car,0);
            Run.bots={};
            const auto P=Site.Soil;
            const auto Lane=Nearest(P);
            const bool Edge=Step>=12;
            const auto F=Edge ? Lane.dir.normal()*((P-Lane.centre).dot(Lane.dir.normal())>0. ? 1. : -1.) :
                                Point{std::cos(Site.Angle),std::sin(Site.Angle)};
            const auto Eye=P-F*(Edge ? 3.94 : 5.24)+F.normal()*(Edge ? 1.86 : 1.233);
            double Z=Ground(P),Height=Ground(Eye)+(Step==1 || Step==8 ? 2.45 : 1.69);
            if(Edge)
            {
                Z=BankSurface(*Lane.segment,(P-Lane.centre).dot(Lane.dir.normal())>0 ? 1 : -1,P).height;
                Height=Surface(Eye,Lane.main())+2.51;
            }
            ShotTarget=FVector(P.x,P.y,Z+.322)*100.;
            ShotEye=FVector(Eye.x,Eye.y,Height)*100.;
            if(Step==1 || Step==8)
            {
                // Look for a clear sightline below the canopy. In thick
                // woodland move the lens and subject together around the
                // same plot. No instance is hidden from the render.
                TArray<UInstancedStaticMeshComponent*> Nearby;
                for(TActorIterator<ARivPad> It(Car.GetWorld());It;++It)
                    for(auto* Set:It->GetComponents())
                        if(auto* Stand=Cast<UInstancedStaticMeshComponent>(Set))
                            if(Stand->IsVisible() && Stand->GetStaticMesh() &&
                               Stand->ComponentHasTag(TEXT("IslandBreeze"))) Nearby.Add(Stand);
                int Best=MAX_int32;
                for(int I=0;I<74 && Best>0;++I)
                {
                    const double A=I*2.399963;
                    const Point D=F*std::cos(A)+F.normal()*std::sin(A);
                    const Point Goal=P+D.normal()*(I<17 ? 0. : .33*(I-17));
                    const Point Spot=Goal-D*(Step==1 ? 3.28 : 5.24)+D.normal()*.693;
                    const FVector Start=100.*FVector(Spot.x,Spot.y,Ground(Spot)+(Step==1 ? 1.54 : 2.45));
                    const FVector Target=100.*FVector(Goal.x,Goal.y,Ground(Goal)+.322);
                    const FVector RayEnd=Start*.13+Target*.87;
                    int Cost=0;
                    for(auto* Stand:Nearby)
                    {
                        const auto Box=Stand->GetStaticMesh()->GetBoundingBox().ExpandBy(49.);
                        for(int Id:Stand->GetInstancesOverlappingSphere(Start,478.f,true))
                        {
                            FTransform Pose;
                            if(!Stand->GetInstanceTransform(Id,Pose,true)) continue;
                            const FVector X=Pose.InverseTransformPosition(Start);
                            const FVector Y=Pose.InverseTransformPosition(RayEnd);
                            if(Box.IsInsideOrOn(X)) Cost+=8;
                            if(FMath::LineBoxIntersection(Box,X,Y,Y-X)) ++Cost;
                        }
                        if(Cost>=Best) break;
                    }
                    if(Cost<Best) { Best=Cost; ShotEye=Start; ShotTarget=Target; }
                }
            }
            ShotFov=67.;
        }
    }
    else if(Reel==TEXT("Grove"))
    {
        // These are the actual columns and rows in Survey with the
        // widest breaks between the old groves. Alternate road and
        // hillside lenses to catch bare road cuts and distant gaps.
        constexpr int GridCells[][2]={{7,8},{8,3},{8,7},{8,8},{8,9},{8,10},
                                      {9,5},{9,6},{9,7},{10,4},{10,5},{11,7}};
        if(Step>=int(std::size(GridCells))*2) { End(); return; }
        const auto& Cell=GridCells[Step/2];
        Label=FString::Printf(TEXT("Grove%02d_%02d_%02d"),Step,Cell[0],Cell[1]);
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            const Point P{(36.*Cell[0]-622.)*Grid,(64.*Cell[1]-608.)*Grid};
            const auto Site=Nearest(P);
            const auto F=Site.dir;
            const auto Side=F.normal()*((P-Site.centre).dot(F.normal())>=0. ? 1. : -1.);
            if(Step%2==0)
            {
                const auto Eye=P-Side*136.-F*57.;
                const double Z=FMath::Max3(Ground(Eye),Ground(P),Ground((Eye+P)*.5));
                ShotEye=FVector(Eye.x,Eye.y,Z+68.)*100.;
                ShotTarget=FVector(P.x,P.y,Ground(P)+10.)*100.;
                ShotFov=74.;
            }
            else
            {
                const auto Eye=Site.centre-Side*2.26;
                const auto Aim=Eye+F*34.7+Side*16.5;
                ShotEye=FVector(Eye.x,Eye.y,Surface(Eye,Site.main())+1.86)*100.;
                ShotTarget=FVector(Aim.x,Aim.y,Surface(Eye,Site.main())+2.34+
                    Gradient(Eye,Site.main()).dot(F)*26.)*100.;
                ShotFov=69.;
            }
        }
    }
    else if(Reel==TEXT("Ridges"))
    {
        // Review every cap from just above the canopy, plus the largest
        // measured clearings out in the fields and the eastern dunes.
        const auto& Tunnels=TunnelHills();
        const Point Clearings[]={{4152,-888},{7416,-3640},{-6632,-3976},{-2712,1784}};
        const int K=Step-int(Tunnels.size());
        if(K>=int(std::size(Clearings))) { End(); return; }
        Label=FString::Printf(TEXT("Ridge%02d"),Step);
        if(Frame==0)
        {
            Launch(Car,0);
            Run.bots={};
            const Point Site=K>=0 ? Clearings[K] :
                (Tunnels[Step].entrance+Tunnels[Step].exit)*.5;
            const Point Axis=K>=0 ? Point{1.,0.} : Tunnels[Step].exit-Tunnels[Step].entrance;
            const Point F=Axis*(1./Axis.length()),D=F.normal();
            const Point Viewpoint=K>=0 ? Site-D*18.-F*13. : Site-D*81.-F*128.;
            const double H=K>=0 ? Ground(Site) : TunnelCrest(Site);
            const double Above=K>=0 ? 6.3 : 72.;
            const double EyeZ=FMath::Max(Ground(Viewpoint),H)+Above;
            ShotEye=FVector(Viewpoint.x,Viewpoint.y,EyeZ)*100.;
            ShotTarget=FVector(Site.x,Site.y,H)*100.;
            ShotFov=K>=0 ? 76. : 79.;
        }
    }
    else if(Reel==TEXT("Inlets"))
    {
        // Both sides of the new decks, including the water-level view
        // under the bearings and the transition to the old roadbed.
        if(Step>=8) { End(); return; }
        Label=FString::Printf(TEXT("Inlet%02d"),Step);
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            const auto Pin=Step<4 ? River[4] : River[std::size(River)-1];
            const auto Crossing=Nearest(MapPosition(Pin.x,Pin.y));
            const auto Axis=Crossing.dir;
            const auto Across=Axis.normal();
            const Point Span=Crossing.centre;
            const int Lens=Step%4;
            const double Bank=Lens==0 ? -1. : 1.;
            const auto Eye=Lens==3 ? Span-Axis*72. :
                Span+Across*(Lens==2 ? -21. : Bank*56.)+Axis*(Lens==2 ? -7. : 19.);
            const auto Aim=Lens==2 ? Span+Across*26.+Axis*14. : Span;
            const double Water=RiverLevel(Span);
            const double Road=Surface(Span,Crossing.main());
            const double Top=Lens==3 ? Surface(Eye,Crossing.main())+4.5 :
                FMath::Max(RiverLevel(Eye),Ground(Eye))+(Lens==2 ? 2.1 : 7.2);
            const double Look=Lens==3 ? Road+1.4 : (Lens==2 ? Water+6. : .54*Road+.46*Water);
            ShotEye=FVector(Eye.x,Eye.y,Top)*100.;
            ShotTarget=FVector(Aim.x,Aim.y,Look)*100.;
            ShotFov=Lens==2 ? 82. : 72.;
        }
    }
    else if(Reel==TEXT("Banks"))
    {
        // Water-level companion to the aerial survey. Look obliquely
        // across the same transects that place gravel and root clusters.
        if(Step>=int(std::size(River))-1) { End(); return; }
        Label=FString::Printf(TEXT("Bank%02d"),Step);
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            const Point A=MapPosition(River[Step].x,River[Step].y);
            const Point B=MapPosition(River[Step+1].x,River[Step+1].y);
            const double Span=(B-A).length();
            const Point Flow=(B-A)*(1./Span);
            const Point Mid=A+Flow*(8.+21.*FMath::FloorToDouble((.5*Span-8.)/21.));
            const Point Side=Flow.normal()*(Step%2 ? -1. : 1.);
            Point Edge;
            if(!Shore::Strand(Shore::Water::Stream,Mid,Mid+Side*172.,Edge)) Edge=Mid+Side*43.;
            const double Range=Step%3==0 ? 51. : 19.;
            const auto Eye=Edge-Flow*Range-Side*(Range*.67);
            ShotEye=FVector(Eye.x,Eye.y,FMath::Max(Ground(Eye),RiverLevel(Eye))+.17*Range)*100.;
            ShotTarget=FVector(Edge.x,Edge.y,RiverLevel(Edge)+.074*Range)*100.;
            ShotFov=69.;
        }
    }
    else if(Reel==TEXT("Stream"))
    {
        // Inspect each bend, including the headwater, viaduct and mouth.
        if(Step>=int(std::size(River))) { End(); return; }
        Label=FString::Printf(TEXT("Stream%02d"),Step);
        if(!Frame)
        {
            Launch(Car,0);
            Run.bots={};
            const Point A=River[FMath::Max(0,Step-1)],B=River[FMath::Min(Step+1,int(std::size(River))-1)];
            const auto P=MapPosition(River[Step].x,River[Step].y);
            const auto F=(B-A)*(1./(B-A).length());
            const auto Eye=P-F*(Step ? 186. : 98.)+F.normal()*48.;
            ShotEye=FVector(Eye.x,Eye.y,FMath::Max(Ground(Eye),RiverLevel(P))+128.)*100.;
            ShotTarget=FVector(P.x,P.y,RiverLevel(P))*100.;
            ShotFov=75.;
        }
    }
    else if(Reel==TEXT("Survey"))
    {
        const auto& Sectors=IslandSurvey::Views();
        if(Step>=int(Sectors.size())) { End(); return; }
        const auto& Region=Sectors[Step];
        Label=FString::Printf(TEXT("Sector%03d_%02d_%02d"),Step,Region.Column(),Region.Row());
        if(Frame==0)
        {
            Launch(Car,0);
            Run.bots={};
            const auto P=Region.Centre();
            ShotEye=FVector(P.x-IslandSurvey::Inset,P.y,Region.top+IslandSurvey::Clearance)*100.;
            ShotTarget=FVector(P.x,P.y,Region.top)*100.;
            ShotFov=IslandSurvey::Lens;
        }
    }
    else if(Reel==TEXT("Nature"))
    {
        struct LandscapeShot { const TCHAR* Name; Point Map; int Side; FVector Eye,Target; double Lens; };
        const LandscapeShot Shots[]={
            {TEXT("Ridge"),{311,371},-1,{-28,-11,1.84},{57,4,3.8},69},
            {TEXT("HighPines"),{311,371},-1,{-6,-8,2.01},{18,18,6.2},72},
            {TEXT("Verge"),{327,659},1,{-1,1,.38},{2.1,2.6,.57},67},
            {TEXT("Woodland"),{316,654},1,{-7,-6,1.62},{9,15,4.6},72},
            {TEXT("Grass"),{1171,563},1,{-1.5,.93,.67},{5.92,2.01,.55},66},
            {TEXT("Arid"),{778,327},-1,{-18,-10,2.4},{14,16,3.9},71},
            {TEXT("LakeTrees"),{426,235},-1,{-8,-7,1.9},{7,16,4.2},72},
            {TEXT("Fields"),{1280,666},1,{-7,-6,1.63},{15,8,4.21},75},
            {TEXT("Valley"),{479,644},1,{-29,-15,44},{44,73,13},71},
            {TEXT("Foothills"),{562,564},-1,{-27,-8,2.4},{39,10,3.2},67},
            {TEXT("Coast"),{772,756},-1,{-39,-12,3.4},{24,6,4.8},73}
        };
        if(Step>=int(std::size(Shots))) { End(); return; }
        const auto& Shot=Shots[Step];
        Label=Shot.Name;
        auto hit=Nearest(MapPosition(Shot.Map.x,Shot.Map.y));
        if(Frame==0) { Launch(Car,0); Run.bots={}; }
        View(hit.centre+hit.dir.normal()*(Shot.Side*hit.halfWidth),hit.dir*Shot.Side,hit.main(),
             Shot.Eye,Shot.Target,Shot.Lens);
    }
    else
    {
        UE_LOG(LogTemp,Error,TEXT("RivWay gallery FAIL | unknown set"));
        FPlatformMisc::RequestExit(false);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("RivWayMeter")))
    {
        static FRivFrameMeter Meter;
        const int32 TickIndex=ReviewDriver && ReplaysRace() ? ReviewDriver->frame : -1;
        Meter.Record(Label,Frame,Hold,{TickIndex,int32(Run.cleared),Car.State.speed*3.6});
        if(Frame==Hold-6)
        {
            // Distinguish real tyre marks from the baked wear on a straight
            // pass, without enabling an input or physics trace in play.
            if(Reel==TEXT("Traverse"))
                UE_LOG(LogTemp,Display,TEXT("RivWay tread %s local=%d impact=%d phase=%d %s"),
                    *Label,int(Visuals->Skidding()),int(Run.crash.Active()),int(Run.phase),
                    *Visuals->TrailSummary());
            for(TActorIterator<ARivPad> Pad(Car.GetWorld());Pad;++Pad)
            {
                const float Now=Car.GetWorld()->GetTimeSeconds();
                TSet<const UPrimitiveComponent*> Far;
                TInlineComponentArray<URivSurfaceTile*> Patches(*Pad);
                int32 Near=0,Overlap=0,Linked=0;
                float Latest=0.f;
                for(const auto* Patch:Patches)
                {
                    const auto* Parent=Patch->GetLODParentPrimitive();
                    if(!Parent || !Parent->ComponentHasTag(TEXT("TerrainHLOD"))) continue;
                    const float P=Parent->GetLastRenderTimeOnScreen(),C=Patch->GetLastRenderTimeOnScreen();
                    ++Linked;
                    Latest=FMath::Max3(Latest,P,C);
                    if(C>0.f && Now-C<.125f) ++Near;
                    if(P<=0.f || Now-P>=.125f) continue;
                    Far.Add(Parent);
                    if(P==C) ++Overlap;
                }
                UE_LOG(LogTemp,Display,TEXT("RivWay terrain draw %s children=%d parents=%d overlaps=%d linked=%d clock=%.3f recent=%.3f"),
                    *Label,Near,Far.Num(),Overlap,Linked,Now,Latest);
            }
        }
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("RivWayGPULog")))
    {
        int32 At=50;
        FParse::Value(FCommandLine::Get(),TEXT("RivWayGPUAt="),At);
        if(Frame==FMath::Clamp(At,1,97)*Hold/100) FRivFrameMeter::Detail(Car.GetWorld(),Label);
    }
    const bool WheelStart=Reel==TEXT("WheelAudit") && Frame==Hold-26 &&
        FParse::Param(FCommandLine::Get(),TEXT("RivWayWheelPair"));
    int32 Burst=0;
    FParse::Value(FCommandLine::Get(),TEXT("RivWayBurst="),Burst);
    // Six seconds for the lead-in, both hits, the cut and the return to driving.
    const int MaxBurst=Label==TEXT("Rejoined") ? 360 : 120;
    Burst=FMath::Clamp(Burst,0,FMath::Min(MaxBurst,Hold-6));
    const int Gap=Hold-6-Frame;
    if(WheelStart || Gap==0 || (Gap>0 && Gap<Burst))
    {
        const FString Root=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots/Gallery"));
        IFileManager::Get().MakeDirectory(*Root,true);
        const auto Shot=WheelStart ? Label+TEXT("_Start") : Gap ? FString::Printf(TEXT("%s_b%03d"),*Label,Gap) : Label;
        if(Burst)
            UE_LOG(LogTemp,Display,TEXT("RivWay burst %s frame=%u kmh=%.2f"),*Shot,GFrameNumber,Car.State.speed*3.6);
        FScreenshotRequest::RequestScreenshot(Root/(Shot+TEXT(".png")),false,false);
    }
    ++ReplayFrame;
}
