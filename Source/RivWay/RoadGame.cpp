#include "RoadGame.h"
#include "RoadAudio.h"
#include "RoadKeys.h"
#include "Development.h"
#include "Misc/ConfigCacheIni.h"
#include "RivText.h"
#include "FleetView.h"
#include "DriveLobby.h"
#include "SharedRoad.h"
#include "ProgressStore.h"
#include "ScenarioBot.h"
#include "PadGameMode.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
using PageId=ERivPage;
using AskId=ERivAsk;
using HomeItem=RivGarage::Item;
int Cycle(int Value,int Step,int N) { return (Value+Step%N+N)%N; }
constexpr int Styles[]={RivWay::PaintCount,6,4,1};
const FKey Digits[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,
                      EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
RivWay::Input Controls(APlayerController* PC,const FRivGame& Game)
{
    auto Down=[&](FKey K){ return PC->IsInputKeyDown(Game.Bound(K)); };
    const double Forward=(Down(EKeys::W) || Down(EKeys::Up)) ? 1. : PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis);
    const double Reverse=(Down(EKeys::S) || Down(EKeys::Down)) ? 1. : PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis);
    RivWay::Input Keys;
    Keys.Pedals(Forward,Reverse,Down(EKeys::SpaceBar) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Left));
    Keys.turn=int((Down(EKeys::D) || Down(EKeys::Right)))-int((Down(EKeys::A) || Down(EKeys::Left)));
    const double Stick=PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
    if(!Keys.turn && std::abs(Stick)>.13)
        Keys.axis=std::copysign(RivWay::Limit((std::abs(Stick)-.13)/.87,0,1),Stick);
    Keys.nitro=Down(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom);
    return Keys;
}
}

FKey FRivGame::Bound(FKey Default) const
{
    for(int I=0;I<Bindings.Num();++I)
        if(RivKeys::Actions[I].Key==Default) return Bindings[I];
    return Default;
}

FString FRivGame::KeyLabel(FKey Default) const
{
    const auto Key=bPad ? Default : Bound(Default);
    return Key.IsValid() ? Key.ToString() : FString(TEXT("—"));
}

void FRivGame::InitBindings(bool Load)
{
    Bindings.Reset();
    for(const auto& Action:RivKeys::Actions)
    {
        FKey Key=Action.Key;
        FString Name;
        if(Load && GConfig->GetString(TEXT("RivWay.Keys"),*Action.Key.ToString(),Name,GGameUserSettingsIni))
        {
            Key=FKey(FName(*Name));
            if(!RivKeys::Bindable(Key)) Key=EKeys::Invalid;
        }
        Bindings.Add(Bindings.Contains(Key) ? EKeys::Invalid : Key);
    }
}

void FRivGame::AssignKey(FKey Key)
{
    bListening=false;
    if(!RivKeys::Bindable(Key)) { Notify(RIV_TEXT("Цю клавішу зарезервовано")); return; }
    PreviousAction=Bindings.IndexOfByKey(Key);
    if(PreviousAction!=INDEX_NONE && PreviousAction!=Row)
    {
        PendingKey=Key;
        Ask=AskId::Rebind;
        bYes=false;
        return;
    }
    Bindings[Row]=Key;
    if(bCheck || bDemo || bCapture) return;
    for(int I=0;I<Bindings.Num();++I)
        GConfig->SetString(TEXT("RivWay.Keys"),*RivKeys::Actions[I].Key.ToString(),
            *Bindings[I].ToString(),GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

void FRivGame::ChangeBalance(APadCar& Car,int Direction,bool Reset)
{
    using namespace RivWay;
    const auto Prior=balance;
    if(Reset) balance={};
    else if(Row==RecoveryRow)
    {
        if(bDiagnostics && Direction==0)
        {
            Run.Recover(Car.State);
            Car.FollowMode=-1;
            Navigate(PageId::Road);
        }
        return;
    }
    else
    {
        const auto& Item=Adjustments[Row];
        double& V=balance.*Item.member;
        V=Limit(V+Direction*Item.step,Item.min,Item.max);
    }
    Run.health*=balance.armour/Prior.armour;
    for(auto& Bot:Run.bots) if(Bot.active)
    {
        Bot.health*=balance.armour/Prior.armour;
        if(Bot.role!=Role::Civilian) Bot.cruise*=balance.speed/Prior.speed;
    }
}

FString FRivGame::SpeedHint(int Limit) const
{
    const bool Miles=Run.profile.settings.miles;
    return RivText::Format(TEXT("Зменште швидкість до %d %s"),Miles ? int(Limit/1.609344) : Limit,
                           Miles ? TEXT("mph") : RIV_TEXT("км/год"));
}

void FRivGame::ReadCamera(APadCar& Car,APlayerController* PC)
{
    if(PC->WasInputKeyJustPressed(Bound(EKeys::C)) || PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Down))
    {
        CameraMode=Cycle(CameraMode,1,4);
        Car.bHighView=CameraMode==1;
        Run.dirty=true;
    }
    bLookBack=PC->IsInputKeyDown(Bound(EKeys::B)) || PC->IsInputKeyDown(EKeys::Gamepad_RightThumbstick);
    if(CameraMode!=2) return;
    float X=0,Y=0;
    PC->GetInputMouseDelta(X,Y);
    OrbitYaw=std::remainder(OrbitYaw+X*.22,360.);
    OrbitPitch=RivWay::Limit(OrbitPitch-Y*.18,-73.,14.);
    const int Wheel=int(PC->WasInputKeyJustPressed(EKeys::MouseScrollDown))-int(PC->WasInputKeyJustPressed(EKeys::MouseScrollUp));
    OrbitZoom=RivWay::Limit(OrbitZoom*std::exp(.14*Wheel),3.6,20.);
}

struct FSoloDrive
{
    RivWay::RoadSession Run;
    RivWay::Car Pose;
    ERivPage Page=PageId::Garage,Back=PageId::Garage;
    bool FromRoad=false;
    int Destination=0;
    int HomeGarage=0;
    double Parking=0.;
    bool Visited=false,Leaving=false;
    RivWay::Guidance Route;
};
void FRivGame::Open(APadCar& Car,bool Capture)
{
    RivText::Use(Run.profile.settings.language);
    bCapture=Capture;
    bDiagnostics=FParse::Param(FCommandLine::Get(),TEXT("RivWayDebug"));
    FParse::Value(FCommandLine::Get(),TEXT("RivWayGallery="),Gallery);
    bDemo=!Gallery.IsEmpty() || FParse::Param(FCommandLine::Get(),TEXT("RivWayShowcase"));
    bPad=bDemo && FParse::Param(FCommandLine::Get(),TEXT("RivWayPad"));
    if(bDemo && (FParse::Param(FCommandLine::Get(),TEXT("RivWayDriftShot")) ||
                 FParse::Param(FCommandLine::Get(),TEXT("RivWayMotionShots")))) ReplayFrame=14*76;
    if(bDemo && FParse::Param(FCommandLine::Get(),TEXT("RivWayProof"))) ReplayFrame=25*76;
    if(bDemo && FParse::Param(FCommandLine::Get(),TEXT("RivWayMenus"))) ReplayFrame=32*76;
    if(bDemo && FParse::Param(FCommandLine::Get(),TEXT("RivWayIsland"))) ReplayFrame=42*76;
    if(bDemo && FParse::Param(FCommandLine::Get(),TEXT("RivWayGraphicsPage"))) ReplayFrame=51*76;
    if(bDemo && FParse::Param(FCommandLine::Get(),TEXT("RivWayHandling"))) ReplayFrame=62*76;
    if(bDemo && FParse::Param(FCommandLine::Get(),TEXT("RivWayLossShots"))) ReplayFrame=72*76;
    if(bDemo && FParse::Param(FCommandLine::Get(),TEXT("RivWayCareer"))) ReplayFrame=75*76;
    if(bDemo && FParse::Param(FCommandLine::Get(),TEXT("RivWayRaceShots"))) ReplayFrame=92*76;
    if(bDemo && FParse::Param(FCommandLine::Get(),TEXT("RivWayRadioShots"))) ReplayFrame=99*76;
    bInputCheck=FParse::Param(FCommandLine::Get(),TEXT("RivWayInputTest"));
    bCheck=bInputCheck || FParse::Param(FCommandLine::Get(),TEXT("RivWayGameTest"));
    bLobbyCheck=bCheck && FParse::Param(FCommandLine::Get(),TEXT("RivWayLobbyTest"));
    InitBindings(!bCheck && !bDemo && !bCapture);
    if(!bCheck && !bDemo && !bCapture)
    {
        GConfig->GetInt(TEXT("RivWay.Online"),TEXT("Seats"),LobbyLimit,GGameUserSettingsIni);
        LobbyLimit=FMath::Clamp(LobbyLimit,2,100);
        GConfig->GetInt(TEXT("RivWay.Online"),TEXT("Checks"),DriveChecks,GGameUserSettingsIni);
        DriveChecks=FMath::Clamp(DriveChecks,0,3);
        GConfig->GetInt(TEXT("RivWay.Camera"),TEXT("Shake"),ShakeStrength,GGameUserSettingsIni);
        ShakeStrength=FMath::Clamp(ShakeStrength,0,100);
        GConfig->GetBool(TEXT("RivWay.Music"),TEXT("Enabled"),Music.enabled,GGameUserSettingsIni);
        GConfig->GetInt(TEXT("RivWay.Music"),TEXT("Level"),Music.level,GGameUserSettingsIni);
        GConfig->GetInt(TEXT("RivWay.Music"),TEXT("Tracks"),Music.tracks,GGameUserSettingsIni);
        Music.Validate();
    }
    Run.Begin(0,Car.State);
    Run.profile.careers[0].Choose(false,0);
    Run.profile.careers[1].Choose(true,0);
    SelectDestination(1);
    if(!bCheck && !bCapture && !bDemo)
    {
        Storage=MakeShared<FProgressStore>();
        Storage->Open(*this,Car);
    }
    OpenRendering();
    Visuals=MakeShared<FFleetView>();
    Visuals->Create(Car);
    const bool TestAudio=bCheck && FParse::Param(FCommandLine::Get(),TEXT("RivWayAudioTest"));
    if((TestAudio || (!bCheck && !bCapture && !bDemo)) && !FParse::Param(FCommandLine::Get(),TEXT("NoSound")))
    {
        Audio=MakeShared<FRivAudio>();
        Audio->Start(Car,TestAudio,Music);
    }
    else if(bDemo && ReplaysRace() && FParse::Param(FCommandLine::Get(),TEXT("RivWayRaceMix")) &&
            FParse::Param(FCommandLine::Get(),TEXT("unattended")) && !Gallery.Contains(TEXT("+")))
    {
        Audio=MakeShared<FRivAudio>();
        Audio->StartReplay(Car,FParse::Param(FCommandLine::Get(),TEXT("RivWayRaceMusic")),Music);
    }
    Car.SyncPose();
    Visuals->Update(Car,*this,0);
    UE_LOG(LogTemp,Display,TEXT("RivWay garage | cars=%d events=%d bots=%d assets=%d"),
           RivWay::CarCount,RivWay::EventCount-RivWay::GarageCount,RivWay::BotCount,int(Visuals->Ready()));
}
void FRivGame::Close(APadCar& Car)
{
    if(Audio) Audio->Stop();
    if(Solo) Restore(Car);
    if(Storage) Storage->Save(*this,Car,true);
    if(Visuals) Visuals->Destroy();
    CloseRendering();
}
void FRivGame::Save(APadCar& Car)
{
    if(Storage && !Solo) Storage->Save(*this,Car);
}
void FRivGame::ChangeOption(APadCar& Car,int Direction)
{
    auto& Options=Run.profile.settings;
    SelectionAge=0;
    if(bRadioPage)
    {
        Music.Change(Row,Direction);
        if(!bCheck && !bCapture && !bDemo)
        {
            GConfig->SetBool(TEXT("RivWay.Music"),TEXT("Enabled"),Music.enabled,GGameUserSettingsIni);
            GConfig->SetInt(TEXT("RivWay.Music"),TEXT("Level"),Music.level,GGameUserSettingsIni);
            GConfig->SetInt(TEXT("RivWay.Music"),TEXT("Tracks"),Music.tracks,GGameUserSettingsIni);
            GConfig->Flush(false,GGameUserSettingsIni);
        }
        return;
    }
    if(bGraphicsPage)
    {
        if(Row==SharpRow)
        {
            const int Desired=RivWay::Graphics::ClampSharpness(SceneSharpness+Direction);
            if(Desired==SceneSharpness) return;
            SceneSharpness=Desired;
            ApplySharpness();
            StoreRendering();
        }
        else if(Row==ShutterRow || Row==GradeRow)
        {
            if(Row==ShutterRow) MotionStrength=RivWay::DriveLight::Shutter(MotionStrength+Direction);
            else ColourLook=Cycle(ColourLook,Direction,RivWay::DriveLight::Looks);
            StoreRendering();
        }
        else if(Row==SunRow || Row==FrontRow)
        {
            if(Row==SunRow) Atmosphere.period=Cycle(Atmosphere.period,Direction,RivWay::Weather::PeriodCount);
            else Atmosphere.forecast=Cycle(Atmosphere.forecast,Direction,RivWay::Weather::ForecastCount);
            StoreRendering();
        }
        else if(Display.Change(Options.graphics,Row,Direction))
        {
            ApplyRendering();
            StoreRendering();
        }
        return;
    }
    switch(Row)
    {
        case 0: Options.language=Cycle(Options.language,Direction,3); RivText::Use(Options.language); break;
        case 1: Options.miles=!Options.miles; break;
        case 2: Options.glitch=!Options.glitch; break;
        case 3: Car.bShowFPS=!Car.bShowFPS; break;
        case 4: CameraMode=Cycle(CameraMode,Direction,4); Car.bHighView=CameraMode==1; break;
        case 5: Options.effects=FMath::Clamp(Options.effects+Direction,0,10); break;
        case 6:
            Display.SelectProfile(Options.graphics,Cycle(GraphicsMode(),Direction,RivWay::Graphics::ProfileCount));
            ApplyRendering();
            StoreRendering();
            break;
        case 7:
            bOptimizeRendering=!bOptimizeRendering;
            ApplyRendering();
            StoreRendering();
            return;
        case 8: Options.tint=FMath::Clamp(Options.tint+Direction*5,0,100); break;
        case 9: Navigate(PageId::Bindings); return;
        case CheckRow:
        {
            const int Mode=Cycle(DriveChecks,Direction,4);
            if(Car.Lobby && !Car.Lobby->SetChecks(Mode)) { Notify(RIV_TEXT("Доступ змінює господар")); return; }
            DriveChecks=Mode;
            if(!bCheck && !bDemo && !bCapture && !bInputCheck)
            {
                GConfig->SetInt(TEXT("RivWay.Online"),TEXT("Checks"),Mode,GGameUserSettingsIni);
                GConfig->Flush(false,GGameUserSettingsIni);
            }
            return;
        }
        case LobbyRow:
        {
            const int Count=FMath::Clamp(LobbyLimit+Direction,2,100);
            if(Car.Lobby && !Car.Lobby->SetLimit(Count)) { Notify(RIV_TEXT("Не вдалося змінити розмір лобі")); return; }
            LobbyLimit=Count;
            if(!bCheck && !bDemo && !bCapture && !bInputCheck)
            {
                GConfig->SetInt(TEXT("RivWay.Online"),TEXT("Seats"),Count,GGameUserSettingsIni);
                GConfig->Flush(false,GGameUserSettingsIni);
            }
            return;
        }
        case MusicRow: Navigate(PageId::Settings); bRadioPage=true; return;
        case 10:
            ShakeStrength=FMath::Clamp(ShakeStrength+Direction*10,0,100);
            if(!bCheck && !bDemo && !bCapture)
            {
                GConfig->SetInt(TEXT("RivWay.Camera"),TEXT("Shake"),ShakeStrength,GGameUserSettingsIni);
                GConfig->Flush(false,GGameUserSettingsIni);
            }
            return;
        default: return;
    }
    Run.dirty=true;
}
void FRivGame::OnlineAction(APadCar& Car)
{
    // Captures and integration runs never publish a room or send a request.
    if(bDemo || bCapture || bCheck) return;
    auto& Lobby=Car.Lobby;
    if(!Lobby || !Lobby->Online()) { Notify(RIV_TEXT("Увійдіть у Steam і перезапустіть RivWay")); return; }
    if(bBrowse)
    {
        if(Friends.IsValidIndex(Choice)) Lobby->Join(Friends[Choice]);
        bBrowse=false;
        return;
    }
    switch(Row)
    {
        case 0:
            if(Lobby->Active()) { Notify(RIV_TEXT("Спершу вийдіть із поточного лобі")); return; }
            Lobby->FindDrives(Friends);
            if(!Friends.Num()) { Notify(RIV_TEXT("Немає відкритих лобі друзів")); return; }
            bBrowse=true;
            Choice=0;
            break;
        case 1: Lobby->ToggleAccess(); break;
        case 2: bInvite=true; break;
        case 3: bRefresh=true; Notify(RIV_TEXT("Список оновлено")); break;
        case 4:
            if(!Lobby->Active()) { Notify(RIV_TEXT("Ви вже в соло")); return; }
            bLeave=true;
            break;
    }
}
void FRivGame::Visit(APadCar& Car)
{
    if(Solo) return;
    Save(Car);
    Solo=MakeShared<FSoloDrive>();
    Solo->Run=Run; Solo->Pose=Car.State;
    Solo->HomeGarage=LastGarage;
    Solo->Route=MoveTemp(GPS); GPS={};
    Solo->Page=Page; Solo->Back=ReturnTo;
    Solo->Destination=Destination; Solo->FromRoad=bMapFromRoad;
    Run=RivWay::RoadSession();
    Run.profile=Solo->Run.profile;
    Run.Begin(0,Car.State);
    FinishTime=0;
    bMapFromRoad=false;
    Navigate(PageId::Road);
    Notify(RIV_TEXT("Їдемо разом   /   L   повернутися до свого заїзду"),5);
}
void FRivGame::Restore(APadCar& Car)
{
    if(!Solo) return;
    if(Solo->Visited)
    {
        // Purchases in the visitor's own garage are local. Do not import
        // the host's score, mission results or current role into that save.
        auto& HomeProfile=Solo->Run.profile;
        HomeProfile.cars=Run.profile.cars;
        HomeProfile.bank=Run.profile.bank;
        Solo->Run.dirty=true;
    }
    LastGarage=Solo->HomeGarage;
    FinishTime=0.;
    Solo->Run.profile.settings=Run.profile.settings;
    Run=MoveTemp(Solo->Run);
    GPS=MoveTemp(Solo->Route);
    Car.State=Solo->Pose; Car.bHighView=CameraMode==1;
    ReturnTo=Solo->Back; bMapFromRoad=Solo->FromRoad;
    const auto Where=Solo->Page;
    Navigate(Where==PageId::Road ? PageId::Pause : Where);
    SelectDestination(Solo->Destination);
    Solo.Reset();
    bLookBack=false;
    Notify(RIV_TEXT("Ваш заїзд відновлено"),4);
    Car.SyncPose();
}
void FRivGame::Network(APadCar& Car,APlayerController* PC)
{
    if(Page==PageId::Conflict) return;
    const bool Invite=bInvite || (!bChatFrame && !bPlate && !bListening && PC->WasInputKeyJustPressed(EKeys::I));
    const bool Leave=bLeave || (!bChatFrame && !bPlate && !bListening && PC->WasInputKeyJustPressed(EKeys::L));
    bInvite=bLeave=false;
    if(Car.Lobby) Car.Lobby->Control(Invite,Leave);
    if(bRefresh && Page==PageId::Friends)
    {
        bRefresh=false;
        Friends.Reset();
        if(Car.Lobby) Car.Lobby->FindDrives(Friends);
    }
    const FString Next=Car.Lobby ? Car.Lobby->Status() : RIV_TEXT("Steam поза мережею");
    if(Invite || Leave || (!LobbyStatus.IsEmpty() && LobbyStatus!=Next && Page!=PageId::Friends))
        Notify(Next,3.5);
    LobbyStatus=Next;
    if(Car.Lobby && Car.Lobby->Active() && !Solo)
    {
        // Do not carry solo physics overrides into an authoritative shared world.
        for(const auto& Setting:RivWay::Adjustments)
            if(RivWay::balance.*Setting.member!=RivWay::Balance{}.*Setting.member)
            {
                ChangeBalance(Car,0,true);
                break;
            }
    }
    if(Car.Lobby && Car.Lobby->Visiting()) Visit(Car);
    else if(Solo) Restore(Car);
}
void FRivGame::CoDrive(APadCar& Car,APlayerController* PC,float Dt)
{
    if(!Car.Lobby) return;
    RivWay::Input Keys;
    Car.Lobby->Lights(bLights);
    if(Solo && !bChatFrame && OnRoad() && !Run.crash.Sliding() && !Car.Lobby->Waiting() && !Car.Lobby->Parked())
    {
        ReadCamera(Car,PC);
        Keys=Controls(PC,*this);
        auto Press=[&](FKey K)
        {
            const FKey Pad=RivKeys::Button(PageId::Road,K);
            return PC->WasInputKeyJustPressed(Bound(K)) || (Pad.IsValid() && PC->WasInputKeyJustPressed(Pad));
        };
        if(!Run.crash.Active())
        {
            if(Press(EKeys::H))
            {
                if(Run.profile.police) bLights=!bLights;
                else Challenge(Car);
            }
            if(Run.profile.police)
                for(int I=0;I<2;++I) if(Press(I ? EKeys::X : EKeys::Q))
                    Car.Lobby->Deploy(Run,Car.State,I);
            if(Press(EKeys::G)) InviteOrGuide(Car);
            if(Press(EKeys::E) && Run.phase!=RivWay::Phase::Results)
            {
                const int Mission=Run.NearbyEvent(Car.State,80);
                if(Run.phase==RivWay::Phase::Drive && Mission>0 && Run.AtStart(Mission,Car.State,false))
                {
                    if(!Car.Lobby->StartEvent(Run,Car.State,Mission))
                        Notify(Run.TooFastToStart(Car.State) ? SpeedHint(Run.StartLimitKmh) : FString(RIV_TEXT("Розверніть авто")));
                }
                else
                {
                const int Id=RivWay::NearbyGarage(Car.State,42,Run.profile.police);
                if(Id>=0 && !Run.CanPark(Car.State)) Notify(SpeedHint(Run.GarageLimitKmh),1.2);
                else if(Id>=0)
                {
                    Solo->Parking=.9;
                    LastGarage=Id;
                    Car.Lobby->Park(true);
                }
                }
            }
        }
    }
    if(Solo)
    {
        FinishTime=std::max(0.,FinishTime-Dt);
        if(Solo->Parking>0. && (Solo->Parking-=Dt)<=0.) Car.Lobby->Park(false);
        Visuals->Brakes(Keys.gas,Keys.pedal,Keys.brake,Car.State.speed);
    }
    Car.Lobby->Play(Run,Car.State,Keys,Dt,InGarage());
    if(Solo && Car.Lobby->Visiting())
    {
        if(Car.Lobby->Parked() && !InGarage() && !Solo->Leaving)
        {
            Solo->Parking=0.;
            Solo->Visited=true;
            Run.Begin(0,Car.State);
            Car.State={};
            GPS={}; DuelGPS={}; Dials={};
            FinishTime=0.; bLookBack=bMapFromRoad=false;
            Home=0;
            Navigate(PageId::Garage);
        }
        if(Solo->Leaving && !Car.Lobby->Parked())
        {
            Solo->Leaving=false;
            bMapFromRoad=false;
            Car.FollowMode=-1;
            Navigate(PageId::Road);
        }
        if(Car.Lobby->TakeResult(FinishReward) && !InGarage()) FinishTime=FinishDuration;
    }
    if(Solo && !Car.Lobby->Visiting()) Restore(Car);
    else if(Solo && !Car.Lobby->Waiting() && Run.health<=0 && !Run.crash.Active())
    {
        const bool InPursuit=Run.Pursuing();
        Car.Lobby->Control(false,true);
        Restore(Car);
        // A visitor's solo save stays independent of the shared drive.
        Notify(InPursuit ? RIV_TEXT("АВТО РОЗБИТО") : RIV_TEXT("РОЗБИТО"));
    }
}
bool FRivGame::InGarage() const
{
    if(Page==PageId::Map) return !bMapFromRoad;
    if(Page==PageId::Developer) return false;
    if(Page==PageId::Bindings || Page==PageId::Help || Page==PageId::Friends || Page==PageId::Settings)
        return ReturnTo==PageId::Garage;
    return Page!=PageId::Road && Page!=PageId::Pause && Page!=PageId::Results;
}
double FRivGame::Distortion() const
{
    if(!Run.profile.settings.glitch || Page==PageId::Map || !InGarage() || Ask!=AskId::Nothing || Page==PageId::Conflict) return 0;
    auto Burst=[](double Age,double Window)
    {
        const double U=Age/Window;
        if(U<0 || U>=1) return 0.;
        return (1-U)*(.68+.32*std::sin(27*U));
    };
    double Signal=Burst(PageAge,.20);
    if(Page==PageId::Personalise || Page==PageId::Equipment || Page==PageId::Performance || Page==PageId::Cars)
        Signal=FMath::Max(Signal,.58*Burst(SelectionAge,.13));
    return FMath::Max(Signal,.33*Burst(std::fmod(Clock+1.4,8.46),.157));
}
void FRivGame::SelectDestination(int Id)
{
    if(Id<0 || Id>=RivWay::EventCount || !RivWay::Events[Id].Available(Run.profile.police)) return;
    Destination=Id;
    if(Page==PageId::Map) Atlas.Focus(Id);
    const auto& E=RivWay::Events[Id];
    PreviewRoute={};
    if(E.gates) PreviewRoute.Build(RivWay::StartLine(Id),E.metres,E.gates);
}
void FRivGame::Navigate(PageId Next)
{
    bGraphicsPage=bRadioPage=false;
    Row=0;
    Choice=0;
    PageAge=SelectionAge=Slide=SlideStart=Repeat=DialogAge=0;
    for(auto& Value:BarValues) Value=0;
    bPlate=false;
    bPanning=bPickSpawn=bListening=false;
    Photo={};
    Ask=AskId::Nothing;
    Cursor=-1;
    HotKey=FKey();
    bBrowse=false;
    bRefresh=Next==PageId::Friends;
    Friends.Reset();
    HitAreas.Reset();
    Page=Next;
    if(Page==PageId::Garage) bLights=false;
    bYes=false;
    auto& P=Run.profile;
    switch(Next)
    {
        case PageId::Cars: Choice=P.selected; break;
        case PageId::Equipment: Choice=int(P.Current().slots[Slot]); break;
        case PageId::Personalise:
            Preview=P.Current();
            Choice=Preview.paint;
            break;
        case PageId::Goals:
        {
            for(auto& Amount:CardReveal) Amount=0;
            const auto& Lists=P.Driver().lists;
            Row=Lists.active<0 ? Lists.Unlocked(P.police) : Lists.active/3;
            Choice=Lists.active<0 ? 0 : Lists.active%3;
            if(Lists.active<0)
                for(int I=0;I<3;++I)
                    if(!Lists.Done(P.police,Row*3+I)) { Choice=I; break; }
            SelectDestination(P.Driver().lists.Card(P.police,Row*3+Choice).event);
            break;
        }
        case PageId::Pause: PauseRow=0; break;
        default: break;
    }
}
void FRivGame::OpenMap(bool FromRoad)
{
    bMapFromRoad=FromRoad;
    MapCard=!FromRoad && Page==PageId::Goals ? Row*3+Choice : -1;
    const int Goal=MapCard>=0 ? Destination : Run.profile.Driver().contract;
    Navigate(PageId::Map);
    SelectDestination(FromRoad ? Run.event : Goal>0 ? Goal : LastGarage);
    Atlas.Open(Destination,FromRoad ? &LastPose : nullptr,Run.profile.police);
    if(FromRoad && Navigation().direct && Navigation().Active())
    {
        // Fit the entire GPS ribbon, bends included, around the player.
        for(const auto Pt:Navigation().path)
        {
            const auto Offset=RivWay::Plan(Pt)-Atlas.target;
            Atlas.desired=FMath::Min(Atlas.desired,FMath::Min(
                516./FMath::Max(1.,FMath::Abs(Offset.x)),174./FMath::Max(1.,FMath::Abs(Offset.y))));
        }
        Atlas.desired=FMath::Max(.34,Atlas.desired);
    }
}
void FRivGame::Filter(int Next)
{
    bPickSpawn=false;
    if(!Atlas.ChangeFilter(Run.profile,Next)) { Notify(RIV_TEXT("Немає подій за цим фільтром")); return; }
    if(Atlas.pin<RivWay::EventCount) SelectDestination(Atlas.pin);
    else PreviewRoute={};
}
void FRivGame::RouteTo(APadCar& Car)
{
    if(!bMapFromRoad || Run.phase!=RivWay::Phase::Drive)
    {
        Notify(RIV_TEXT("Навігація доступна у вільній їзді"));
        return;
    }
    if(GPS.goal==Atlas.pin)
    {
        GPS={};
        Run.dirty=true;
        Notify(RIV_TEXT("Маршрут прибрано"));
        return;
    }
    const auto From=RivWay::Lane::Under(Car.State);
    if(!GPS.Build(From,Atlas.pin,Run.profile.police)) { Notify(RIV_TEXT("Не вдалося прокласти маршрут")); return; }
    Run.dirty=true;
    Notify(RIV_TEXT("Маршрут побудовано"));
}
int FRivGame::Price() const
{
    const auto& P=Run.profile;
    if(Page==PageId::Cars) return P.cars[Choice].owned ? 0 : RivWay::Fleet[Choice].price;
    if(Page==PageId::Performance) return P.Current().Price(Choice);
    if(Page==PageId::Equipment) return P.Current().TechPrice(Choice);
    return 0;
}
FString FRivGame::Prompt() const
{
    switch(Ask)
    {
        case AskId::Buy: return RIV_TEXT("Придбати автомобіль?");
        case AskId::Improve: return RIV_TEXT("Встановити поліпшення?");
        case AskId::Research: return RIV_TEXT("Покращити й встановити пристрій?");
        case AskId::Abandon: return RIV_TEXT("Завершити поточний заїзд?");
        case AskId::Forfeit: return RIV_TEXT("Повернутися в гараж і втратити SP за виїзд?");
        case AskId::Rebind: return RivText::Format(TEXT("Клавіша %s вже використовується"),*PendingKey.ToString());
        case AskId::Exit: return RIV_TEXT("Зберегти гру й вийти?");
        default: return {};
    }
}
void FRivGame::Move(int Direction,int Vertical)
{
    int Step=Vertical ? Vertical : Direction;
    if(Page==PageId::Cars && Ask==AskId::Nothing)
        Step=RivWay::GarageIndex(Run.profile.police,RivWay::BrowseCar(Run.profile.police,Choice,Step))-
             RivWay::GarageIndex(Run.profile.police,Choice);
    if(!Step) return;
    SelectionAge=0;
    if(Ask!=AskId::Nothing) { bYes=!bYes; return; }
    auto& P=Run.profile;
    switch(Page)
    {
        case PageId::Garage: Home=Cycle(Home,Step,RivGarage::Count(P.police)); break;
        case PageId::Help: case PageId::Bindings:
            Row=Cycle(Row,Vertical ? Vertical : Direction*(Bindings.Num()/2),Bindings.Num());
            break;
        case PageId::Developer: Row=Cycle(Row,Step,RivWay::RecoveryRow+int(bDiagnostics)); break;
        case PageId::Settings:
            Row=Cycle(Row,Step,bRadioPage ? RadioRows : bGraphicsPage ? PictureRows : OptionCount);
            break;
        case PageId::Friends:
            if(bBrowse && Friends.Num()) Choice=Cycle(Choice,Step,Friends.Num());
            else Row=Cycle(Row,Step,5);
            break;
        case PageId::Pause: PauseRow=Cycle(PauseRow,Step,8); break;
        case PageId::Goals:
            if(Vertical) Row=Cycle(Row,Vertical,RivWay::Speedlist::Chapters);
            else Choice=Cycle(Choice,Step,3);
            SelectDestination(P.Driver().lists.Card(P.police,Row*3+Choice).event);
            break;
        case PageId::Records:
            Row=Cycle(Row,Step,RivWay::RecordPages(P.police));
            break;
        case PageId::Map:
            bPickSpawn=false;
            Atlas.Step(P,Step);
            if(Atlas.pin<RivWay::EventCount) SelectDestination(Atlas.pin);
            else PreviewRoute={};
            break;
        case PageId::Cars: Choice=RivWay::BrowseCar(P.police,Choice,Step); break;
        case PageId::Equipment:
            if(Vertical)
            {
                Slot=1-Slot;
                Choice=int(P.Current().slots[Slot]);
            }
            else if(Step%2) Choice=Choice ? 0 : int(RivWay::Gadget::Spikes);
            break;
        case PageId::Performance: Choice=Cycle(Choice,Step,RivWay::StatCount); break;
        case PageId::Personalise:
            if(Vertical)
            {
                Row=Cycle(Row,Vertical,4);
                Preview=P.Current();
                Choice=Row==0 ? Preview.paint : Row==1 ? Preview.rims : Row==2 ? Preview.stripe : 0;
            }
            else
            {
                Choice=Cycle(Choice,Step,Styles[Row]);
                if(Row==0) Preview.paint=Choice;
                if(Row==1) Preview.rims=Choice;
                if(Row==2) Preview.stripe=Choice;
            }
            break;
        default: return;
    }
    const bool Rail=Page==PageId::Cars || Page==PageId::Performance ||
        ((Page==PageId::Equipment || Page==PageId::Personalise) && !Vertical);
    SlideStart=Slide=Rail ? RivWay::Limit(Slide+Step,-2.,2.) : 0;
}

void FRivGame::Launch(APadCar& Car,int Id,bool Rolling)
{
    Run.Begin(Id,Car.State,Rolling);
    Dials={};
    if(Run.Kind()!=RivWay::Event::Cruise) GPS={};
    else if(GPS.Active()) GPS.Build(RivWay::Lane::Under(Car.State),GPS.goal,Run.profile.police);
    if(Run.Kind()==RivWay::Event::Cruise) LastGarage=Id;
    FinishTime=0;
    bMapFromRoad=false;
    Path=0;
    Navigate(PageId::Road);
    NoteLife=0;
    Run.dirty=true;
    Car.SyncPose();
}
void FRivGame::ReturnGarage(APadCar& Car)
{
    const int Lost=Run.result.busted ? Run.result.lost : Run.unbanked;
    Run.unbanked=0;
    Run.multiplier=1;
    Run.Begin(0,Car.State);
    GPS={};
    Car.State={};
    FinishTime=0;
    bMapFromRoad=bLookBack=false;
    Home=0;
    Car.FollowMode=-1;
    Navigate(PageId::Garage);
    Run.dirty=true;
    if(Lost) Notify(RivText::Format(TEXT("Втрачено за виїзд   –%d SP"),Lost));
    Save(Car);
}

void FRivGame::Workshop(APadCar& Car)
{
    const int Nearby=RivWay::NearbyGarage(Car.State,42,Run.profile.police);
    if(!OnRoad() || Solo || Run.phase==RivWay::Phase::Results || Run.crash.Active() || Run.health<=0 || Nearby<0) return;
    if(!Run.CanPark(Car.State)) { Notify(SpeedHint(Run.GarageLimitKmh),1.2); return; }
    LastGarage=Nearby;
    if(Run.phase!=RivWay::Phase::Drive) Run.Cruise(Car.State);
    Run.pursuit=false;
    GPS={}; DuelGPS={}; bLights=false;
    if(Run.unbanked>0)
        Notify(RivText::Format(TEXT("На рахунок зараховано   +%d SP"),Run.unbanked),3.5);
    Run.Bank();
    Run.Begin(0,Car.State);
    Car.State={};
    bMapFromRoad=bLookBack=false;
    FinishTime=0;
    Dials={};
    Car.FollowMode=-1;
    Home=0;
    Navigate(PageId::Garage);
    Save(Car);
}
void FRivGame::InviteOrGuide(APadCar& Car)
{
    const int Id=Run.NearbyEvent(Car.State,80);
    if(Car.Lobby && Car.Lobby->Connected() && Run.phase==RivWay::Phase::Drive && Id>0)
        Car.Lobby->InviteEvent(Id);
    else GuideHome(Car);
}
void FRivGame::GuideHome(APadCar& Car)
{
    const auto& Pose=Car.State;
    if(Run.crash.Active() || Run.phase==RivWay::Phase::Results || Run.duel.Active()) return;
    if(Page==PageId::Pause) Navigate(PageId::Road);
    const int Id=RivWay::NearbyGarage(Pose,1.e9,Run.profile.police);
    if(Id<0 || !GPS.Build(RivWay::Lane::Under(Pose),Id,Run.profile.police))
    {
        Notify(RIV_TEXT("Не вдалося прокласти маршрут"));
        return;
    }
    Run.dirty=true;
    Notify(Run.profile.police ? RIV_TEXT("Маршрут до найближчого штабу") : RIV_TEXT("Маршрут до найближчого сховища"));
}
void FRivGame::SettleEvent(APadCar& Car)
{
    if(Run.phase!=RivWay::Phase::Results) return;
    Run.dirty=true;
    if(Run.result.busted)
    {
        FinishTime=0;
        Navigate(PageId::Results);
        return;
    }
    FinishReward=Run.result;
    FinishTime=FinishDuration;
    Run.Cruise(Car.State);
}
void FRivGame::Confirm(APadCar& Car)
{
    const auto Action=Ask;
    Ask=AskId::Nothing;
    if(!bYes) return;
    bYes=false;
    auto& P=Run.profile;
    bool Success=true;
    switch(Action)
    {
        case AskId::Buy: Success=P.Select(Choice); break;
        case AskId::Improve: Success=P.Improve(Choice); break;
        case AskId::Research:
            Success=P.Research(Choice) && P.Current().Equip(Slot,RivWay::Gadget(Choice));
            break;
        case AskId::Rebind:
            Bindings[PreviousAction]=EKeys::Invalid;
            AssignKey(PendingKey);
            return;
        case AskId::Forfeit: ReturnGarage(Car); return;
        case AskId::Abandon:
            Run.Cruise(Car.State);
            Run.dirty=true;
            Navigate(PageId::Road);
            return;
        case AskId::Exit:
            Save(Car);
            FPlatformMisc::RequestExit(false);
            return;
        default: return;
    }
    if(Success)
    {
        Run.dirty=true;
        Notify(Action==AskId::Buy ? RIV_TEXT("Автомобіль у гаражі") : RIV_TEXT("Поліпшення встановлено"));
    }
    else Notify(RIV_TEXT("Недостатньо SP"));
}
void FRivGame::Enter(APadCar& Car,bool Extra)
{
    if(Ask!=AskId::Nothing) { Confirm(Car); return; }
    auto& P=Run.profile;
    auto Purchase=[&](AskId Type)
    {
        if(Price()==0) { Notify(RIV_TEXT("Максимальний рівень")); return; }
        if(P.bank<Price()) { Notify(RIV_TEXT("Недостатньо SP")); return; }
        Ask=Type;
        bYes=true;
    };
    switch(Page)
    {
        case PageId::Garage:
            if(Home<0 || Home>=RivGarage::Count(P.police)) return;
            switch(RivGarage::RowAt(Home))
            {
                case HomeItem::Drive:
                    if(Solo && Car.Lobby) { Solo->Leaving=true; Car.Lobby->Park(false); }
                    else OpenMap(false);
                    break;
                case HomeItem::Settings: ReturnTo=PageId::Garage; Navigate(PageId::Settings); break;
                case HomeItem::Goals: Navigate(PageId::Goals); break;
                case HomeItem::Cars: Navigate(PageId::Cars); break;
                case HomeItem::Equipment: Navigate(PageId::Equipment); break;
                case HomeItem::Style: Navigate(PageId::Personalise); break;
                case HomeItem::Performance: Navigate(PageId::Performance); break;
                case HomeItem::Online: ReturnTo=PageId::Garage; Navigate(PageId::Friends); break;
                case HomeItem::SwitchRole:
                    if(Solo) { Notify(RIV_TEXT("Доступно лише в соло")); break; }
                    P.ChangeCareer(!P.police);
                    Run.health=P.Specs().armour;
                    Run.nitro=P.Specs().nitro;
                    // Switching careers from a banked workshop session uses
                    // the district's other entrance on the next departure.
                    FinishTime=0;
                    if(GPS.Active())
                    {
                        if(GPS.goal<RivWay::EventCount && !RivWay::Events[GPS.goal].Available(P.police)) GPS={};
                        else GPS.Build(RivWay::StartLine(LastGarage,P.police),GPS.goal,P.police);
                    }
                    SelectDestination(P.police ? 13 : 1);
                    Run.dirty=true;
                    Home=0;
                    PageAge=0;
                    Notify(P.police ? RIV_TEXT("Ви на службі") : RIV_TEXT("Профіль гонщика"));
                    break;
                case HomeItem::Count: break;
            }
            break;
        case PageId::Goals:
            if(!P.Driver().Choose(P.police,Row*3+Choice))
            {
                Notify(Row>P.Driver().lists.Unlocked(P.police) ? RIV_TEXT("Завершіть список попереднього рангу") :
                                                              RIV_TEXT("Цю нагороду вже отримано"));
                return;
            }
            SelectDestination(P.Driver().contract);
            Run.dirty=true;
            Navigate(PageId::Garage);
            Home=0;
            Notify(P.police ? RIV_TEXT("Наказ прийнято") : RIV_TEXT("Speedlist вибрано"));
            break;
        case PageId::Cars:
            if(!P.cars[Choice].owned) Purchase(AskId::Buy);
            else if(P.Select(Choice)) { Run.dirty=true; Notify(RIV_TEXT("Автомобіль вибрано")); }
            break;
        case PageId::Equipment:
            if((Extra || !Price()) && P.Current().Equip(Slot,RivWay::Gadget(Choice)))
            {
                Run.dirty=true;
                Notify(RivText::Format(TEXT("Пристрій встановлено   /   %s"),*KeyLabel(Slot ? EKeys::X : EKeys::Q)));
            }
            else Purchase(AskId::Research);
            break;
        case PageId::Performance: Purchase(AskId::Improve); break;
        case PageId::Personalise:
            if(Row==3 && !bPlate)
            {
                Plate=ANSI_TO_TCHAR(P.Current().plate.data());
                bPlate=true;
            }
            else
            {
                if(bPlate)
                {
                    if(Plate.IsEmpty()) { Notify(RIV_TEXT("Введіть хоча б один символ")); return; }
                    Preview.plate.fill(0);
                    for(int I=0;I<Plate.Len() && I<7;++I) Preview.plate[I]=char(Plate[I]);
                    bPlate=false;
                }
                P.Current()=Preview;
                Run.dirty=true;
                Notify(RIV_TEXT("Оформлення збережено"));
            }
            break;
        case PageId::Map:
            if(Solo && !bMapFromRoad && Car.Lobby)
            {
                Solo->Leaving=true;
                Car.Lobby->Park(false);
                return;
            }
            if(Atlas.freeAim)
            {
                if(bMapFromRoad) return;
                const auto Hit=RivWay::Nearest(RivWay::MapPosition(Atlas.cursor.x,Atlas.cursor.y));
                SpawnLane=RivWay::Lane::From(Hit,Hit.dir.heading());
                bPickSpawn=true;
            }
            if(Atlas.atPlayer) { Back(Car); return; }
            if(bMapFromRoad) { RouteTo(Car); return; }
            if(!bPickSpawn && Atlas.pin<RivWay::EventCount && RivWay::Events[Atlas.pin].kind==RivWay::Event::Cruise)
                LastGarage=Atlas.pin;
            Run.Depart(LastGarage,bPickSpawn ? SpawnLane : RivWay::IslandGuide::At(Atlas.pin,P.police),Car.State);
            bMapFromRoad=false;
            FinishTime=0;
            Car.FollowMode=-1;
            GPS={}; Dials={};
            Navigate(PageId::Road);
            Run.dirty=true;
            Car.SyncPose();
            return;
        case PageId::Help: case PageId::Bindings: bListening=true; return;
        case PageId::Developer: ChangeBalance(Car,0); return;
        case PageId::Pause:
            if(PauseRow==0) Navigate(PageId::Road);
            if(PauseRow==1) OpenMap(true);
            if(PauseRow==2)
            {
                if(Solo) { bLeave=true; return; }
                Ask=AskId::Forfeit; bYes=false;
            }
            if(PauseRow==3)
            {
                if(Solo || Run.phase==RivWay::Phase::Drive) GuideHome(Car);
                else { Ask=AskId::Abandon; bYes=false; }
            }
            if(PauseRow==4 || PauseRow==5)
            {
                ReturnTo=PageId::Pause;
                Navigate(PauseRow==4 ? PageId::Friends : PageId::Help);
            }
            if(PauseRow==6) { ReturnTo=PageId::Pause; Navigate(PageId::Settings); }
            if(PauseRow==7) { Ask=AskId::Exit; bYes=false; }
            break;
        case PageId::Records: OpenMap(false); break;
        case PageId::Results:
            if(Run.result.busted) return;
            Run.Cruise(Car.State);
            Navigate(PageId::Road);
            Run.dirty=true;
            break;
        case PageId::Friends: OnlineAction(Car); break;
        case PageId::Settings:
            if(bRadioPage)
                ChangeOption(Car,Row==1 && Music.level==10 ? -10 : 1);
            else if(!bGraphicsPage && Row==6)
            {
                Navigate(PageId::Settings);
                bGraphicsPage=true;
            }
            else if(bGraphicsPage && (Row==SharpRow || Row==ShutterRow))
                ChangeOption(Car,(Row==SharpRow ? SceneSharpness : MotionStrength)==10 ? -10 : 1);
            else ChangeOption(Car,!bGraphicsPage && ((Row==5 && Run.profile.settings.effects==10) ||
                 (Row==10 && ShakeStrength==100)) ? -10 : 1);
            break;
        default: break;
    }
}
void FRivGame::Back(APadCar& Car)
{
    if(Ask!=AskId::Nothing) { Ask=AskId::Nothing; bYes=false; return; }
    if(bPlate) { bPlate=false; return; }
    switch(Page)
    {
        case PageId::Garage: Ask=AskId::Exit; bYes=false; break;
        case PageId::Road: Navigate(PageId::Pause); break;
        case PageId::Pause: Navigate(PageId::Road); break;
        case PageId::Map:
            if(MapCard>=0 && !bMapFromRoad)
            {
                Navigate(PageId::Goals);
                Row=MapCard/3; Choice=MapCard%3;
                SelectDestination(Run.profile.Driver().lists.Card(Run.profile.police,MapCard).event);
                MapCard=-1;
            }
            else Navigate(bMapFromRoad ? PageId::Road : PageId::Garage);
            break;
        case PageId::Results: Enter(Car); break;
        case PageId::Friends:
            if(bBrowse) { bBrowse=false; return; }
            Navigate(ReturnTo);
            break;
        case PageId::Bindings: Navigate(PageId::Settings); Row=9; break;
        case PageId::Developer: Navigate(PageId::Road); break;
        case PageId::Settings:
            if(bRadioPage) { Navigate(PageId::Settings); Row=MusicRow; }
            else if(bGraphicsPage) { Navigate(PageId::Settings); Row=6; }
            else Navigate(ReturnTo);
            break;
        case PageId::Help: Navigate(ReturnTo); break;
        default: Navigate(PageId::Garage); break;
    }
}
void FRivGame::ReadInput(APadCar& Car,APlayerController* PC,float Dt)
{
    if(Page==PageId::Results && Run.result.busted) return;
    if(bListening)
    {
        if(PC->WasInputKeyJustPressed(EKeys::Escape)) { bListening=false; return; }
        TArray<FKey> Keys;
        EKeys::GetAllKeys(Keys);
        for(const auto& K:Keys)
        {
            if(K==EKeys::AnyKey || K.IsMouseButton() || K.IsGamepadKey() || K.IsAxis1D() || K.IsAxis2D() || K.IsAxis3D()) continue;
            if(PC->WasInputKeyJustPressed(K)) { AssignKey(K); break; }
        }
        return;
    }
    const bool MouseDown=PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
    const bool Shortcut=MouseDown && HotKey.IsValid() && Ask==AskId::Nothing;
    auto Press=[&](FKey K) { return (Shortcut && HotKey==K) || RivKeys::Press(PC,Page,K); };
    auto Held=[PC](FKey K) { return PC->IsInputKeyDown(K); };
    const bool Click=MouseDown && !Shortcut;
    if(Shortcut && HotKey==EKeys::I) { bInvite=true; return; }
    if(Shortcut && HotKey==EKeys::L) { bLeave=true; return; }
    const bool Accept=Page==PageId::Map && bMapFromRoad ?
        RivKeys::Press(PC,Page,EKeys::Enter) : Press(EKeys::Enter);
    const bool Exit=Press(EKeys::Escape) ||
        Press(EKeys::Gamepad_Special_Right);
    const bool Left=Press(EKeys::Left) || Press(EKeys::A) || Press(EKeys::Gamepad_DPad_Left);
    const bool Right=Press(EKeys::Right) || Press(EKeys::D) || Press(EKeys::Gamepad_DPad_Right);
    if(Page==PageId::Conflict)
    {
        if(Exit) { FPlatformMisc::RequestExit(false); return; }
        if(Left) Choice=0;
        if(Right) Choice=1;
        if(Click && Cursor>=0 && Cursor<2) Choice=Cursor;
        if(Accept && Storage) Storage->Resolve(*this,Car,Choice);
        return;
    }
    if(!bPlate && Ask==AskId::Nothing && !Exit)
    {
        if(Visuals && (InGarage() || Page==PageId::Road) && PC->WasInputKeyJustPressed(EKeys::F7))
        {
            Visuals->ToggleBodies();
            return;
        }
        const FKey MapKey=Bound(EKeys::Tab);
        if((Shortcut && HotKey==MapKey) || (MapKey.IsValid() && PC->WasInputKeyJustPressed(MapKey)) ||
            Press(EKeys::Gamepad_Special_Left))
        {
            if(Page==PageId::Map) { Back(Car); return; }
            if(Page==PageId::Road || Page==PageId::Garage || Page==PageId::Pause || Page==PageId::Goals)
            {
                OpenMap(!InGarage());
                return;
            }
        }
#if !UE_BUILD_SHIPPING
        if(Press(EKeys::F5) && (Page==PageId::Road || Page==PageId::Developer) && !Run.crash.Active())
        {
            if(Page==PageId::Developer) Back(Car);
            else if(Car.Lobby && Car.Lobby->Active()) Notify(RIV_TEXT("Доступно лише в соло"));
            else Navigate(PageId::Developer);
            return;
        }
#endif
        if(Page==PageId::Developer && Press(EKeys::BackSpace)) { ChangeBalance(Car,0,true); return; }
    }
    if(Page==PageId::Map && Ask==AskId::Nothing)
    {
        if(Press(PhotoKey()) || (Exit && Photo.active))
        {
            Photo.Toggle();
            if(Photo.active) Atlas.SuspendAim();
            bPanning=false;
            return;
        }
        if(Photo.active)
        {
            const bool Up=Press(EKeys::MouseScrollUp),Down=Press(EKeys::MouseScrollDown);
            if(Up!=Down)
            {
                const RivWay::Point Aim=Mouse==FVector2D(-1,-1) ? RivWay::Point{} :
                    RivWay::Point{Mouse.X-640.,Mouse.Y-360.};
                Photo.Magnify(Up ? 1.25 : .8,Aim);
            }
            if(Press(EKeys::Equals)) Photo.Magnify(1.25);
            if(Press(EKeys::Hyphen)) Photo.Magnify(.8);
            const double Triggers=PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis)-
                                  PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis);
            if(std::abs(Triggers)>.1) Photo.Magnify(std::exp(1.65*Triggers*Dt));
            if(Press(EKeys::MiddleMouseButton) || Click) { bPanning=true; PanMouse=Mouse; }
            if(bPanning)
            {
                if(!Held(EKeys::LeftMouseButton) && !Held(EKeys::MiddleMouseButton)) bPanning=false;
                else
                {
                    if(Mouse!=FVector2D(-1,-1) && PanMouse!=FVector2D(-1,-1))
                        Photo.Pan({PanMouse.X-Mouse.X,PanMouse.Y-Mouse.Y});
                    PanMouse=Mouse;
                }
            }
            const double X=PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX)+
                int(Held(EKeys::D)||Held(EKeys::Right))-int(Held(EKeys::A)||Held(EKeys::Left));
            const double Y=-PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY)+
                int(Held(EKeys::S)||Held(EKeys::Down))-int(Held(EKeys::W)||Held(EKeys::Up));
            if(X*X+Y*Y>.04) Photo.Pan({X*Dt*690.,Y*Dt*690.});
            return;
        }
        if(Photo.reveal>0) return;
    }
    if(Shortcut && (HotKey==EKeys::A || HotKey==EKeys::D || HotKey==EKeys::W || HotKey==EKeys::S))
    {
        const int Sign=(HotKey==EKeys::A || HotKey==EKeys::W) ? -1 : 1;
        if(HotKey==EKeys::W || HotKey==EKeys::S) Move(0,Sign);
        else if(Page==PageId::Settings) ChangeOption(Car,Sign);
        else Move(Sign,0);
        return;
    }
    if(Page==PageId::Map && Ask==AskId::Nothing && !Exit)
    {
        const int Wheel=int(Press(EKeys::MouseScrollUp) || Press(EKeys::Equals))-
            int(Press(EKeys::MouseScrollDown) || Press(EKeys::Hyphen));
        if(Wheel) { Atlas.Magnify(Wheel>0 ? 1.23 : 1./1.23); return; }
        const double Zoom=PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis)-
            PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis);
        if(std::abs(Zoom)>.1) Atlas.Magnify(std::exp(1.65*Zoom*Dt));
        if(Press(EKeys::Home) || Press(EKeys::End))
        {
            Filter(Atlas.filter+(Press(EKeys::Home) ? -1 : 1));
            return;
        }
        if(Press(EKeys::Gamepad_LeftThumbstick) && bMapFromRoad)
        {
            Atlas.Open(Run.event,&Car.State,Run.profile.police);
            return;
        }
        if(Click && Cursor>=RivWay::IslandGuide::Count)
        {
            Filter(Cursor-RivWay::IslandGuide::Count);
            return;
        }
        if(Click && Cursor>=0)
        {
            if(Atlas.freeAim || Cursor!=Atlas.pin || bPickSpawn || Atlas.atPlayer ||
               (RivWay::Plan(RivWay::IslandGuide::Location(Cursor,Run.profile.police))-Atlas.centre).length()*Atlas.zoom>85)
            {
                if(Atlas.desired<.7) Atlas.desired=1.2;
                bPickSpawn=false;
                Atlas.Focus(Cursor);
                if(Cursor<RivWay::EventCount) SelectDestination(Cursor);
                else PreviewRoute={};
                return;
            }
            if(!bMapFromRoad) Enter(Car);
            return;
        }
        if(Press(EKeys::MiddleMouseButton) || (Click && Cursor<0))
        {
            bPanning=true;
            DragStart=PanMouse=Mouse;
        }
        if(bPanning)
        {
            if(!Held(EKeys::LeftMouseButton) && !Held(EKeys::MiddleMouseButton))
            {
                bPanning=false;
                if(!bMapFromRoad && (DragStart-Mouse).SizeSquared()<25 && Mouse.Y>116 && Mouse.Y<564 &&
                    PC->WasInputKeyJustReleased(EKeys::LeftMouseButton))
                {
                    const double Wide=RivWay::Smooth((.79-Atlas.zoom)/.26);
                    const auto Pick=RivWay::MapPosition(Atlas.centre.x+(Mouse.X-620)/Atlas.zoom,
                        Atlas.centre.y+(Mouse.Y-337-Wide*17)/Atlas.zoom);
                    const auto Hit=RivWay::Nearest(Pick);
                    SpawnLane=RivWay::Lane::From(Hit,Hit.dir.heading());
                    Atlas.freeAim=Atlas.atPlayer=false;
                    Atlas.cursor=Atlas.target=RivWay::Plan(SpawnLane.Centre());
                    Atlas.age=0;
                    bPickSpawn=true;
                    PreviewRoute={};
                    return;
                }
            }
            else
            {
                const auto Delta=PanMouse-Mouse;
                if(Delta.SizeSquared()>0) Atlas.Pan(Delta.X,Delta.Y);
                PanMouse=Mouse;
                return;
            }
        }
        const double X=PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX);
        const double Y=PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY);
        if(X*X+Y*Y>.04) Atlas.Pan(X*Dt*690,-Y*Dt*690);
        const int DX=int(Held(EKeys::D)||Held(EKeys::Right))-int(Held(EKeys::A)||Held(EKeys::Left));
        const int DY=int(Held(EKeys::S)||Held(EKeys::Down))-int(Held(EKeys::W)||Held(EKeys::Up));
        if(DX || DY)
        {
            bPickSpawn=false;
            Atlas.Aim(DX,DY,Dt);
            return;
        }
        if(Atlas.Snap(Run.profile,Dt,Accept))
        {
            if(Atlas.pin<RivWay::EventCount) SelectDestination(Atlas.pin);
            else PreviewRoute={};
        }
    }
    if(Exit) { Back(Car); return; }
    if(bPlate)
    {
        if(Accept) { Enter(Car); return; }
        if(Press(EKeys::BackSpace) && !Plate.IsEmpty()) Plate.LeftChopInline(1);
        if(Press(EKeys::Delete)) Plate.Empty();
        for(TCHAR C='A';C<='Z' && Plate.Len()<7;++C)
            if(Press(FKey(FName(*FString::Chr(C))))) Plate.AppendChar(C);
        for(int I=0;I<10 && Plate.Len()<7;++I)
            if(Press(Digits[I])) Plate.AppendChar(TCHAR('0'+I));
        return;
    }
    if(Click && Cursor>=0 && Cursor<HitAreas.Num())
    {
        if(Ask!=AskId::Nothing) { bYes=Cursor==0; Enter(Car); return; }
        if(Page==PageId::Settings)
        {
            Row=Cursor;
            if(bRadioPage) ChangeOption(Car,Mouse.X<522 ? -1 : 1);
            else if(!bGraphicsPage && Row==6 && (Mouse.X<600 || FMath::Abs(Mouse.X-816)<108)) Enter(Car);
            else ChangeOption(Car,Mouse.X<816 ? -1 : 1);
            return;
        }
        if(Page==PageId::Help || Page==PageId::Bindings) Row=Cursor;
        if(Page==PageId::Developer)
        {
            Row=Cursor;
            ChangeBalance(Car,Row==RivWay::RecoveryRow ? 0 : Mouse.X<HitAreas[Row].GetCenter().X ? -1 : 1);
            return;
        }
        if(Page==PageId::Friends)
        {
            bBrowse=Cursor>=5;
            if(bBrowse) Choice=Cursor-5;
            else Row=Cursor;
        }
        if(Page==PageId::Garage) Home=Cursor;
        if(Page==PageId::Pause) PauseRow=Cursor;
        if(Page==PageId::Goals)
        {
            if(Cursor>=5) { Move(0,Cursor==5 ? -1 : 1); return; }
            if(Cursor>=3) { Move(Cursor==3 ? -1 : 1,0); return; }
            if(Cursor!=Choice) { Move(Cursor-Choice,0); return; }
        }
        if(Page==PageId::Cars || Page==PageId::Equipment || Page==PageId::Performance || Page==PageId::Personalise)
        {
            if(Cursor!=2)
            {
                const int Delta=Cursor-2;
                for(int I=0;I<FMath::Abs(Delta);++I) Move(Delta<0 ? -1 : 1,0);
                return;
            }
        }
        Enter(Car);
        return;
    }
    if(Accept && Page!=PageId::Road) { Enter(Car); return; }
    if(Ask!=AskId::Nothing)
    {
        if(Accept) Enter(Car);
        else if(Left || Right) bYes=!bYes;
        return;
    }
    if(Press(EKeys::BackSpace) && Page!=PageId::Road) { Back(Car); return; }
    if((Page==PageId::Garage || Page==PageId::Friends) && Press(EKeys::Gamepad_FaceButton_Top))
        { bInvite=true; return; }
    if(Page==PageId::Friends && Press(EKeys::Gamepad_FaceButton_Left)) { bLeave=true; return; }

    if(Page==PageId::Equipment && Press(EKeys::R)) { Enter(Car,true); return; }
    if(Press(EKeys::F1))
    {
        if(Page==PageId::Help) Back(Car);
        else if(Page!=PageId::Results)
        {
            ReturnTo=InGarage() ? PageId::Garage : Page==PageId::Road ? PageId::Road : PageId::Pause;
            Navigate(PageId::Help);
        }
        return;
    }
    if(InGarage() && (Press(EKeys::Q) || Press(EKeys::E)))
    {
        const int Index=RivGarage::TabIndex(Page);
        ReturnTo=PageId::Garage;
        const auto Tab=RivGarage::Tabs[Cycle(Index,Press(EKeys::E) ? 1 : -1,RivGarage::TabCount)];
        if(Tab==PageId::Map) OpenMap(false); else Navigate(Tab);
        return;
    }
    if(Page==PageId::Road) return;
    const int V=int(Held(EKeys::S)||Held(EKeys::Down)||Held(EKeys::Gamepad_DPad_Down))
        -int(Held(EKeys::W)||Held(EKeys::Up)||Held(EKeys::Gamepad_DPad_Up));
    const int H=int(Held(EKeys::D)||Held(EKeys::Right)||Held(EKeys::Gamepad_DPad_Right))
        -int(Held(EKeys::A)||Held(EKeys::Left)||Held(EKeys::Gamepad_DPad_Left));
    const int Wheel=int(Press(EKeys::MouseScrollDown))-int(Press(EKeys::MouseScrollUp));
    const int Key=V ? 2*V : H;
    Repeat-=Dt;
    if(Wheel) Move(Wheel,0);
    else if(Key && (Key!=MoveDir || Repeat<=0))
    {
        if(Page==PageId::Developer && !V) ChangeBalance(Car,H);
        else if(Page==PageId::Settings && !V) ChangeOption(Car,H);
        else Move(H,V);
        Repeat=Key!=MoveDir ? .31 : .115;
    }
    MoveDir=Key;
}

void FRivGame::FollowFinish(const RivWay::Car& State,double Dt)
{
    if(!Run.duel.Active() || Run.duel.Spectating(Solo.IsValid()) ||
       Run.phase!=RivWay::Phase::Running || Run.route.spans.empty())
    {
        DuelGPS={};
        return;
    }
    const auto End=Run.route.At(Run.route.length);
    if(!DuelGPS.Active() || DuelGPS.finishLane.edge!=End.edge || FMath::Abs(DuelGPS.finishLane.offset-End.offset)>.01)
        DuelGPS.ToFinish(RivWay::Lane::Aligned(State),End);
    else if(OnRoad()) DuelGPS.Update(State,Dt);
}

void FRivGame::Challenge(APadCar& Car)
{
    if(!Run.FreeToDuel()) return;
    if(Car.Lobby && Car.Lobby->Other())
    {
        if(!Car.Lobby->Challenge(Run,Car.State)) return;
    }
    else
    {
        if(Solo) return;
        const int Rival=Run.DuelOpponent(Car.State);
        if(Rival<0 || !Run.StartDuel(Car.State,Rival)) return;
    }
    FinishTime=NoteLife=0.;
    Dials={};
    FollowFinish(Car.State,0.);
}

void FRivGame::Drive(APadCar& Car,APlayerController* PC,float Dt,bool InputEnabled)
{
    auto Press=[&](FKey K){
        const FKey Pad=RivKeys::Button(PageId::Road,K);
        return InputEnabled && (PC->WasInputKeyJustPressed(Bound(K)) ||
            (Pad.IsValid() && PC->WasInputKeyJustPressed(Pad)));
    };
    auto& State=Car.State;
    if(InputEnabled && !Run.crash.Sliding()) ReadCamera(Car,PC);
    if(Run.profile.police)
        for(int I=0;I<2;++I) if(Press(I ? EKeys::X : EKeys::Q))
            Run.Activate(I,State);
    if(!Run.crash.Active() && Run.phase!=RivWay::Phase::Drive && Run.phase!=RivWay::Phase::Results &&
       Press(EKeys::E) && RivWay::NearbyGarage(State,42,Run.profile.police)>=0)
    {
        Workshop(Car);
        return;
    }
    if(!Run.crash.Active() && Run.phase==RivWay::Phase::Drive)
    {
        if(Press(EKeys::G)) InviteOrGuide(Car);
        if(Press(EKeys::E))
        {
            const int Id=Run.NearbyEvent(State,80);
            if(Id>0 && (Car.Lobby ? Car.Lobby->StartEvent(Run,State,Id) : Run.StartEvent(Id,State)))
            {
                FinishTime=0;
                GPS={};
                Dials={};
                Run.dirty=true;
                NoteLife=0;
                return;
            }
            if(!Run.AtStart(Id,State,false) && RivWay::NearbyGarage(State,42,Run.profile.police)>=0)
            {
                Workshop(Car);
                return;
            }
            if(Run.AtStart(Id,State) && Run.TooFastToStart(State)) Notify(SpeedHint(RivWay::RoadSession::StartLimitKmh),1.2);
            else Notify(Run.AtStart(Id,State,false) ? RIV_TEXT("Розверніть авто") : RIV_TEXT("Під’їдьте до старту"));
        }
        if(Press(EKeys::H))
        {
            if(!Run.profile.police) Challenge(Car);
            else if(!Run.Siren(State)) bLights=!bLights;
            else bLights=Run.suspects!=0;
        }
    }
    const auto Tune=Run.profile.Specs().tune;
    const auto Keys=InputEnabled ? Controls(PC,*this) : RivWay::Input{};
    Visuals->Brakes(Keys.gas,Keys.pedal,Keys.brake,State.speed);
    bSharedStep=Car.Lobby && Car.Lobby->Hosting() && Car.Lobby->Other();
    if(bLights) Run.ScanPatrol(State);
    if(bSharedStep) Car.Lobby->Lights(bLights);
    const int Steps=bSharedStep ? FMath::Max(1,FMath::CeilToInt(Dt*60.)) : 1;
    for(int I=0;I<Steps;++I)
    {
        const double H=double(Dt)/Steps;
        Run.Drive(State,H,Keys.gas,Keys.Steering(),Keys.brake,Keys.nitro,Tune,Keys.handbrake,Keys.pedal,
                  bSharedStep ? Car.Lobby->Other() : nullptr,bSharedStep ? Car.Lobby->Style().model : 0);
        if(bSharedStep) Car.Lobby->Play(Run,State,{},H,false);
    }
    FinishTime=std::max(0.,FinishTime-Dt);
    SettleEvent(Car);
}
// A menu consumes local input. The session type controls the simulation,
// including the interval from opening a lobby until a friend arrives.
static void AdvanceWorld(FRivGame& Game,APadCar& Car,APlayerController* PC,float Dt,
                         bool Online,bool Simulate,bool AllowInput)
{
    if(Online && Game.Page==PageId::Developer) Game.Navigate(PageId::Road);
    Game.bWorldPaused=!Online && !Game.OnRoad() && !Game.InGarage() && Game.Page!=PageId::Results;
    if(!Simulate || Game.Solo) return;
    const bool Control=AllowInput && Game.OnRoad();
    if(Control || (Online && !Game.InGarage() && Game.Page!=PageId::Results))
        Game.Drive(Car,PC,Dt,Control);
    else if(Game.Page==PageId::Results && !Game.Run.result.busted)
        Game.Run.CoastAfterEvent(Dt,Car.State);
    if(Game.Page==PageId::Results && Game.Run.result.busted && Game.PageAge>=(Game.Run.health>0 ? 5. : 2.4))
        Game.ReturnGarage(Car);
}

void FRivGame::Tick(APadCar& Car,APadHud* Hud,APlayerController* PC,float Dt)
{
    RivText::Use(Run.profile.settings.language);
    Dt=FMath::Clamp(Dt,.0001f,.25f);
    if(bDemo || bInputCheck) Dt=1.f/60;
    Clock+=Dt;
    PageAge+=Dt;
    SelectionAge+=Dt;
    const bool Pursued=Run.pursuit || Run.suspects || (Run.RacePolice() && Run.phase==RivWay::Phase::Running);
    Alert=RivWay::Approach(Alert,Pursued ? 1 : 0,Dt*(Pursued ? 3.5 : 2.2));
    LastPose=Car.State;
    if(Page==PageId::Goals)
    {
        for(int I=0;I<3;++I)
        {
            const bool Opening=I==Choice && PageAge>.19 && SelectionAge>.08;
            CardReveal[I]=RivWay::Approach(CardReveal[I],Opening ? 1. : 0.,Dt*(Opening ? 4.7 : 7.2));
        }
    }
    if(Page==PageId::Map)
    {
        if(Photo.active || Photo.reveal>0) Photo.Update(Dt);
        else Atlas.Update(Dt);
    }
    else if(Page==PageId::Road && Run.phase==RivWay::Phase::Drive && GPS.Active())
        GPS.Update(Car.State,Dt);
    DialogAge=Ask!=AskId::Nothing ? DialogAge+Dt : 0.;
    Slide=SlideStart*(1-RivWay::Smooth(SelectionAge/.23));
    if(Page==PageId::Cars || Page==PageId::Performance)
    {
        const auto Spec=RivWay::BuildPerformance(Model(),Look());
        for(int I=0;I<RivWay::StatCount;++I)
            if(PageAge>.07+I*.035)
                BarValues[I]+=(Spec.Bar(I)-BarValues[I])*(1-std::exp(-Dt*12));
    }
    NoteLife-=Dt;
    bool Debug=false;
    if(bDiagnostics && !Run.crash.Active() && !Solo && Hud && OnRoad() && !(Car.Lobby && Car.Lobby->Active()) &&
        (Hud->Flying() || Hud->bMap || PC->WasInputKeyJustPressed(EKeys::F4)))
    {
        if(!Hud->bTuning) Hud->Tune=Run.profile.Specs().tune;
        Hud->HandlePanel(Dt,false);
        Debug=true;
        if(Hud->Flying() || Hud->bMap)
        {
            bWorldPaused=true;
            return;
        }
    }
    if(Hud && !OnRoad()) Hud->bTuning=false;
    const bool OnScreen=!OnRoad() && !bDemo && !bCheck && !bCapture;
    if(PC->bShowMouseCursor!=OnScreen)
    {
        PC->bShowMouseCursor=OnScreen;
        if(OnScreen)
        {
            FInputModeGameAndUI Mode;
            Mode.SetHideCursorDuringCapture(false);
            Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            PC->SetInputMode(Mode);
        }
        else PC->SetInputMode(FInputModeGameOnly());
    }
    float X=0,Y=0;
    if(OnScreen && PC->GetMousePosition(X,Y))
        Mouse=FVector2D((X-UiLeft)/UiScale,(Y-UiTop)/UiScale);
    else Mouse=FVector2D(-1,-1);
    const bool Live=!bCheck && !bDemo && !bCapture;
    if(Live || bInputCheck) bPad=RivKeys::UsingPad(PC,bPad);
    bChatFrame=Live && Car.Lobby && (OnRoad() || Car.Lobby->InputOpen()) && Car.Lobby->HandleChat(PC);
    if(Live) Network(Car,PC);
    if(Live && !bChatFrame && Car.Lobby && Car.Lobby->PendingEvent() && !bListening && !bPlate &&
       Ask==AskId::Nothing && (PC->WasInputKeyJustPressed(EKeys::One) || PC->WasInputKeyJustPressed(EKeys::Two)))
    {
        const bool Join=PC->WasInputKeyJustPressed(EKeys::One);
        const int Id=Car.Lobby->Respond(Join);
        if(Join && Id>0)
        {
            if(!GPS.Build(RivWay::Lane::Under(Car.State),Id,Run.profile.police))
                Notify(RIV_TEXT("Не вдалося прокласти маршрут"));
            else Run.dirty=true;
        }
        bChatFrame=true;
    }
    const auto PriorPhase=Run.phase;
    const bool WasOnRoad=OnRoad();
    if(bInputCheck) ReadInput(Car,PC,Dt);
    else if(bCheck) CheckGame(Car);
    else if(!Gallery.IsEmpty()) InspectScenery(Car);
    else if(bDemo) Showcase(Car);
    else if(!bCapture && !Debug && !bChatFrame) ReadInput(Car,PC,Dt);
    bSharedStep=false;
    // Steam session state is authoritative even while waiting for the first guest.
    const bool Online=Car.Lobby && Car.Lobby->Active();
    AdvanceWorld(*this,Car,PC,Dt,Online,Live || bInputCheck,WasOnRoad && !Debug && !bChatFrame);
    if(bInputCheck) CheckInput(Car,PC);
    if(Live && !bSharedStep && Car.Lobby && Car.Lobby->Active()) CoDrive(Car,PC,Dt);
    if(Run.phase==RivWay::Phase::Intro && PriorPhase!=Run.phase)
    {
        GPS={}; Dials={}; FinishTime=0.; NoteLife=0.;
        if(!OnRoad() && !InGarage()) Navigate(PageId::Road);
    }
    FollowFinish(Car.State,Dt);
    CourseMarkers.Update(Run,Dt,OnRoad(),Solo.IsValid());
    if(Page==PageId::Road || (Online && !InGarage()))
        Dials.Update(Dt,Car.State,Run.profile,Run.nitro,Run.health,Run.unbanked,Run.cleared,Run.noticeTime,Run.DriftMetres());
    if(Storage && !Solo) Storage->Tick(*this,Car,Dt);
    Car.SyncPose();
    Visuals->Update(Car,*this,Dt);
    if(Audio) Audio->Update(*this,Car,Dt);
}

void FRivGame::Showcase(APadCar& Car)
{
    // Deterministic captures exercise the normal menu actions without touching
    // the local profile or contacting a friend.
    const bool PassedBeforeFrame=bCheckOK;
    const int Step=ReplayFrame/76;
    const int Frame=ReplayFrame%76;
    const TCHAR* Labels[]={TEXT("Garage"),TEXT("Cars"),TEXT("Upgrade"),TEXT("GarageTune"),
        TEXT("GarageOnline"),TEXT("Map"),TEXT("Grid"),TEXT("Pursuit"),TEXT("Pause"),
        TEXT("Police"),TEXT("Intercept"),TEXT("Goals"),TEXT("StationMenu"),TEXT("Help"),
        TEXT("Slide"),TEXT("Impact"),TEXT("Return"),TEXT("Fuel"),TEXT("Hideout"),TEXT("Beacon"),TEXT("Goal"),TEXT("Siren"),TEXT("MapZoom"),TEXT("MapWide"),TEXT("GPS"),
        TEXT("Symbols"),TEXT("Blueprints"),TEXT("Purchase"),TEXT("Nitrous"),TEXT("LockOn"),TEXT("Finish"),TEXT("Busted"),
        TEXT("Settings"),TEXT("Online"),TEXT("GarageEN"),TEXT("GarageRU"),TEXT("MapEN"),TEXT("GoalsRU"),
        TEXT("PursuitEN"),TEXT("ResultsRU"),TEXT("SettingsEN"),TEXT("ControlsRU"),
        TEXT("Coast"),TEXT("Island"),TEXT("NorthRepair"),TEXT("NorthGarage"),TEXT("PoliceMap"),TEXT("StationOnline"),TEXT("WreckLoss"),TEXT("ServiceLane"),TEXT("Repaired"),
        TEXT("GraphicsLow"),TEXT("GraphicsMedium"),TEXT("GraphicsHigh"),TEXT("GraphicsUltra"),
        TEXT("OptimizeOn"),TEXT("OptimizeOff"),TEXT("OptimizeRU"),TEXT("GraphicsCustom"),
        TEXT("GraphicsAdvanced"),TEXT("GraphicsAdvancedEN"),TEXT("GraphicsAdvancedRU"),
        TEXT("Bindings"),TEXT("DuplicateKey"),TEXT("Development"),TEXT("RoadCamera"),TEXT("Overhead"),
        TEXT("Orbit"),TEXT("Cockpit"),TEXT("Reacquired"),TEXT("EscapeBar"),TEXT("CrashPan"),TEXT("Arrest"),
        TEXT("Wreck"),TEXT("PursuitWreck"),
        TEXT("StartGate"),TEXT("LowIntro"),TEXT("PackIntro"),TEXT("OfficerIntro"),TEXT("CheckpointHUD"),
        TEXT("FinishHUD"),TEXT("Busting"),TEXT("Escaping"),TEXT("RankChoices"),TEXT("EditControls"),TEXT("Wheelspin"),TEXT("WrongWay"),TEXT("RollingFinish"),TEXT("FreeCursor"),
        TEXT("Aerial"),TEXT("BiomeJunction"),TEXT("AerialReturn"),
        TEXT("Challenge"),TEXT("DuelGPS"),TEXT("DuelRoute"),TEXT("Standings"),TEXT("JetStream"),TEXT("RearImpact"),TEXT("AfterRepair"),
        TEXT("RadioSettings"),TEXT("Radio"),TEXT("RadioEN"),TEXT("RadioRU")};
    if(Step>=int(UE_ARRAY_COUNT(Labels)) || (Step==17 && FParse::Param(FCommandLine::Get(),TEXT("RivWayMotionShots"))))
    {
        if(!FScreenshotRequest::IsScreenshotRequested())
        {
            UE_LOG(LogTemp,Display,TEXT("RivWay showcase %s"),Visuals->Ready() && bCheckOK ? TEXT("PASS") : TEXT("FAIL"));
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    auto Menu=[&](HomeItem Item) { Navigate(PageId::Garage); Home=RivGarage::Index(Item); Enter(Car); };
    auto Park=[&]() { Launch(Car,0); Workshop(Car); };
    if(Frame==0)
    {
        ProofSheet=0;
        switch(Step)
        {
            case 99: case 100: case 101: case 102:
                Park(); Menu(HomeItem::Settings);
                Row=MusicRow;
                Run.profile.settings.language=FMath::Max(0,Step-100);
                RivText::Use(Run.profile.settings.language);
                if(Step>99)
                {
                    Enter(Car);
                    Music.tracks=RivWay::Radio::All & ~(1<<7) & ~(1<<11);
                    PlayingTrack=Step==102 ? 12 : 3;
                    Row=Step==101 ? 1 : PlayingTrack+2;
                    bCheckOK&=bRadioPage;
                }
                break;
            case 1: Menu(HomeItem::Cars); Move(-1,0); break;
            case 2: Menu(HomeItem::Performance); Move(1,0); Move(1,0); break;
            case 3: Back(Car); Home=RivGarage::Index(HomeItem::Performance); break;
            case 4: Move(0,1); break;
            case 5: Menu(HomeItem::Drive); SelectDestination(2); break;
            case 6: Enter(Car); bCheckOK&=Run.StartEvent(2,Car.State); break;
            case 7:
                while(Run.phase==RivWay::Phase::Intro) Run.Tick(.1,Car.State);
                break;
            case 8: Back(Car); break;
            case 9: Park(); Menu(HomeItem::SwitchRole); NoteLife=0; break;
            case 10: Launch(Car,13); break;
            case 11: Park(); Menu(HomeItem::Goals); break;
            case 12: Back(Car); Home=0; break;
            case 13: ReturnTo=PageId::Garage; Navigate(PageId::Help); break;
            case 14:
            {
                Run.profile.ChangeCareer(false);
                Launch(Car,1);
                while(Run.phase==RivWay::Phase::Intro) Run.Tick(.1,Car.State);
                // Position this demonstration between the grid and first
                // traffic car so the shot measures a slide, not a rear end.
                Run.route.At(20).Place(Car.State,3.5);
                Car.State.speed=43;
                Run.nitro*=.43;
                break;
            }
            case 15:
                // A survivable impact exercises the crash shot, body wear
                // and skid marks instead of cutting straight to a wreck.
                Car.State.railSpeed=46; Car.State.contact=true;
                Car.State.railIncoming=Car.State.Direction()*Car.State.speed-
                    RivWay::Point{std::cos(Car.State.heading),std::sin(Car.State.heading)}.normal()*6.;
                Run.Tick(1./60,Car.State);
                break;
            case 16:
                if(Run.crash.Active()) Run.Tick(Run.crash.remaining,Car.State);
                break;
            case 49: case 50:
            {
                const auto& Stop=RivWay::Roadside()[RivWay::GarageCount];
                Car.State={};
                Stop.lane.Ahead(Step==49 ? -47. : -13.).Place(Car.State,Stop.bay->edge+6);
                Run.Begin(0,Car.State,true);
                Run.noticeTime=0; Run.clock=10;
                Navigate(PageId::Road);
                if(Step==50)
                {
                    Run.health=65;
                    Car.State.speed=17.;
                    for(int I=0;I<30;++I) Run.Drive(Car.State,1./60,0,0,false,false,Run.profile.Specs().tune);
                    bCheckOK&=Run.notice==RivWay::Notice::Repaired && Run.ServiceWait()>11.;
                }
                break;
            }
            case 17: case 18:
            {
                Car.State={};
                const auto& Stop=RivWay::Roadside()[Step==17 ? RivWay::GarageCount : 0];
                Stop.lane.Ahead(Step==17 ? -52. : -29.).Place(Car.State,2.5);
                Run.Begin(0,Car.State,true);
                Run.noticeTime=0; Run.clock=10;
                break;
            }
            case 22:
                Park(); Run.profile.ChangeCareer(false);
                Menu(HomeItem::Drive); SelectDestination(1); Atlas.Magnify(1.63); NoteLife=0;
                break;
            case 23:
                Atlas.Magnify(.24);
                Atlas.Pan((768-Atlas.target.x)*Atlas.zoom,(512-Atlas.target.y)*Atlas.zoom);
                break;
            case 24:
                Launch(Car,LastGarage); OpenMap(true); Filter(6); RouteTo(Car); Back(Car); NoteLife=0;
                break;
            case 25:
                Navigate(PageId::Garage);
                ProofSheet=1;
                break;
            case 26:
                ProofSheet=2;
                break;
            case 27:
                Menu(HomeItem::Cars);
                Move(1,0);
                Enter(Car);
                break;
            case 28:
                Menu(HomeItem::Performance);
                Move(-1,0);
                break;
            case 29:
                Launch(Car,2);
                Run.phase=RivWay::Phase::Running;
                Run.countdown=Run.noticeTime=0;
                Run.cleared=4;
                Run.heat=5; Run.unbanked=23100; Run.multiplier=3;
                Run.elapsed=32.65;
                Run.progress=Run.route.Gate(4)+14;
                Run.route.At(Run.progress).Place(Car.State,2.);
                Car.State.speed=52;
                break;
            case 39:
                Run.profile.settings.language=2;
                [[fallthrough]];
            case 30:
                Launch(Car,3);
                Run.phase=RivWay::Phase::Running;
                Run.countdown=0; Run.elapsed=31.45;
                Run.cleared=Run.Mission().gates-1;
                // Sample a real crossing. A single teleport from the grid is
                // intentionally rejected by the swept checkpoint test.
                Run.route.At(Run.route.length-16).Place(Car.State,2.);
                Car.State.speed=58;
                for(int I=0;I<5 && Run.phase==RivWay::Phase::Running;++I)
                    Run.Drive(Car.State,1./60,1,0,false,false,Run.profile.Specs().tune);
                bCheckOK&=Run.phase==RivWay::Phase::Results && Run.result.medal==3;
                SettleEvent(Car);
                FinishTime=2.6;
                break;
            case 31:
                Launch(Car,4);
                Run.phase=RivWay::Phase::Running;
                Run.unbanked=8000;
                for(int I=0;I<1500 && Run.phase!=RivWay::Phase::Results;++I) Run.Drive(Car.State,1./60,0,0,true,false,Run.profile.Specs().tune);
                bCheckOK&=Run.result.busted;
                Navigate(PageId::Results);
                break;
            case 32:
                Park(); Run.profile.ChangeCareer(false); Menu(HomeItem::Settings); NoteLife=0;
                break;
            case 33: Menu(HomeItem::Online); Notify(RIV_TEXT("Список оновлено")); break;
            case 48: case 73: case 74:
                Run.profile.ChangeCareer(false);
                Launch(Car,Step==48 ? 1 : Step==73 ? 0 : 2);
                if(Step!=73) Run.phase=RivWay::Phase::Running;
                Run.elapsed=42; Run.unbanked=12800; Run.health=0;
                Run.Tick(.016,Car.State); Run.Tick(RivWay::CrashShot::Duration,Car.State);
                bCheckOK&=Run.result.busted && Run.result.lost==12800 && Run.health==0;
                bCheckOK&=Run.notice==RivWay::Notice::Wrecked && Run.value==int(Step==74);
                Navigate(PageId::Results);
                break;
            case 34: NoteLife=0; Menu(HomeItem::Settings); ChangeOption(Car,1); Back(Car); Home=RivGarage::Index(HomeItem::Online); break;
            case 35: Menu(HomeItem::Settings); ChangeOption(Car,1); Back(Car); Home=1; break;
            case 36: Menu(HomeItem::Settings); ChangeOption(Car,-1); Menu(HomeItem::Drive); SelectDestination(1); break;
            case 37: Menu(HomeItem::Settings); ChangeOption(Car,1); Menu(HomeItem::Goals); break;
            case 38:
                Menu(HomeItem::Settings); ChangeOption(Car,-1); Row=1; ChangeOption(Car,1);
                Launch(Car,2);
                while(Run.phase==RivWay::Phase::Intro) Run.Tick(.1,Car.State);
                break;
            case 40: Park(); Menu(HomeItem::Settings); ChangeOption(Car,-1); Row=2; NoteLife=0; break;
            case 41: Row=0; ChangeOption(Car,1); Navigate(PageId::Help); break;
            case 42:
                Run.profile.ChangeCareer(false);
                Run.profile.settings={};
                Menu(HomeItem::Drive); SelectDestination(65); NoteLife=0;
                break;
            case 43:
                SelectDestination(58); Atlas.Magnify(.24);
                Atlas.Pan((768-Atlas.target.x)*Atlas.zoom,(512-Atlas.target.y)*Atlas.zoom);
                break;
            case 44: case 45:
            {
                Car.State={};
                const auto& Stop=RivWay::Roadside()[Step==44 ? RivWay::GarageCount+20 : 5];
                Stop.lane.Ahead(Step==44 ? -74. : -40.).Place(Car.State,Step==44 ? 5. : 2.5);
                Run.Begin(0,Car.State,true);
                Navigate(PageId::Road);
                Run.noticeTime=0; Run.clock=10;
                break;
            }
            case 46:
                Park(); Run.profile.ChangeCareer(true);
                Menu(HomeItem::Drive); SelectDestination(91);
                Atlas.Magnify(.24); Atlas.Pan((768-Atlas.target.x)*Atlas.zoom,(512-Atlas.target.y)*Atlas.zoom);
                break;
            case 47:
                Menu(HomeItem::Online);
                bCheckOK&=Page==PageId::Friends && Run.profile.police;
                break;
            case 58:
                Move(0,-1);
                ChangeOption(Car,1);
                bCheckOK&=Row==6 && Display.custom;
                Run.profile.settings.language=0;
                RivText::Use(0);
                break;
            case 59: case 60: case 61:
                if(Step==59) Enter(Car);
                Row=Step==59 ? 0 : Step==60 ? 6 : 7;
                Run.profile.settings.language=Step-59;
                RivText::Use(Step-59);
                bCheckOK&=Page==PageId::Settings && bGraphicsPage && Display.custom;
                break;
            case 55: case 56: case 57:
                if(Step==55) Move(0,1);
                if(bOptimizeRendering!=(Step!=56)) ChangeOption(Car,1);
                Run.profile.settings.language=Step-55;
                RivText::Use(Run.profile.settings.language);
                bCheckOK&=Page==PageId::Settings && Row==7 && bOptimizeRendering==(Step!=56);
                NoteLife=0;
                break;
            case 51: case 52: case 53: case 54:
                if(Step==51)
                {
                    Park(); Run.profile.ChangeCareer(false); Menu(HomeItem::Settings);
                    Row=6;
                    Display.SelectProfile(Run.profile.settings.graphics,RivWay::Graphics::Low);
                    ApplyRendering();
                }
                else ChangeOption(Car,1);
                Run.profile.settings.language=(Step-51)%3;
                RivText::Use(Run.profile.settings.language);
                bCheckOK&=Page==PageId::Settings && Row==6 && Run.profile.settings.graphics==Step-51;
                NoteLife=0;
                break;
            case 62:
                Run.profile.settings={}; Menu(HomeItem::Settings); Row=9; Enter(Car); Row=8; break;
            case 63: AssignKey(EKeys::A); break;
            case 64: Launch(Car,0); bDiagnostics=true; Navigate(PageId::Developer); break;
            case 65: case 66: case 67: case 68:
                Launch(Car,1);
                Run.phase=RivWay::Phase::Running; Run.countdown=0;
                Run.progress=Run.route.Gate(1)-94.;
                Run.route.At(Run.progress).Place(Car.State,2.1);
                CameraMode=Step-65; OrbitYaw=122; OrbitPitch=-7; Car.FollowMode=-1;
                break;
            case 69: case 70:
                CameraMode=0; Launch(Car,2); Run.phase=RivWay::Phase::Running; Run.countdown=0;
                if(Step==69) { Run.chaseBanner=.65; Run.reacquired=true; }
                else Run.escape=3.6;
                break;
            case 71:
                Car.State.speed=32; Car.State.contact=true; Car.State.railSpeed=68;
                Car.State.railIncoming=Car.State.Direction()*68+Car.State.Direction().normal()*42;
                Run.Tick(.01,Car.State); break;
            case 72:
                Launch(Car,4); Run.phase=RivWay::Phase::Running; Run.unbanked=8000;
                for(int I=0;I<1500 && Run.phase!=RivWay::Phase::Results;++I) Run.Drive(Car.State,1./67,0,0,true,false,Run.profile.Specs().tune);
                bCheckOK&=Run.result.busted; Navigate(PageId::Results); break;
            case 21:
                Run.profile.ChangeCareer(true);
                Launch(Car,0);
                Run.Siren(Car.State);
                for(int I=0;I<160;++I) Run.Drive(Car.State,1./60,1,0,false,true,Run.profile.Specs().tune);
                break;
            case 75: case 86:
                Run.profile.ChangeCareer(false);
                Launch(Car,0);
                Run.Depart(0,RivWay::StartLine(1),Car.State);
                if(Step==86) Car.State.heading+=RivWay::Pi;
                Car.State.x-=std::cos(Car.State.heading)*28;
                Car.State.y-=std::sin(Car.State.heading)*28;
                break;
            case 76: case 77: case 78:
                Run.profile.ChangeCareer(Step==78);
                Launch(Car,Step==78 ? 33 : 1);
                for(int I=0;I<(Step==76 ? 72 : Step==77 ? 188 : 144);++I) Run.Tick(1./60,Car.State);
                break;
            case 81: case 82:
                Launch(Car,22);
                while(Run.phase==RivWay::Phase::Intro) Run.Tick(1./60,Car.State);
                if(Step==81) Run.arrest=RivWay::balance.arrestTime*.63;
                else Run.escape=RivWay::balance.escapeTime*.63;
                break;
            case 83: Park(); Menu(HomeItem::Goals); Row=8; Choice=0; break;
            case 84: ReturnTo=PageId::Garage; Navigate(PageId::Help); break;
            case 85: Launch(Car,0); break;
            case 87:
                Launch(Car,1);
                Run.phase=RivWay::Phase::Running;
                Run.countdown=0;
                Run.elapsed=147.31;
                Run.cleared=Run.Mission().gates-1;
                Run.progress=Run.route.Gate(Run.cleared+1)-2;
                Run.route.At(Run.progress).Place(Car.State,2.);
                Car.State.speed=49;
                Run.Tick(.001,Car.State);
                for(int I=0;I<15 && Run.phase==RivWay::Phase::Running;++I)
                    Run.Drive(Car.State,1./60,1,0,false,false,Run.profile.Specs().tune);
                SettleEvent(Car);
                bCheckOK&=OnRoad() && Run.phase==RivWay::Phase::Drive && FinishTime>0 && Car.State.speed>40;
                {
                    const RivWay::Point Before{Car.State.x,Car.State.y};
                    const int Earnings=Run.unbanked;
                    for(int I=0;I<18;++I)
                        Drive(Car,nullptr,1.f/60,false);
                    const RivWay::Point After{Car.State.x,Car.State.y};
                    bCheckOK&=(After-Before).length()>10. && Run.unbanked==Earnings &&
                        FinishTime>3. && FinishTime<FinishDuration && OnRoad();
                }
                Run.health*=.43;
                break;
            case 88:
                OpenMap(true);
                Atlas.Aim(1,.45,.29);
                break;
            case 89: Photo.Toggle(); break;
            case 90:
                Photo.Magnify(3.5);
                Photo.Pan({212.*Photo.desired,-57.*Photo.desired});
                break;
            case 91:
                Photo.Toggle();
                bCheckOK&=Page==PageId::Map && !Photo.active && Atlas.freeAim;
                break;
            case 92:
            {
                Run.profile.ChangeCareer(false);
                Launch(Car,0);
                const auto Lane=RivWay::StartLine(1).Ahead(273.);
                Lane.Place(Car.State,1.8);
                Car.State.speed=31.;
                for(auto& B:Run.bots) { B.active=false; B.retired=0.; }
                auto& Rival=Run.bots[RivWay::CivilCount];
                Rival={}; Rival.active=true; Rival.role=RivWay::Role::Racer;
                Rival.model=4; Rival.paint=2;
                Rival.lane=Lane.Ahead(16.);
                Rival.lane.Place(Rival.body,-2.);
                Rival.body.speed=33.;
                Rival.health=Rival.Specs(Run.profile).armour;
                Run.duel.offer=RivWay::CivilCount;
                Run.duel.seconds=5.2;
                break;
            }
            case 93:
                Challenge(Car);
                bCheckOK&=Run.duel.Active() && DuelGPS.Active() && Run.route.gates==1;
                Run.noticeTime=0.;
                break;
            case 94:
                OpenMap(true);
                break;
            case 95:
            {
                Launch(Car,1,true);
                Run.cleared=1;
                Run.progress=Run.route.Gate(2)-81.;
                Run.route.At(Run.progress).Place(Car.State,1.8);
                Car.State.speed=46.;
                Run.elapsed=Run.progress/43.;
                for(int I=0;I<Run.grid;++I)
                {
                    auto& B=Run.bots[RivWay::CivilCount+I];
                    B.progress=Run.progress+14.+12.*I;
                    B.lane=Run.route.At(B.progress);
                    B.lane.Place(B.body,I%2 ? 2.8 : -2.8);
                    B.body.speed=47.;
                }
                break;
            }
            case 96:
                Run.Cruise(Car.State);
                Run.boosting=true;
                Run.nitro*=.68;
                break;
            case 97:
                Run.boosting=false;
                Run.health*=.51;
                Car.State.Dent(Car.State.Direction()*(-1.),.39);
                Car.State.Dent(Car.State.Direction().normal(),.10);
                break;
            case 98:
                Run.health=Run.profile.Specs().armour;
                Car.State.dents=0;
                break;
            case 79: case 80: Run.profile.ChangeCareer(false); [[fallthrough]];
            case 19: case 20:
            {
                Launch(Car,1);
                Run.phase=RivWay::Phase::Running;
                Run.countdown=0;
                Run.cleared=Step==19 || Step==79 ? 1 : Run.Mission().gates-1;
                Run.progress=Run.route.Gate(Run.cleared+1)-85;
                Run.elapsed=Run.progress/54.;
                Run.route.At(Run.progress).Place(Car.State,2.);
                Car.State.speed=54;
                break;
            }
        }
    }
    if(Step==85) Run.Drive(Car.State,1./60,1,0,true,false,Run.profile.Specs().tune,false,1.);
    if(Step>=92 && Step<=98) Run.clock+=1./60;
    if(Step==29) Run.escape=Frame/18.;
    if(Step==14) Run.Drive(Car.State,1./120,1,-.72,Frame<30,false,Run.profile.Specs().tune,Frame<30);
    if(Step==15 || Step==71) Run.Tick(1./60,Car.State);
    if(Step==16) Run.Drive(Car.State,1./60,1,0,false,false,Run.profile.Specs().tune);
    if(Step==6 || Step==7 || Step==10 || Step==38)
    {
        const int Samples=Step==10 ? 6 : Step==7 || Step==38 ? 4 : 1;
        for(int I=0;I<Samples;++I)
        {
            const RivWay::Point Here{Car.State.x,Car.State.y};
            const auto Aim=Run.route.At(Run.progress+25).At(2);
            const double Error=std::remainder((Aim-Here).heading()-Car.State.heading,2*RivWay::Pi);
            Run.Drive(Car.State,1./60,1,(Error>.01)-(Error<-.01),false,Frame>49,Run.profile.Specs().tune);
        }
    }
    const bool PulseSample=Step==7 && (Frame==13 || Frame==30 || Frame==48);
    const bool Transition=(Step>=72 && Step<=74 && (Frame==11 || Frame==22)) || ((Step==11 || Step==37) && (Frame==9 || Frame==17 || Frame==22)) ||
        (Step==0 && (Frame==4 || Frame==21 || Frame==42)) ||
        (Step==1 && (Frame==7 || Frame==15)) || (Step==5 && (Frame==6 || Frame==22));
    if(Frame==69 || PulseSample || Transition)
    {
        FString Root=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots/Showcase"));
        IFileManager::Get().MakeDirectory(*Root,true);
        const auto File=FString(Labels[Step])+(PulseSample || Transition ? FString::FromInt(Frame) : FString())+TEXT(".png");
        FScreenshotRequest::RequestScreenshot(Root/File,false,false);
        if(Step==14) bCheckOK&=Car.State.Drifting() && Visuals->Skidding();
        if(Step==15) bCheckOK&=Run.crash.Sliding() && Run.health>0 && Visuals->Skidding();
        if(Step>=92 && Step<=98)
        {
            if(Step==93 || Step==94) bCheckOK&=DuelGPS.Active() && Run.Position()==2;
            if(Step==95) bCheckOK&=Run.grid>=4 && Run.Position()==Run.grid+1 && CourseMarkers.current.Visible();
            if(Step==96) bCheckOK&=Visuals->TrailSummary().Contains(TEXT("jets=1"));
            if(Step==97 || Step==98) bCheckOK&=(bool(Car.State.dents)==(Step==97));
            UE_LOG(LogTemp,Display,TEXT("RivWay race shot %s | GPS=%.0f place=%d dents=%03x %s"),
                Labels[Step],DuelGPS.length,Run.Position(),uint32(Car.State.dents),*Visuals->TrailSummary());
        }
        if(Step==14 || Step==15 || Step==16)
            UE_LOG(LogTemp,Display,TEXT("RivWay showcase %s | drift=%d slip=%.2f impact=%d speed=%.1f"),
                Labels[Step],int(Car.State.Drifting()),Car.State.slip,int(Run.crash.Active()),Car.State.speed*3.6);
    }
    if(PassedBeforeFrame && !bCheckOK)
        UE_LOG(LogTemp,Error,TEXT("RivWay showcase failed at %s step=%d frame=%d"),Labels[Step],Step,Frame);
    ++ReplayFrame;
}

void FRivGame::CheckGame(APadCar& Car)
{
    // Run on a clean, non-persistent profile. Exercise presentation and menu
    // transitions in the actual game world in addition to the headless bot.
    auto Check=[&](bool Good,const TCHAR* What)
    {
        UE_LOG(LogTemp,Display,TEXT("RivWay check %s %s"),What,Good ? TEXT("PASS") : TEXT("FAIL"));
        bCheckOK&=Good;
    };
    auto Menu=[&](HomeItem Item) { Navigate(PageId::Garage); Home=RivGarage::Index(Item); Enter(Car); };
    auto& P=Run.profile;
    const int N=ReplayFrame++;
    if(N==0)
    {
        Check(FDriveLobby::CheckGroup(),TEXT("local-lobby-host-guest-starts"));
        Check(RivText::Validate(),TEXT("translation-dictionary"));
        Check(FRivAudio::Verify(Car),TEXT("stereo-feedback"));
        Check(RivKeys::Button(PageId::Road,EKeys::E)==EKeys::Gamepad_DPad_Up &&
            RivKeys::Button(PageId::Road,EKeys::H)==EKeys::Gamepad_DPad_Left &&
            !RivKeys::Button(PageId::Map,EKeys::SpaceBar).IsValid() &&
            RivKeys::Button(PageId::Map,PhotoKey())==EKeys::Gamepad_RightThumbstick &&
            RivKeys::Button(PageId::Map,EKeys::End)==EKeys::Gamepad_FaceButton_Top &&
            RivKeys::Button(PageId::Friends,EKeys::I)==EKeys::Gamepad_FaceButton_Top &&
            !RivKeys::Button(PageId::Map,EKeys::I).IsValid(),TEXT("controller-hints"));
        Check(Visuals->Ready() && InGarage() && P.bank==25000,TEXT("fleet"));
        Check(FProgressStore::Verify(*this,Car,FParse::Param(FCommandLine::Get(),TEXT("RivWayCloudTest"))),TEXT("storage"));
        Menu(HomeItem::Settings);
        Check(Page==PageId::Settings && P.settings.language==0,TEXT("settings-page"));
        ChangeOption(Car,1); Check(P.settings.language==1 && RivText::Format(TEXT("Ранг   %d"),7)==TEXT("Rank   7"),TEXT("english"));
        ChangeOption(Car,1); Check(P.settings.language==2 && RivText::Upper(RIV_TEXT("Налаштування"))==TEXT("НАСТРОЙКИ"),TEXT("russian"));
        ChangeOption(Car,1); Move(0,1); Enter(Car);
        Move(0,1); Enter(Car);
        Check(P.settings.language==0 && P.settings.miles && !P.settings.glitch && Distortion()==0,TEXT("display-options"));
        Move(0,1); Move(0,1); Move(0,1); ChangeOption(Car,1);
        Check(Row==5 && P.settings.effects==7,TEXT("audio-volume"));
        for(int I=0;I<5;++I) ChangeOption(Car,1);
        Check(P.settings.effects==10,TEXT("audio-limit"));
        Enter(Car); ChangeOption(Car,-1); Move(0,1);
        Check(P.settings.effects==0 && Row==6,TEXT("audio-mute"));
        const int SavedLevel=P.settings.graphics;
        for(int I=1;I<=RivWay::Graphics::ProfileCount;++I)
        {
            ChangeOption(Car,1);
            Check(GraphicsMode()==(SavedLevel+I)%RivWay::Graphics::ProfileCount,TEXT("graphics-level"));
        }
        Enter(Car);
        Check(bGraphicsPage && Row==0,TEXT("advanced-graphics"));
        ChangeOption(Car,1);
        Check(Display.custom && Picture().distance==(SavedLevel+1)%RivWay::Graphics::Count &&
            P.settings.graphics==SavedLevel,TEXT("local-custom-graphics"));
        Row=RivWay::Graphics::SceneScale;
        if(Display.gpu.adaptive)
        {
            ChangeOption(Car,1);
            Check(Picture().Adaptive(Display.gpu) && Picture().Percent(Display.gpu)==100.f,TEXT("adaptive-scene"));
            ChangeOption(Car,-1);
            Check(!Picture().Adaptive(Display.gpu) && Picture().scale==0,TEXT("fixed-scene"));
        }
        ChangeOption(Car,-1);
        Check(Picture().scale==1,TEXT("scene-scale"));
        const auto SavedWeather=Atmosphere;
        const int SavedSharpness=SceneSharpness;
        Row=SharpRow;
        ChangeOption(Car,-11);
        Check(SceneSharpness==0,TEXT("no-sharpen"));
        ChangeOption(Car,12);
        Check(SceneSharpness==10,TEXT("sharpen-clamp"));
        ChangeOption(Car,SavedSharpness-10);
        Check(Atmosphere==SavedWeather && SceneSharpness==SavedSharpness && Picture().scale==1,
              TEXT("independent-sharpness"));
        Move(0,1);
        const int SavedShutter=MotionStrength, SavedLook=ColourLook;
        ChangeOption(Car,-12);
        Check(Row==ShutterRow && MotionStrength==0,TEXT("motion-off"));
        ChangeOption(Car,11);
        Check(MotionStrength==10,TEXT("motion-clamp"));
        Enter(Car);
        Check(MotionStrength==0,TEXT("motion-wrap"));
        ChangeOption(Car,SavedShutter);
        Move(0,1);
        for(int I=1;I<=RivWay::DriveLight::Looks;++I)
        {
            ChangeOption(Car,1);
            Check(Row==GradeRow && ColourLook==(SavedLook+I)%RivWay::DriveLight::Looks,TEXT("scene-grade"));
        }
        Check(SceneSharpness==SavedSharpness && MotionStrength==SavedShutter && Atmosphere==SavedWeather &&
              Picture().scale==1,TEXT("independent-optics"));
        Move(0,1);
        Check(Row==SunRow,TEXT("sun-row"));
        for(int I=1;I<=RivWay::Weather::PeriodCount;++I)
        {
            ChangeOption(Car,1);
            Check(Atmosphere.period==(SavedWeather.period+I)%RivWay::Weather::PeriodCount,TEXT("time-of-day"));
        }
        Move(0,1);
        Check(Row==FrontRow,TEXT("weather-settings"));
        for(int I=1;I<=RivWay::Weather::ForecastCount;++I)
        {
            ChangeOption(Car,-1);
            Check(Atmosphere.forecast==(SavedWeather.forecast+RivWay::Weather::ForecastCount-I)%
                RivWay::Weather::ForecastCount,TEXT("weather-front"));
        }
        Move(0,1);
        Check(Row==0 && Atmosphere==SavedWeather && Picture().scale==1,TEXT("independent-weather"));
        Back(Car);
        Check(!bGraphicsPage && Row==6 && Page==PageId::Settings,TEXT("graphics-back"));
        for(int I=0;I<RivWay::Graphics::ProfileCount && GraphicsMode()!=SavedLevel;++I) ChangeOption(Car,-1);
        Check(Picture().scale==0,TEXT("preset-restore"));
        Move(0,1);
        const bool InitialGPU=bOptimizeRendering;
        Check(Row==7,TEXT("optimization-row"));
        ChangeOption(Car,-1);
        Check(bOptimizeRendering!=InitialGPU && P.settings.graphics==SavedLevel,TEXT("optimization-off-on"));
        Enter(Car);
        Check(bOptimizeRendering==InitialGPU && !Storage,TEXT("optimization-restore"));
        Move(0,1);
        Check(P.settings.graphics==SavedLevel && Row==8 && P.settings.tint==60,TEXT("tint-default"));
        ChangeOption(Car,-1); Move(0,1); Enter(Car);
        Check(P.settings.tint==55 && Page==PageId::Bindings,TEXT("bindings-tab"));
        Row=8;
        AssignKey(EKeys::A);
        Check(Ask==AskId::Rebind && PreviousAction==2,TEXT("duplicate-key"));
        Back(Car);
        Check(Bound(EKeys::A)==EKeys::A && Bound(EKeys::Tab)==EKeys::Tab,TEXT("cancel-rebind"));
        AssignKey(EKeys::A); bYes=true; Confirm(Car);
        Check(!Bound(EKeys::A).IsValid() && Bound(EKeys::Tab)==EKeys::A,TEXT("confirm-rebind"));
        InitBindings(false);
        Back(Car); Move(0,1);
        Check(Row==10 && ShakeStrength==70,TEXT("shake-default"));
        ChangeOption(Car,-10); Check(!ShakeStrength,TEXT("shake-off"));
        ChangeOption(Car,10); Enter(Car); Check(!ShakeStrength,TEXT("shake-wrap"));
        ChangeOption(Car,7); Move(0,1);
        Check(Row==MusicRow,TEXT("radio-entry"));
        const auto InitialRadio=Music;
        Enter(Car);
        Check(bRadioPage && Row==0 && !bGraphicsPage,TEXT("radio-open"));
        Enter(Car); Check(!Music.enabled,TEXT("radio-off"));
        Enter(Car); Move(0,1); ChangeOption(Car,-10);
        Check(!Music.level && P.settings.effects==0,TEXT("separate-music-gain"));
        ChangeOption(Car,InitialRadio.level);
        for(int I=0;I<RivWay::Radio::Count;++I)
        {
            Move(0,1); Enter(Car);
            Check(!Music.Has(I) && Row==I+2,TEXT("radio-exclude"));
            ChangeOption(Car,-1);
        }
        Check(Music==InitialRadio,TEXT("radio-restore"));
        Back(Car); Check(!bRadioPage && Row==MusicRow,TEXT("radio-back"));
        Move(0,1); Check(Row==LobbyRow && LobbyLimit==10,TEXT("lobby-default"));
        ChangeOption(Car,110); Check(LobbyLimit==100,TEXT("lobby-max"));
        ChangeOption(Car,-110); Check(LobbyLimit==2,TEXT("lobby-min"));
        ChangeOption(Car,8); Move(0,1);
        Check(Row==CheckRow && DriveChecks==2,TEXT("normal-validation"));
        for(int Mode:{3,0,1,2}) { ChangeOption(Car,1); Check(DriveChecks==Mode,TEXT("validation-mode")); }
        Move(0,1);
        Check(Row==0,TEXT("settings-wrap"));
        P.settings={};
        Back(Car); Menu(HomeItem::Online);
        Check(Page==PageId::Friends && InGarage() && !P.police,TEXT("online-page"));
        Move(0,-1); Check(Row==4,TEXT("online-backwards"));
        Back(Car);
        Check(Page==PageId::Garage && Home==RivGarage::Index(HomeItem::Online),TEXT("online-return"));
        Menu(HomeItem::Cars);
    }
    if(N<10) Choice=N;
    else if(N==10)
    {
        Choice=0; Move(-1,0);
        Check(Choice==0,TEXT("garage-first-model"));
        Move(RivWay::ModelsPerCareer+3,0); Move(1,0);
        Check(Choice==9,TEXT("garage-last-model"));
        Enter(Car);
        Check(P.bank==25000 && P.selected==0 && !P.cars[9].owned && Page==PageId::Cars &&
              Ask==AskId::Nothing,TEXT("starter-flagship-locked"));
    }
    else if(N==11)
    {
        Choice=2;
        P.bank=RivWay::Fleet[Choice].price+7000;
        Enter(Car); Enter(Car);
        Check(P.selected==2 && P.Current().owned && P.bank==7000,TEXT("purchase"));
        const double StockNitro=P.Specs().nitro;
        Menu(HomeItem::Performance);
        Move(-1,0); Enter(Car); Enter(Car);
        Check(P.Current().levels[5]==1 && P.bank==5500 &&
              FMath::IsNearlyEqual(P.Specs().nitro,StockNitro+.4,1.e-6),TEXT("upgrade"));
    }
    else if(N==12)
    {
        // Exercise preserved data directly on the throwaway QA profile.
        P.ChangeCareer(true);
        Slot=0;
        Navigate(PageId::Garage);
        Home=RivGarage::Count(P.police)-1;
        Enter(Car);
        Move(1,0);
        Check(Page==PageId::Equipment && Choice==int(RivWay::Gadget::Spikes),TEXT("patrol-menu"));
        Enter(Car); Enter(Car);
        Check(P.Current().slots[0]==RivWay::Gadget::Spikes && P.bank==3000,TEXT("loadout"));
        P.ChangeCareer(false);
        Navigate(PageId::Personalise);
        Move(1,0); Enter(Car); Move(0,1); Move(1,0); Enter(Car); Move(0,1); Move(1,0); Enter(Car);
        Move(0,1); Enter(Car); Plate=TEXT("RW42"); Enter(Car);
        Check(P.Current().rims==1 && P.Current().stripe==1 && P.Current().plate[2]=='4',TEXT("styling"));
        Menu(HomeItem::Goals); Move(1,0);
        OpenMap(false);
        Check(Atlas.pin==22 && Page==PageId::Map,TEXT("list-map-preview"));
        Back(Car);
        Check(Page==PageId::Goals && Choice==1 && Destination==22,TEXT("map-back-to-list"));
        Enter(Car);
        Check(P.Driver().lists.active==1 && P.Driver().contract==22,TEXT("speedlist"));
        Menu(HomeItem::Drive); Enter(Car);
        Check(OnRoad() && Run.phase==RivWay::Phase::Drive && Run.AtStart(22,Car.State),TEXT("map-departure"));
        const auto StartPose=Car.State;
        Car.State.heading+=RivWay::Pi;
        Check(!Run.StartEvent(22,Car.State),TEXT("wrong-direction"));
        Car.State=StartPose;
        Car.State.speed=20.;
        Check(!Run.StartEvent(22,Car.State),TEXT("start-speed-limit"));
        Car.State.speed=10.;
        Check(Run.StartEvent(22,Car.State) && Car.State.x==StartPose.x && Car.State.y==StartPose.y,TEXT("in-place-start"));
        Check(!InGarage() && Run.event==22 && Run.phase==RivWay::Phase::Intro && Run.grid==5,TEXT("grid"));
    }
    else if(N==13)
    {
        const RivWay::Point Before{Car.State.x,Car.State.y};
        while(Run.phase==RivWay::Phase::Intro) Run.Tick(.2,Car.State);
        Check(Car.State.speed>0 && (RivWay::Point{Car.State.x,Car.State.y}-Before).length()>10 &&
              !Run.elapsed,TEXT("coasting-intro"));
        for(int I=0;I<140;++I) Run.Drive(Car.State,1./60,1,0,false,true,P.Specs().tune);
        Check(Run.nitro<P.Specs().nitro && Run.ActivePolice()>0 && Car.State.speed>8,TEXT("pursuit"));
        const double X=Car.State.x,Time=Run.elapsed;
        Back(Car); OpenMap(true); Back(Car);
        Check(OnRoad() && Run.elapsed==Time && X==Car.State.x,TEXT("resume-map"));
        Workshop(Car);
        Check(OnRoad() && Run.pursuit && Car.State.x==X,TEXT("remote-garage-blocked"));
        Back(Car); PauseRow=3; Enter(Car); bYes=true; Confirm(Car);
        Check(OnRoad() && Run.pursuit && Run.ActivePolice()>0 && Run.phase==RivWay::Phase::Drive,TEXT("abandon-preserves-chase"));
        Launch(Car,4);
    }
    else if(N==14)
    {
        Run.unbanked=1100;
        for(int I=0;I<1500 && Run.phase!=RivWay::Phase::Results;++I) Run.Drive(Car.State,1./60,0,0,true,false,Run.profile.Specs().tune);
        Check(Run.result.busted && Run.unbanked==0 && Run.result.lost==1100,TEXT("busted"));
        Navigate(PageId::Results);
    }
    else if(N==15)
    {
        Enter(Car);
        Check(Page==PageId::Results,TEXT("arrest-no-retry"));
        PageAge=4.9;
        AdvanceWorld(*this,Car,nullptr,.016f,false,true,false);
        Check(Page==PageId::Results,TEXT("arrest-shot-duration"));
        PageAge=5.;
        AdvanceWorld(*this,Car,nullptr,.016f,false,true,false);
        Check(InGarage() && Run.health>0,TEXT("arrest-to-garage"));
        Launch(Car,0); Workshop(Car);
        Menu(HomeItem::SwitchRole);
        Check(P.police && P.selected==RivWay::FirstCar(true) && P.standby==2 && P.bank==3000 && P.Driver().contract==13,TEXT("police"));
        Launch(Car,LastGarage);
        Check(RivWay::NearbyGarage(Car.State,42,true)==0 && RivWay::NearbyGarage(Car.State)<0,TEXT("post-spawn"));
        Car.State.speed=35.;
        Workshop(Car);
        Check(OnRoad(),TEXT("post-speed-blocked"));
        Car.State.speed=0.;
        Workshop(Car);
        Check(InGarage(),TEXT("post-bank"));
        Menu(HomeItem::Drive); Enter(Car);
        Check(Run.StartEvent(13,Car.State) && Run.event==13 && Run.RacePolice() && Run.grid==1,TEXT("intercept"));
    }
    else if(N>=16 && N<16+RivWay::EventCount)
    {
        const int Id=N-16;
        P.ChangeCareer(RivWay::Events[Id].Police());
        Launch(Car,Id);
        Check(Run.event==Id && OnRoad() && Run.health==P.Specs().armour,TEXT("start"));
    }
    else if(N==16+RivWay::EventCount)
    {
        Launch(Car,10);
        GuideHome(Car);
        Run.unbanked=3210; Run.pursuit=true;
        const int Balance=Run.profile.bank;
        Workshop(Car);
        Check(InGarage() && !GPS.Active(),TEXT("local-garage-clears-gps"));
        Launch(Car,LastGarage);
        OpenMap(true); SelectDestination(0);
        const double X=Car.State.x;
        Enter(Car);
        Check(Page==PageId::Map && Car.State.x==X && GPS.goal==0 && LastGarage==10,TEXT("garage-pin-stays-open"));
        Photo.Toggle();
        Photo.Magnify(2.);
        Photo.Pan({263.,44.});
        Photo.Update(.4);
        Check(Photo.reveal==1. && Photo.centre.x>800. && Atlas.pin==0 && GPS.goal==0 &&
              Car.State.x==X,TEXT("aerial-preserves-destination"));
        Photo.Toggle();
        Photo.Update(.4);
        Check(Photo.reveal==0. && Page==PageId::Map && GPS.goal==0,TEXT("exit-aerial"));
        Enter(Car);
        Check(!GPS.Active() && Page==PageId::Map,TEXT("enter-removes-pin"));
        Back(Car);
        Run.health=0; Run.unbanked=1070;
        Run.Tick(.016,Car.State);
        Check(!Run.crash.Active() && Run.phase==RivWay::Phase::Results,TEXT("instant-wreck"));
        Check(Run.result.busted && Run.health==0 && Run.result.lost==1070 && !Run.unbanked,TEXT("wreck-loss"));
        Check(Run.notice==RivWay::Notice::Wrecked && Run.value==0,TEXT("wreck-outside-pursuit"));
        Navigate(PageId::Results); Back(Car);
        Check(Page==PageId::Results,TEXT("wreck-no-retry"));
        PageAge=2.4;
        AdvanceWorld(*this,Car,nullptr,.016f,false,true,false);
        Check(InGarage() && Run.health>0,TEXT("wreck-to-garage"));
        Launch(Car,10); Workshop(Car);
        Check(LastGarage==10 && Run.profile.bank==Balance+3210 && !Run.pursuit && !Run.unbanked,TEXT("hideout-bank"));
        Launch(Car,LastGarage); OpenMap(true); Filter(6); Enter(Car); Back(Car);
        Check(OnRoad() && GPS.Active() && GPS.goal>=RivWay::EventCount,TEXT("map-to-service"));
        Run.unbanked=1750;
        const int Bank=P.bank;
        Back(Car); PauseRow=2; Enter(Car);
        Check(Ask==AskId::Forfeit,TEXT("return-confirmation"));
        bYes=true; Confirm(Car);
        Check(InGarage() && P.bank==Bank && !Run.unbanked,TEXT("return-loss"));
        Launch(Car,0);
        OpenMap(true); SelectDestination(13);
        const auto From=Car.State;
        Enter(Car);
        Check(Page==PageId::Map && Run.phase==RivWay::Phase::Drive && GPS.goal==13 &&
            From.x==Car.State.x && From.y==Car.State.y,TEXT("event-gps-only"));
        Back(Car);
        P.ChangeCareer(false);
        Launch(Car,0);
        auto& Rival=Run.bots[RivWay::CivilCount];
        Rival.active=true; Rival.role=RivWay::Role::Racer; Rival.health=125.;
        Rival.lane=RivWay::Lane::Aligned(Car.State).Ahead(16.);
        Rival.lane.Place(Rival.body,-2.);
        Rival.body.speed=25.; Car.State.speed=22.;
        const auto PreviousPin=GPS.goal;
        const auto Entry=Car.State;
        Challenge(Car);
        Check(Run.duel.Active() && Run.Entrants()==2 && Run.route.gates==1 && DuelGPS.Active() &&
              Car.State.x==Entry.x && Car.State.y==Entry.y,TEXT("duel-at-speed"));
        if(Run.duel.Active())
        {
            const auto Goal=Run.route.At(Run.route.length).Centre();
            Check(DuelGPS.Active() && (DuelGPS.path.back()-Goal).length()<.01,TEXT("duel-finish-route"));
            RivWay::StartLine(3).Place(Car.State,2.1);
            FollowFinish(Car.State,.8);
            Check(DuelGPS.Active() && (DuelGPS.path.back()-Goal).length()<.01 &&
                  (DuelGPS.path.front()-RivWay::Point{Car.State.x,Car.State.y}).length()<4.,TEXT("duel-detour"));
            Run.Cruise(Car.State);
            FollowFinish(Car.State,0.);
            Check(!DuelGPS.Active() && GPS.goal==PreviousPin,TEXT("duel-preserves-pin"));
        }
        Launch(Car,2);
        while(Run.phase==RivWay::Phase::Intro) Run.Tick(.1,Car.State);
        RivWay::StartLine(10).Place(Car.State,1.7);
        Check(Run.phase==RivWay::Phase::Running && Run.pursuit,TEXT("race-to-garage-setup"));
        Car.State.speed=-7.;
        Workshop(Car);
        Check(OnRoad() && Run.phase==RivWay::Phase::Running && Run.pursuit,TEXT("garage-reverse-blocked"));
        Car.State.speed=0.;
        Workshop(Car);
        Check(InGarage() && Run.phase==RivWay::Phase::Drive && !Run.pursuit && !Run.grid &&
              !GPS.Active() && LastGarage==10,TEXT("garage-in-event-and-pursuit"));
        GPS={};
        RivWay::ScenarioBot Bot(2);
        // Reach the moving checkpoint fixture without cutting across
        // the faster patrol alongside the driver.
        for(int Frame=0;Frame<4000 && !Bot.done && Bot.game.cleared<2;++Frame)
            Bot.Drive(RivWay::ScenarioBot::Passing::HoldClearLane);
        Run=Bot.game; Car.State=Bot.player;
        Navigate(PageId::Road);
        Check(Run.cleared>=2 && Run.phase==RivWay::Phase::Running && Car.State.speed>1,TEXT("mid-event"));
        auto Compare=[&]()
        {
            RivWay::SaveBlob Data; Data.car=Car.State; Data.run=Run;
            return Data.Encode();
        };
        for(auto MenuPage:{PageId::Pause,PageId::Map,PageId::Settings})
        {
            ReturnTo=PageId::Pause;
            if(MenuPage==PageId::Map) OpenMap(true);
            else Navigate(MenuPage);
            const auto Time=Run.elapsed,World=Run.clock,StartX=Car.State.x,StartY=Car.State.y;
            AdvanceWorld(*this,Car,nullptr,.05f,false,true,false);
            Check(bWorldPaused && Time==Run.elapsed && World==Run.clock && StartX==Car.State.x && StartY==Car.State.y,
                  TEXT("solo-menu-freeze"));
            AdvanceWorld(*this,Car,nullptr,.05f,true,true,false);
            Check(!bWorldPaused && Time<Run.elapsed && World<Run.clock && (StartX!=Car.State.x || StartY!=Car.State.y),
                  TEXT("empty-lobby-advances"));
            Navigate(PageId::Road);
        }
        const auto Before=Compare();
        Visit(Car);
        Back(Car); PauseRow=6; Enter(Car);
        Check(Page==PageId::Settings && !InGarage(),TEXT("guest-settings"));
        Back(Car); Back(Car);
        Run.profile.bank=12000;
        Run.Begin(0,Car.State);
        Restore(Car);
        Check(!Solo && Page==PageId::Pause && Before==Compare(),TEXT("visit-and-return"));
        Navigate(PageId::Road);
        if(bLobbyCheck && Car.Lobby)
        {
            Solo=MakeShared<FSoloDrive>();
            Solo->Pose=Car.State; Solo->Run=Run;
            LobbyTestStart=FPlatformTime::Seconds();
            Car.Lobby->Control(true,false,true);
        }
        else if(bLobbyCheck) Check(false,TEXT("Steam offline for lobby test"));
    }
    else if(bLobbyCheck && Solo)
    {
        if(Car.Lobby)
        {
            Car.Lobby->Control(false,false,true);
            Car.Lobby->Play(Run,Car.State,{},1./60,true);
            if(Car.Lobby->Active() && !Car.Lobby->Hosting() && FPlatformTime::Seconds()-LobbyTestStart<24) return;
        }
        Check(Car.Lobby && Car.Lobby->Hosting(),TEXT("private-lobby"));
        if(Car.Lobby) Car.Lobby->Control(false,true,true);
        RivWay::SaveBlob Before,After;
        Before.run=Solo->Run; Before.car=Solo->Pose; After.run=Run; After.car=Car.State;
        Check(Car.Lobby && !Car.Lobby->Active() && Before.Encode()==After.Encode(),TEXT("no-reset-on-lobby"));
        Solo.Reset();
    }
    else
    {
        if(FParse::Param(FCommandLine::Get(),TEXT("RivWayAudioTest")))
            Check(Audio && Audio->Playing(),TEXT("audio-mixer"));
        UE_LOG(LogTemp,Display,TEXT("RivWay gameplay test %s"),bCheckOK ? TEXT("PASS") : TEXT("FAIL"));
        FPlatformMisc::RequestExit(false);
    }
}
