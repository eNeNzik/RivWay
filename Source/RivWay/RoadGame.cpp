#include "RoadGame.h"
#include "RoadAudio.h"
#include "RoadKeys.h"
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
RivWay::Input Controls(APlayerController* PC,bool Debug)
{
    auto Down=[PC](FKey K){return PC->IsInputKeyDown(K);};
    auto Press=[PC](FKey K){return PC->WasInputKeyJustPressed(K);};
    const double Forward=(Down(EKeys::W) || (!Debug && Down(EKeys::Up))) ? 1. :
        PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis);
    const double Reverse=(Down(EKeys::S) || (!Debug && Down(EKeys::Down))) ? 1. :
        PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis);
    RivWay::Input Keys;
    Keys.Pedals(Forward,Reverse,Down(EKeys::SpaceBar) || Down(EKeys::Gamepad_FaceButton_Left));
    Keys.turn=int(Down(EKeys::D)||(!Debug && Down(EKeys::Right)))-
        int(Down(EKeys::A)||(!Debug && Down(EKeys::Left)));
    const double Stick=PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
    if(!Keys.turn && std::abs(Stick)>.13)
        Keys.axis=std::copysign(RivWay::Limit((std::abs(Stick)-.13)/.87,0,1),Stick);
    Keys.nitro=Down(EKeys::LeftShift) || Down(EKeys::RightShift) || Down(EKeys::Gamepad_FaceButton_Bottom);
    Keys.first=Press(EKeys::Q)||Press(EKeys::Gamepad_LeftShoulder);
    Keys.second=Press(EKeys::X)||Press(EKeys::Gamepad_RightShoulder);
    Keys.reset=Press(EKeys::R)||Press(EKeys::Gamepad_FaceButton_Top);
    return Keys;
}
}
struct FSoloDrive
{
    RivWay::RoadSession Run;
    RivWay::Car Pose;
    ERivPage Page=PageId::Garage,Back=PageId::Garage;
    bool Resume=false,High=false,FromRoad=false;
    int Destination=0;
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
    if(bDemo && FParse::Param(FCommandLine::Get(),TEXT("RivWayDriftShot"))) ReplayFrame=14*76;
    if(bDemo && FParse::Param(FCommandLine::Get(),TEXT("RivWayProof"))) ReplayFrame=25*76;
    if(bDemo && FParse::Param(FCommandLine::Get(),TEXT("RivWayMenus"))) ReplayFrame=32*76;
    if(bDemo && FParse::Param(FCommandLine::Get(),TEXT("RivWayIsland"))) ReplayFrame=42*76;
    if(bDemo && FParse::Param(FCommandLine::Get(),TEXT("RivWayGraphicsPage"))) ReplayFrame=51*76;
    bInputCheck=FParse::Param(FCommandLine::Get(),TEXT("RivWayInputTest"));
    bCheck=bInputCheck || FParse::Param(FCommandLine::Get(),TEXT("RivWayGameTest"));
    bLobbyCheck=bCheck && FParse::Param(FCommandLine::Get(),TEXT("RivWayLobbyTest"));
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
        Audio->Start(Car,TestAudio);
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
    if(bGraphicsPage)
    {
        if(Display.Change(Options.graphics,Row,Direction))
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
        case 4: Car.bHighView=!Car.bHighView; break;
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
    Solo->Run=Run; Solo->Pose=Car.State; Solo->High=Car.bHighView;
    Solo->Route=MoveTemp(GPS); GPS={};
    Solo->Page=Page; Solo->Back=ReturnTo; Solo->Resume=bResume;
    Solo->Destination=Destination; Solo->FromRoad=bMapFromRoad;
    Run=RivWay::RoadSession();
    Run.profile=Solo->Run.profile;
    Run.Begin(0,Car.State);
    bResume=false;
    bMapFromRoad=false;
    Navigate(PageId::Road);
    Notify(RIV_TEXT("Їдемо разом   /   L   повернутися до свого заїзду"),5);
}
void FRivGame::Restore(APadCar& Car)
{
    if(!Solo) return;
    Run=MoveTemp(Solo->Run);
    GPS=MoveTemp(Solo->Route);
    Car.State=Solo->Pose; Car.bHighView=Solo->High;
    ReturnTo=Solo->Back; bResume=Solo->Resume; bMapFromRoad=Solo->FromRoad;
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
    const bool Invite=bInvite || (!bPlate && PC->WasInputKeyJustPressed(EKeys::I));
    const bool Leave=bLeave || (!bPlate && PC->WasInputKeyJustPressed(EKeys::L));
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
    if(Car.Lobby && Car.Lobby->Visiting()) Visit(Car);
    else if(Solo) Restore(Car);
}
void FRivGame::CoDrive(APadCar& Car,APlayerController* PC,float Dt)
{
    if(!Car.Lobby) return;
    RivWay::Input Keys;
    if(Solo && OnRoad() && !Run.crash.Active())
    {
        auto Held=[PC](FKey Key){ return PC->IsInputKeyDown(Key); };
        auto Press=[PC](FKey Key){ return PC->WasInputKeyJustPressed(Key); };
        if(Press(EKeys::C) || Press(EKeys::Gamepad_DPad_Down)) Car.bHighView=!Car.bHighView;
        bLookBack=Held(EKeys::B) || Held(EKeys::Gamepad_RightThumbstick);
        Keys=Controls(PC,false);
    }
    else Keys.brake=true;
    Car.Lobby->Play(Run,Car.State,Keys,Dt,!OnRoad());
    if(Solo && !Car.Lobby->Visiting()) Restore(Car);
}
bool FRivGame::InGarage() const
{
    if(Page==PageId::Map) return !bMapFromRoad;
    if(Page==PageId::Help || Page==PageId::Friends || Page==PageId::Settings) return ReturnTo==PageId::Garage;
    return Page!=PageId::Road && Page!=PageId::Pause && Page!=PageId::Results;
}
double FRivGame::Distortion() const
{
    if(!Run.profile.settings.glitch || !(InGarage() || Page==PageId::Map) || Ask!=AskId::Nothing || Page==PageId::Conflict) return 0;
    auto Burst=[](double Age,double Window)
    {
        const double U=Age/Window;
        if(U<0 || U>=1) return 0.;
        return (1-U)*(.68+.32*std::sin(27*U));
    };
    double Signal=Burst(PageAge,.20);
    if(Page==PageId::Map) Signal=FMath::Max(Signal,.82*Burst(Atlas.age,.16));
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
    bGraphicsPage=false;
    Row=0;
    Choice=0;
    PageAge=SelectionAge=Slide=SlideStart=Repeat=DialogAge=0;
    for(auto& Value:BarValues) Value=0;
    bPlate=false;
    bPanning=false;
    Ask=AskId::Nothing;
    Cursor=-1;
    HotKey=FKey();
    bBrowse=false;
    bRefresh=Next==PageId::Friends;
    Friends.Reset();
    HitAreas.Reset();
    Page=Next;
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
}
void FRivGame::Filter(int Next)
{
    if(!Atlas.ChangeFilter(Run.profile,Next)) { Notify(RIV_TEXT("Немає подій за цим фільтром")); return; }
    if(Atlas.pin<RivWay::EventCount) SelectDestination(Atlas.pin);
    else PreviewRoute={};
}
void FRivGame::RouteTo(APadCar& Car)
{
    if(Solo || (bMapFromRoad && Run.phase!=RivWay::Phase::Drive))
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
    const auto From=bMapFromRoad || bResume ? RivWay::Lane::Under(Car.State) : RivWay::StartLine(LastGarage,Run.profile.police);
    if(!GPS.Build(From,Atlas.pin,Run.profile.police)) { Notify(RIV_TEXT("Не вдалося прокласти маршрут")); return; }
    if(bMapFromRoad) Navigate(PageId::Road); else Resume(Car);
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
        case AskId::Forfeit: return RIV_TEXT("Здатися й втратити незбережені SP?");
        case AskId::Exit: return RIV_TEXT("Зберегти гру й вийти?");
        default: return {};
    }
}
void FRivGame::Move(int Direction,int Vertical)
{
    const int Step=Vertical ? Vertical : Direction;
    if(!Step) return;
    SelectionAge=0;
    if(Ask!=AskId::Nothing) { bYes=!bYes; return; }
    auto& P=Run.profile;
    switch(Page)
    {
        case PageId::Garage: Home=Cycle(Home,Step,RivGarage::RowCount); break;
        case PageId::Settings: Row=Cycle(Row,Step,OptionCount); break;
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
            Atlas.Step(P,Step);
            if(Atlas.pin<RivWay::EventCount) SelectDestination(Atlas.pin);
            else PreviewRoute={};
            break;
        case PageId::Cars: Choice=Cycle(Choice,Step,RivWay::CarCount); break;
        case PageId::Equipment:
            if(Vertical)
            {
                Slot=1-Slot;
                Choice=int(P.Current().slots[Slot]);
            }
            else Choice=Cycle(Choice,Step,RivWay::GadgetCount);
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
    bResume=false;
    bMapFromRoad=false;
    Path=0;
    Navigate(PageId::Road);
    NoteLife=0;
    Run.dirty=true;
    Car.SyncPose();
}
void FRivGame::Workshop(APadCar& Car)
{
    const int Nearby=RivWay::NearbyGarage(Car.State,42,Run.profile.police);
    if(!OnRoad() || Solo || Run.phase!=RivWay::Phase::Drive || Run.crash.Active() || Run.health<=0 || Nearby<0) return;
    LastGarage=Nearby;
    Run.pursuit=false;
    GPS={};
    if(Run.unbanked>0)
        Notify(RivText::Format(TEXT("На рахунок зараховано   +%d SP"),Run.unbanked),3.5);
    Run.Bank();
    Run.Cruise(Car.State);
    Car.State.speed=Car.State.yawRate=Car.State.slip=Car.State.steer=0;
    Car.State.driftSide=Car.State.brakeWindow=Car.State.coastWindow=0;
    Car.State.lateralG=Car.State.longitudinalG=0;
    Run.health=Run.profile.Specs().armour;
    Run.nitro=Run.profile.Specs().nitro;
    bResume=true;
    Home=0;
    Navigate(PageId::Garage);
    Save(Car);
}
void FRivGame::GuideHome(APadCar& Car)
{
    const auto& Pose=Car.State;
    if(Solo || Run.phase!=RivWay::Phase::Drive || Run.crash.Active()) return;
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
void FRivGame::Resume(APadCar& Car)
{
    if(!bResume) { Launch(Car,LastGarage); return; }
    Run.Cruise(Car.State);
    Run.health=Run.profile.Specs().armour;
    Run.nitro=Run.profile.Specs().nitro;
    for(int I=0;I<2;++I)
        Run.ammo[I]=2+Run.profile.Current().tech[int(Run.profile.Current().slots[I])];
    Navigate(PageId::Road);
    bResume=false;
    Run.dirty=true;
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
        case AskId::Abandon: case AskId::Forfeit:
            if(Action==AskId::Forfeit) { Run.unbanked=0; Run.multiplier=1; }
            if(Page==PageId::Map) { Launch(Car,Destination); return; }
            if(Page==PageId::Pause && PauseRow==2) { Launch(Car,Run.event); return; }
            Run.pursuit=false;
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
            if(Home<0 || Home>=RivGarage::RowCount) return;
            switch(RivGarage::Rows[Home])
            {
                case HomeItem::Drive: OpenMap(false); break;
                case HomeItem::Settings: ReturnTo=PageId::Garage; Navigate(PageId::Settings); break;
                case HomeItem::Goals: Navigate(PageId::Goals); break;
                case HomeItem::Cars: Navigate(PageId::Cars); break;
                case HomeItem::Equipment: Navigate(PageId::Equipment); break;
                case HomeItem::Style: Navigate(PageId::Personalise); break;
                case HomeItem::Performance: Navigate(PageId::Performance); break;
                case HomeItem::Online: ReturnTo=PageId::Garage; Navigate(PageId::Friends); break;
                case HomeItem::SwitchRole:
                    P.police=!P.police;
                    // Switching careers from a banked workshop session uses
                    // the district's other entrance on the next departure.
                    bResume=false;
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
                Notify(Row>P.Driver().lists.Unlocked(P.police) ? RIV_TEXT("Завершіть список попереднього розділу") :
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
            if(!Extra && P.Current().Equip(Slot,RivWay::Gadget(Choice)))
            {
                Run.dirty=true;
                Notify(RivText::Format(TEXT("Пристрій встановлено   /   %s"),Slot ? TEXT("X") : TEXT("Q")));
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
            if(Atlas.atPlayer) { Back(Car); return; }
            if(Atlas.RouteOnly())
            { RouteTo(Car); return; }
            if(bMapFromRoad && Run.pursuit) { Ask=AskId::Forfeit; bYes=false; }
            else if(bMapFromRoad && Run.phase!=RivWay::Phase::Drive) { Ask=AskId::Abandon; bYes=false; }
            else Launch(Car,Destination);
            break;
        case PageId::Pause:
            if(PauseRow==0) Navigate(PageId::Road);
            if(PauseRow==1) OpenMap(true);
            if(PauseRow==2)
            {
                if(Run.phase==RivWay::Phase::Drive) { Run.Recover(Car.State); Navigate(PageId::Road); }
                else { Ask=Run.pursuit ? AskId::Forfeit : AskId::Abandon; bYes=false; }
            }
            if(PauseRow==3)
            {
                if(Run.phase==RivWay::Phase::Drive) GuideHome(Car);
                else { Ask=Run.pursuit ? AskId::Forfeit : AskId::Abandon; bYes=false; }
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
            Run.Cruise(Car.State);
            Navigate(PageId::Road);
            Run.dirty=true;
            break;
        case PageId::Friends: OnlineAction(Car); break;
        case PageId::Settings:
            if(!bGraphicsPage && Row==6)
            {
                Navigate(PageId::Settings);
                bGraphicsPage=true;
            }
            else ChangeOption(Car,!bGraphicsPage && Row==5 && Run.profile.settings.effects==10 ? -10 : 1);
            break;
        case PageId::Help: Back(Car); break;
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
        case PageId::Settings:
            if(bGraphicsPage) { Navigate(PageId::Settings); Row=6; }
            else Navigate(ReturnTo);
            break;
        case PageId::Help: Navigate(ReturnTo); break;
        default: Navigate(PageId::Garage); break;
    }
}
void FRivGame::ReadInput(APadCar& Car,APlayerController* PC,float Dt)
{
    if(!Solo && Page==PageId::Road && Run.crash.Active()) return;
    const bool MouseDown=PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
    const bool Shortcut=MouseDown && HotKey.IsValid() && Ask==AskId::Nothing;
    auto Press=[&](FKey K) { return (Shortcut && HotKey==K) || RivKeys::Press(PC,Page,K); };
    auto Held=[PC](FKey K) { return PC->IsInputKeyDown(K); };
    const bool Click=MouseDown && !Shortcut;
    if(Shortcut && HotKey==EKeys::I) { bInvite=true; return; }
    if(Shortcut && HotKey==EKeys::L) { bLeave=true; return; }
    const bool Accept=Press(EKeys::Enter);
    const bool Exit=Press(EKeys::Escape) ||
        Press(EKeys::Gamepad_Special_Right) || Press(EKeys::RightMouseButton);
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
        if(Press(EKeys::SpaceBar) && !Atlas.atPlayer) { RouteTo(Car); return; }
        if(Press(EKeys::Tab) && bMapFromRoad)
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
            if(Cursor!=Atlas.pin || Atlas.atPlayer || Solo ||
               (RivWay::Plan(RivWay::IslandGuide::Location(Cursor,Run.profile.police))-Atlas.centre).length()*Atlas.zoom>85)
            {
                if(Atlas.desired<.7) Atlas.desired=1.2;
                Atlas.Focus(Cursor);
                if(Cursor<RivWay::EventCount) SelectDestination(Cursor);
                else PreviewRoute={};
                return;
            }
            Enter(Car);
            return;
        }
        if(Press(EKeys::MiddleMouseButton) || (Click && Cursor<0))
        {
            bPanning=true;
            PanMouse=Mouse;
        }
        if(bPanning)
        {
            if(!Held(EKeys::LeftMouseButton) && !Held(EKeys::MiddleMouseButton)) bPanning=false;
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
    }
    if(Solo && Page!=PageId::Friends)
    {
        if(Exit || Accept || Press(EKeys::M) || Press(EKeys::F1))
        {
            if(!OnRoad()) Navigate(PageId::Road);
            else if(Press(EKeys::M)) OpenMap(true);
            else if(!Accept) { ReturnTo=PageId::Road; Navigate(Press(EKeys::F1) ? PageId::Help : PageId::Friends); }
        }
        return;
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
            if(!bGraphicsPage && Row==6 && (Mouse.X<600 || FMath::Abs(Mouse.X-816)<108)) Enter(Car);
            else ChangeOption(Car,Mouse.X<816 ? -1 : 1);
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
    if(Press(EKeys::SpaceBar) && Page==PageId::Garage) { Resume(Car); return; }
    if(Press(EKeys::U) && Page==PageId::Equipment) { Enter(Car,true); return; }
    if(Press(EKeys::R) && Page==PageId::Results && Run.Kind()!=RivWay::Event::Cruise) { Launch(Car,Run.event); return; }
    if(Solo && Page==PageId::Friends && (Press(EKeys::M) || Press(EKeys::F1))) { Back(Car); return; }
    if(Press(EKeys::M))
    {
        if(Page==PageId::Map) { Back(Car); return; }
        if(Page!=PageId::Results) { OpenMap(!InGarage()); return; }
    }
    if(Press(EKeys::F1))
    {
        if(Page==PageId::Help) Back(Car);
        else if(Page!=PageId::Results)
        {
            ReturnTo=InGarage() ? PageId::Garage : PageId::Pause;
            Navigate(PageId::Help);
        }
        return;
    }
    if(InGarage() && (Press(EKeys::PageUp) || Press(EKeys::PageDown)))
    {
        const int Index=RivGarage::TabIndex(Page);
        ReturnTo=PageId::Garage;
        const auto Tab=RivGarage::Tabs[Cycle(Index,Press(EKeys::PageDown) ? 1 : -1,RivGarage::TabCount)];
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
        if(Page==PageId::Settings && !V) ChangeOption(Car,H);
        else Move(H,V);
        Repeat=Key!=MoveDir ? .31 : .115;
    }
    MoveDir=Key;
}

void FRivGame::Drive(APadCar& Car,APadHud* Hud,APlayerController* PC,float Dt)
{
    auto Press=[PC](FKey K){ return RivKeys::Press(PC,PageId::Road,K); };
    auto Held=[PC](FKey K){ return PC->IsInputKeyDown(K); };
    const bool Debug=Hud && Hud->bTuning;
    if(!Run.crash.Active() && !Debug && Run.phase==RivWay::Phase::Drive &&
       (Press(EKeys::G) || Press(EKeys::E)) && RivWay::NearbyGarage(Car.State,42,Run.profile.police)>=0)
    {
        Workshop(Car);
        return;
    }
    if(!Run.crash.Active() && !Debug && Press(EKeys::G) && Run.phase==RivWay::Phase::Drive)
        GuideHome(Car);
    if(Press(EKeys::C)) Car.bHighView=!Car.bHighView;
    bLookBack=Held(EKeys::B) || Held(EKeys::Gamepad_RightThumbstick);
    auto& State=Car.State;
    if(!Run.crash.Active() && Run.phase==RivWay::Phase::Drive && !Run.pursuit)
    {
        if(Press(EKeys::E))
        {
            const int Id=Run.NearbyEvent(State,80);
            if(Id>0) { Launch(Car,Id); return; }
            Notify(RIV_TEXT("Під’їдьте до старту або натисніть M"));
        }
        if(Press(EKeys::H) && Run.profile.police) Run.Siren(State);
        else if(Press(EKeys::H) && Run.NearbyRival(State,105)>=0)
        {
            Launch(Car,5,true);
            return;
        }
    }
    const auto Tune=Debug ? Hud->Tune : Run.profile.Specs().tune;
    const auto Keys=Controls(PC,Debug);
    if(Run.phase!=RivWay::Phase::Intro)
    {
        if(Keys.reset) Run.Recover(State);
        if(Keys.first) Run.Activate(0,State);
        if(Keys.second) Run.Activate(1,State);
    }
    bSharedStep=Car.Lobby && Car.Lobby->Hosting() && Car.Lobby->Other();
    const int Steps=bSharedStep ? FMath::Max(1,FMath::CeilToInt(Dt*60.)) : 1;
    for(int I=0;I<Steps;++I)
    {
        const double H=double(Dt)/Steps;
        Run.Drive(State,H,Keys.gas,Keys.Steering(),Keys.brake,Keys.nitro,Tune,Keys.brake,Keys.pedal,
                  bSharedStep ? Car.Lobby->Other() : nullptr,bSharedStep ? Car.Lobby->Style().model : 0);
        if(bSharedStep) Car.Lobby->Play(Run,State,{},H,false);
    }
    if(Run.phase==RivWay::Phase::Results)
    {
        Navigate(PageId::Results);
        Run.dirty=true;
    }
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
    if(Page==PageId::Map) Atlas.Update(Dt);
    else if(Page==PageId::Road && !Solo && Run.phase==RivWay::Phase::Drive && GPS.Active())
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
    if(bDiagnostics && !Run.crash.Active() && !Solo && Hud && OnRoad() && (Hud->Flying() || Hud->bTuning || Hud->bMap ||
        PC->WasInputKeyJustPressed(EKeys::F4) || PC->WasInputKeyJustPressed(EKeys::F5)))
    {
        if(!Hud->bTuning) Hud->Tune=Run.profile.Specs().tune;
        Hud->HandlePanel(Dt,false);
        Debug=true;
        if(Hud->Flying() || Hud->bMap)
        {
            if(Car.Lobby && Car.Lobby->Hosting()) Car.Lobby->Play(Run,Car.State,{},Dt,true);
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
    if(Live) Network(Car,PC);
    const bool WasOnRoad=OnRoad();
    if(bInputCheck) ReadInput(Car,PC,Dt);
    else if(bCheck) CheckGame(Car);
    else if(!Gallery.IsEmpty()) InspectScenery(Car);
    else if(bDemo) Showcase(Car);
    else if(!bCapture && !Debug) ReadInput(Car,PC,Dt);
    bSharedStep=false;
    if((Live || bInputCheck) && !Solo && WasOnRoad && OnRoad()) Drive(Car,Hud,PC,Dt);
    if(bInputCheck) CheckInput(Car,PC);
    if(Live && !bSharedStep && Car.Lobby && Car.Lobby->Active()) CoDrive(Car,PC,Dt);
    if(Page==PageId::Road)
        Dials.Update(Dt,Car.State,Run.profile,Run.nitro,Run.health,Run.unbanked,Run.cleared,Run.noticeTime,Run.DriftMetres());
    if(Audio) Audio->Update(*this,Car);
    if(Storage && !Solo) Storage->Tick(*this,Car,Dt);
    Car.SyncPose();
    Visuals->Update(Car,*this,Dt);
}

void FRivGame::Showcase(APadCar& Car)
{
    // Deterministic captures exercise the normal menu actions without touching
    // the local profile or contacting a friend.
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
        TEXT("GraphicsAdvanced"),TEXT("GraphicsAdvancedEN"),TEXT("GraphicsAdvancedRU")};
    if(Step>=int(UE_ARRAY_COUNT(Labels)))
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
            case 1: Menu(HomeItem::Cars); Move(-1,0); break;
            case 2: Menu(HomeItem::Performance); Move(1,0); Move(1,0); break;
            case 3: Back(Car); Home=RivGarage::Index(HomeItem::Performance); break;
            case 4: Move(0,1); break;
            case 5: Menu(HomeItem::Drive); SelectDestination(2); break;
            case 6: Enter(Car); break;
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
                Run.profile.police=false;
                Launch(Car,1);
                while(Run.phase==RivWay::Phase::Intro) Run.Tick(.1,Car.State);
                // Position this demonstration between the grid and first
                // traffic car so the shot measures a slide, not a rear end.
                Run.route.At(47).Place(Car.State,3.5);
                Car.State.speed=43;
                Run.nitro*=.43;
                break;
            }
            case 15:
                Car.State.railSpeed=88; Car.State.contact=true;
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
                Park(); Run.profile.police=false;
                Menu(HomeItem::Drive); SelectDestination(1); Atlas.Magnify(1.63); NoteLife=0;
                break;
            case 23:
                Atlas.Magnify(.24);
                Atlas.Pan((768-Atlas.target.x)*Atlas.zoom,(512-Atlas.target.y)*Atlas.zoom);
                break;
            case 24:
                Filter(6); RouteTo(Car); NoteLife=0;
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
                Navigate(PageId::Results);
                break;
            case 31:
                Launch(Car,4);
                Run.phase=RivWay::Phase::Running;
                Run.unbanked=8000;
                for(int I=0;I<1500 && Run.phase!=RivWay::Phase::Results;++I) Run.Tick(1./60,Car.State);
                bCheckOK&=Run.result.busted;
                Navigate(PageId::Results);
                break;
            case 32:
                Park(); Run.profile.police=false; Menu(HomeItem::Settings); NoteLife=0;
                break;
            case 33: Menu(HomeItem::Online); Notify(RIV_TEXT("Список оновлено")); break;
            case 48:
                Run.profile.police=false;
                Launch(Car,1);
                Run.phase=RivWay::Phase::Running;
                Run.elapsed=42; Run.unbanked=12800; Run.health=0;
                Run.Tick(.016,Car.State); Run.Tick(RivWay::CrashShot::Duration,Car.State);
                bCheckOK&=Run.result.busted && Run.result.lost==12800 && Run.health==0;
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
                Run.profile.police=false;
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
                Park(); Run.profile.police=true;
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
                    Park(); Run.profile.police=false; Menu(HomeItem::Settings);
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
            case 21:
                Run.profile.police=true;
                Launch(Car,0);
                Run.Siren(Car.State);
                for(int I=0;I<160;++I) Run.Drive(Car.State,1./60,1,0,false,true,Run.profile.Specs().tune);
                break;
            case 19: case 20:
            {
                Launch(Car,1);
                Run.phase=RivWay::Phase::Running;
                Run.countdown=0;
                Run.cleared=Step==19 ? 1 : Run.Mission().gates-1;
                Run.progress=Run.route.Gate(Run.cleared+1)-85;
                Run.elapsed=Run.progress/54.;
                Run.route.At(Run.progress).Place(Car.State,2.);
                Car.State.speed=54;
                break;
            }
        }
    }
    if(Step==29) Run.lockOn=Frame/85.;
    if(Step==14) Run.Drive(Car.State,1./120,1,-1,Frame<20,false,Run.profile.Specs().tune,Frame<20);
    if(Step==15) Run.Tick(1./60,Car.State);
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
    const bool Transition=((Step==11 || Step==37) && (Frame==9 || Frame==17 || Frame==22)) ||
        (Step==0 && (Frame==4 || Frame==21 || Frame==42)) ||
        (Step==1 && (Frame==7 || Frame==15)) || (Step==5 && (Frame==6 || Frame==22));
    if(Frame==69 || PulseSample || Transition)
    {
        FString Root=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots/Showcase"));
        IFileManager::Get().MakeDirectory(*Root,true);
        const auto File=FString(Labels[Step])+(PulseSample || Transition ? FString::FromInt(Frame) : FString())+TEXT(".png");
        FScreenshotRequest::RequestScreenshot(Root/File,false,false);
        if(Step==14) bCheckOK&=Car.State.Drifting() && Visuals->Skidding();
        if(Step==14 || Step==15 || Step==16)
            UE_LOG(LogTemp,Display,TEXT("RivWay showcase %s | drift=%d slip=%.2f impact=%d speed=%.1f"),
                Labels[Step],int(Car.State.Drifting()),Car.State.slip,int(Run.crash.Active()),Car.State.speed*3.6);
    }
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
        Check(RivText::Validate(),TEXT("translation-dictionary"));
        Check(FRivAudio::Verify(Car),TEXT("stereo-feedback"));
        Check(RivKeys::Button(PageId::Road,EKeys::E)==EKeys::Gamepad_DPad_Up &&
            RivKeys::Button(PageId::Road,EKeys::H)==EKeys::Gamepad_DPad_Left &&
            RivKeys::Button(PageId::Map,EKeys::SpaceBar)==EKeys::Gamepad_RightThumbstick &&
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
        ChangeOption(Car,-1);
        Check(Picture().scale==1,TEXT("scene-scale"));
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
        Check(P.settings.graphics==SavedLevel && Row==0,TEXT("graphics-wrap"));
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
        Choice=9;
        Enter(Car);
        Check(P.bank==25000 && P.selected==0 && !P.cars[9].owned && Page==PageId::Cars &&
              Ask==AskId::Nothing,TEXT("starter-veneno-locked"));
    }
    else if(N==11)
    {
        Choice=2;
        Enter(Car); Enter(Car);
        Check(P.selected==2 && P.Current().owned && P.bank==7000,TEXT("purchase"));
        Menu(HomeItem::Performance);
        Move(-1,0); Enter(Car); Enter(Car);
        Check(P.Current().levels[5]==1 && P.bank==5500 && P.Specs().nitro>5,TEXT("upgrade"));
    }
    else if(N==12)
    {
        // Exercise preserved data directly on the throwaway QA profile.
        Navigate(PageId::Equipment);
        Choice=2;
        Enter(Car); Enter(Car);
        Check(P.Current().slots[0]==RivWay::Gadget::Emp && P.bank==3000,TEXT("loadout"));
        Navigate(PageId::Personalise);
        Move(1,0); Enter(Car); Move(0,1); Move(1,0); Enter(Car); Move(0,1); Move(1,0); Enter(Car);
        Move(0,1); Enter(Car); Plate=TEXT("RW42"); Enter(Car);
        Check(P.Current().rims==1 && P.Current().stripe==1 && P.Current().plate[2]=='4',TEXT("styling"));
        Menu(HomeItem::Goals); Move(1,0);
        OpenMap(false);
        Check(Atlas.pin==2 && Page==PageId::Map,TEXT("list-map-preview"));
        Back(Car);
        Check(Page==PageId::Goals && Choice==1 && Destination==2,TEXT("map-back-to-list"));
        Enter(Car);
        Check(P.Driver().lists.active==1 && P.Driver().contract==2,TEXT("speedlist"));
        Menu(HomeItem::Drive); Enter(Car);
        Check(!InGarage() && Run.event==2 && Run.phase==RivWay::Phase::Intro && Run.grid==5,TEXT("grid"));
    }
    else if(N==13)
    {
        while(Run.phase==RivWay::Phase::Intro) Run.Tick(.2,Car.State);
        for(int I=0;I<140;++I) Run.Drive(Car.State,1./60,1,0,false,true,P.Specs().tune);
        Check(Run.nitro<P.Specs().nitro && Run.ActivePolice()>0 && Car.State.speed>8,TEXT("pursuit"));
        const double X=Car.State.x,Time=Run.elapsed;
        Back(Car); OpenMap(true); Back(Car);
        Check(OnRoad() && Run.elapsed==Time && X==Car.State.x,TEXT("resume-map"));
        Workshop(Car);
        Check(OnRoad() && Run.pursuit && Car.State.x==X,TEXT("remote-garage-blocked"));
        Back(Car); PauseRow=3; Enter(Car); bYes=true; Confirm(Car);
        Check(OnRoad() && !Run.pursuit && Run.phase==RivWay::Phase::Drive,TEXT("abandon-to-road"));
        Launch(Car,4);
    }
    else if(N==14)
    {
        Run.unbanked=1100;
        for(int I=0;I<1500 && Run.phase!=RivWay::Phase::Results;++I) Run.Tick(1./60,Car.State);
        Check(Run.result.busted && Run.unbanked==0 && Run.result.lost==1100,TEXT("busted"));
        Navigate(PageId::Results);
    }
    else if(N==15)
    {
        Enter(Car);
        Check(OnRoad() && Run.phase==RivWay::Phase::Drive && Run.health>0,TEXT("arrest-to-road"));
        Launch(Car,0); Workshop(Car);
        Menu(HomeItem::SwitchRole);
        Check(P.police && P.bank==3000 && P.Driver().contract==13,TEXT("police"));
        Resume(Car);
        Check(RivWay::NearbyGarage(Car.State,42,true)==0 && RivWay::NearbyGarage(Car.State)<0,TEXT("post-spawn"));
        Workshop(Car);
        Check(InGarage(),TEXT("post-bank"));
        Menu(HomeItem::Drive); Enter(Car);
        Check(Run.event==13 && Run.RacePolice() && Run.grid==1,TEXT("intercept"));
    }
    else if(N>=16 && N<16+RivWay::EventCount)
    {
        const int Id=N-16;
        P.police=RivWay::Events[Id].Police();
        Launch(Car,Id);
        Check(Run.event==Id && OnRoad() && Run.health==P.Specs().armour,TEXT("start"));
    }
    else if(N==16+RivWay::EventCount)
    {
        Launch(Car,10);
        Run.unbanked=3210; Run.pursuit=true;
        const int Balance=Run.profile.bank;
        Workshop(Car);
        Check(InGarage(),TEXT("local-garage"));
        Resume(Car);
        OpenMap(true); SelectDestination(0);
        const double X=Car.State.x;
        Enter(Car);
        Check(OnRoad() && Car.State.x==X && GPS.goal==0 && LastGarage==10,TEXT("garage-pin-gps-only"));
        GPS={};
        Run.health=0; Run.unbanked=1070;
        Run.Tick(.016,Car.State);
        Run.Tick(RivWay::CrashShot::Duration,Car.State);
        Check(Run.result.busted && Run.health==0 && Run.result.lost==1070 && !Run.unbanked,TEXT("wreck-loss"));
        Navigate(PageId::Results); Back(Car);
        Check(OnRoad() && Run.health>0 && Run.phase==RivWay::Phase::Drive,TEXT("wreck-to-road"));
        Launch(Car,10); Workshop(Car);
        Check(LastGarage==10 && Run.profile.bank==Balance+3210 && !Run.pursuit && !Run.unbanked,TEXT("hideout-bank"));
        OpenMap(false); Filter(6); RouteTo(Car);
        Check(OnRoad() && GPS.Active() && GPS.goal>=RivWay::EventCount,TEXT("map-to-service"));
        GPS={};
        RivWay::ScenarioBot Bot(2);
        for(int Frame=0;Frame<4000 && !Bot.done && Bot.game.cleared<2;++Frame) Bot.Drive();
        Run=Bot.game; Car.State=Bot.player;
        Navigate(PageId::Road);
        Check(Run.cleared>=2 && Run.phase==RivWay::Phase::Running && Car.State.speed>1,TEXT("mid-event"));
        auto Compare=[&]()
        {
            RivWay::SaveBlob Data; Data.car=Car.State; Data.run=Run;
            return Data.Encode();
        };
        const auto Before=Compare();
        Visit(Car);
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
