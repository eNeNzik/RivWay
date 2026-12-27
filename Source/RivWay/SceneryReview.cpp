#include "RoadGame.h"
#include "PadGameMode.h"
#include "Scenery.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"

// Fixed views of actual gameplay geometry for art regression checks. As with
// Showcase, this mode never loads a driver's save or opens a Steam session.
void FRivGame::InspectScenery(APadCar& Car)
{
    using namespace RivWay;
    constexpr int Hold=48;
    const int Step=ReplayFrame/Hold,Frame=ReplayFrame%Hold;
    FString Label;
    auto End=[&] {
        UE_LOG(LogTemp,Display,TEXT("RivWay gallery %s PASS | views=%d"),*Gallery,Step);
        FPlatformMisc::RequestExit(false);
    };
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
    if(Gallery==TEXT("Sites"))
    {
        struct StopShot { const TCHAR* Name; int Index; bool Cop; FVector Eye,Target; double Lens; };
        constexpr int Bay=GarageCount;
        const StopShot Shots[]={
            {TEXT("Workshop"),0,false,{-17,-15,4.1},{0,8,3.29},68},
            {TEXT("Shutters"),0,false,{6.6,-3.7,1.48},{-2.9,6.9,2.62},74},
            {TEXT("Precinct"),0,true,{-15,-17,4.17},{0,8,4.27},68},
            {TEXT("PoliceApron"),2,true,{9.4,-6.31,2.08},{-2.62,6.34,3.44},74},
            {TEXT("Repair"),Bay,false,{-24,-7.1,3.04},{0,3.9,3.25},64},
            {TEXT("Pumps"),Bay+20,false,{-6,-1,1.36},{.1,5.16,1.71},78},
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
            Run.profile.police=Shot.Cop;
            Launch(Car,0);
            Stop.lane.Ahead(-4).Place(Car.State,1.65);
            Run.bots={};
        }
        View(Socket.position,Stop.lane.Dir(),Stop.lane.Road().main(),Shot.Eye,Shot.Target,Shot.Lens);
    }
    else if(Gallery==TEXT("Nature"))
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
    if(Frame==Hold-6)
    {
        const FString Root=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots/Gallery"));
        IFileManager::Get().MakeDirectory(*Root,true);
        FScreenshotRequest::RequestScreenshot(Root/(Label+TEXT(".png")),false,false);
    }
    ++ReplayFrame;
}
