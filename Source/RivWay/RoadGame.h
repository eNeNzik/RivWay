#pragma once

#include "CoreMinimal.h"
#include "IslandGuide.h"
#include "IslandPhoto.h"
#include "RaceMarkers.h"
#include "RenderSetup.h"
#include "DriveLight.h"
#include "DriveMusic.h"
#include "Instruments.h"
#include "DriveLobby.h"
#include "InputCoreTypes.h"

class APadCar;
class APadHud;
class APlayerController;
class UCanvas;
class UTexture2D;
class FFleetView;
namespace RivWay { struct ScenarioBot; }
class FProgressStore;
struct FRivSymbols;
struct FRivAudio;
struct FSoloDrive;

// The workshop is a camera on the same level. Opening a menu never travels
// or destroys a car, so an interrupted drive can be resumed in place.
enum class ERivPage
{
    Garage, Records, Goals, Cars, Equipment, Personalise, Performance, Map,
    Road, Pause, Results, Friends, Settings, Help, Conflict, Bindings, Developer
};
enum class ERivAsk { Nothing, Buy, Improve, Research, Abandon, Forfeit, Exit, Rebind };

// Keep the stored loadout, paint and career data intact while their screens
// are parked. Drawing, mouse hits and keyboard/pad navigation share this list.
namespace RivGarage
{
    enum class Item { Drive, Settings, Goals, Cars, Equipment, Style, Performance, Online, SwitchRole, Count };
    inline constexpr Item Rows[]={Item::Drive,Item::Settings,Item::Goals,Item::Cars,
                                   Item::Performance,Item::Online,Item::SwitchRole};
    inline constexpr ERivPage Tabs[]={ERivPage::Map,ERivPage::Garage,ERivPage::Friends};
    constexpr int RowCount=UE_ARRAY_COUNT(Rows),TabCount=UE_ARRAY_COUNT(Tabs);
    constexpr int Count(bool police) { return RowCount+int(police); }
    constexpr Item RowAt(int i) { return i==RowCount ? Item::Equipment : Rows[i]; }
    constexpr int Index(Item Target)
    {
        for(int I=0;I<RowCount;++I) if(Rows[I]==Target) return I;
        return -1;
    }
    constexpr int TabIndex(ERivPage Page)
    {
        for(int I=0;I<TabCount;++I) if(Tabs[I]==Page) return I;
        return 1;
    }
}

struct FRivGame
{
    static constexpr int MusicRow=11,LobbyRow=12,CheckRow=13,OptionCount=CheckRow+1;
    int LobbyLimit=10,DriveChecks=2;
    static constexpr int RadioRows=RivWay::Radio::Count+2;
    bool bRadioPage=false;
    RivWay::Radio::Settings Music;
    int PlayingTrack=-1;
    int CameraMode=0;
    int ShakeStrength=70;
    double OrbitYaw=0,OrbitPitch=0,OrbitZoom=8;
    bool bWorldPaused=false,bLights=false;
    TArray<FKey> Bindings;
    bool bListening=false;
    int PreviousAction=INDEX_NONE;
    FKey PendingKey;
    FKey Bound(FKey Default) const;
    FString KeyLabel(FKey Default) const;
    void InitBindings(bool Load);
    void AssignKey(FKey Key);
    void ReadCamera(APadCar& Car,APlayerController* PC);
    void ReturnGarage(APadCar& Car);
    void ChangeBalance(APadCar& Car,int Direction,bool Reset=false);
    // Device preference only. It must not follow a driver to another PC.
    bool bOptimizeRendering=false,bRTX=false;
    bool bGraphicsPage=false;
    RivWay::Graphics::Setup Display;
    FDelegateHandle AdaptiveViewport;
    static constexpr int SharpRow=RivWay::Graphics::OptionCount,ShutterRow=SharpRow+1,
                         GradeRow=ShutterRow+1,SunRow=GradeRow+1,
                         FrontRow=SunRow+1,PictureRows=FrontRow+1;
    int SceneSharpness=RivWay::Graphics::DefaultSharpness;
    int MotionStrength=RivWay::DriveLight::DefaultShutter,ColourLook=RivWay::DriveLight::Natural;
    RivWay::Weather::Choice Atmosphere;
    // Captures may request a fixed instant without changing saved preferences.
    double WeatherStamp=-1.;
    bool bWeatherReview=false,bWeatherSample=false;
    float RoadRain=0.f,WorldLight=1.f,FallingRain=0.f,StandingWater=0.f;
    float RainSound=0.f,WindSound=0.f,SandSound=0.f,ThunderSound=0.f,TunnelSound=0.f;
    RivWay::RoadSession Run;
    int GraphicsMode() const { return Display.Mode(Run.profile.settings.graphics); }
    RivWay::Graphics::Options Picture() const { return Display.Active(Run.profile.settings.graphics); }
    void OpenRendering();
    void RestoreReviewWeather();
    void ApplyRendering();
    void ApplySharpness(bool Restore=false);
    void StoreRendering();
    void CloseRendering();
    TSharedPtr<FFleetView> Visuals;
    TSharedPtr<FRivAudio> Audio;
    TSharedPtr<FRivSymbols> Symbols;
    TSharedPtr<FProgressStore> Storage;
    TSharedPtr<FSoloDrive> Solo;
    FString LobbyStatus;
    bool bChatFrame=false;
    void InviteOrGuide(APadCar& Car);
    TArray<FJoinableDrive> Friends;
    bool bBrowse=false,bRefresh=false;
    FKey HotKey;
    double LobbyTestStart=0;
    bool bLobbyCheck=false,bInvite=false,bLeave=false;
    bool bSharedStep=false;
    ERivPage Page=ERivPage::Garage, ReturnTo=ERivPage::Garage;
    ERivAsk Ask=ERivAsk::Nothing;
    int Row=0, Home=0, Choice=0, Slot=0, Destination=0, Path=0, PauseRow=0;
    int ReplayFrame=0, MoveDir=0;
    double Clock=0, PageAge=0, Slide=0, NoteLife=0, NoteStart=0, Repeat=0;
    double Alert=0;
    double SelectionAge=0,SlideStart=0,DialogAge=0;
    double BarValues[RivWay::StatCount]{};
    bool bDiagnostics=false;
    bool bMapFromRoad=false, bDemo=false, bCapture=false;
    RivWay::Reward FinishReward{};
    double FinishTime=0;
    static constexpr double FinishDuration=3.65;
    bool bPlate=false, bYes=false, bLookBack=false;
    bool bPad=false;
    bool bCheck=false,bCheckOK=true,bInputCheck=false;
    double ProbeSpeed=0;
    int ProofSheet=0;
    TSharedPtr<RivWay::ScenarioBot> ReviewDriver;
    bool bInspectDepth=false;
    FString Gallery;
    // Fixed inspection cameras supply their own view before the camera
    // manager ticks. Driving replays and cockpit tours use the live lens.
    bool ReplaysRace() const
    {
        return Gallery.StartsWith(TEXT("RouteSigns")) || Gallery.StartsWith(TEXT("RaceContact"));
    }
    bool UsesShotCamera() const
    {
        return !Gallery.IsEmpty() && !Gallery.StartsWith(TEXT("Cabins")) &&
            (bInspectDepth || !ReplaysRace());
    }
    bool ShowsInstruments() const
    {
        return Gallery.IsEmpty() || Gallery.StartsWith(TEXT("Traverse")) || ReplaysRace();
    }
    int WindPlate=-1;
    bool WindSample=false;
    FVector WindFocus=FVector::ZeroVector;
    FVector ShotEye=FVector::ZeroVector,ShotTarget=FVector::ZeroVector;
    double ShotFov=62;
    void InspectScenery(APadCar& Car);
    int LastGarage=0,MapCard=-1;
    double CardReveal[3]{};
    FString Note, Plate, Driver=TEXT("ВОДІЙ"), SteamId, SyncText;
    RivWay::IslandGuide Atlas;
    RivWay::IslandPhoto Photo;
    FKey PhotoKey() const { return Bound(EKeys::Tab)==EKeys::V ? EKeys::J : EKeys::V; }
    RivWay::Guidance GPS,DuelGPS;
    RivWay::RaceMarkers CourseMarkers; // Same fade for the projected type and 3D pillars.
    const RivWay::Guidance& Navigation() const { return Run.duel.Active() && !Run.duel.Spectating(Solo.IsValid()) ? DuelGPS : GPS; }
    void FollowFinish(const RivWay::Car& State,double Dt);
    void Challenge(APadCar& Car);
    RivWay::Instruments Dials;
    RivWay::Car LastPose;
    bool bPanning=false,bPickSpawn=false;
    FVector2D DragStart=FVector2D::ZeroVector;
    RivWay::Lane SpawnLane;
    FVector2D PanMouse=FVector2D::ZeroVector;
    RivWay::RaceRoute PreviewRoute;
    RivWay::Setup Preview;
    TArray<FBox2D> HitAreas;
    int Cursor=-1;
    FVector2D Mouse=FVector2D::ZeroVector;
    float UiScale=1, UiLeft=0, UiTop=0;

    void Open(APadCar& Car,bool Capture);
    void Close(APadCar& Car);
    void Tick(APadCar& Car,APadHud* Hud,APlayerController* PC,float Dt);
    void Draw(APadCar& Car,APadHud& Hud,UCanvas& Canvas);
    void Navigate(ERivPage Next);
    void SelectDestination(int Id);
    void Move(int Direction,int Vertical);
    void Enter(APadCar& Car,bool Extra=false);
    void Back(APadCar& Car);
    void Confirm(APadCar& Car);
    void SettleEvent(APadCar& Car);
    void OpenMap(bool FromRoad);
    void Filter(int Next);
    void RouteTo(APadCar& Car);
    void Launch(APadCar& Car,int Id,bool Rolling=false);
    void Workshop(APadCar& Car);
    void GuideHome(APadCar& Car);
    void Drive(APadCar& Car,APlayerController* PC,float Dt,bool InputEnabled);
    void Showcase(APadCar& Car);
    void CheckGame(APadCar& Car);
    void CheckInput(APadCar& Car,APlayerController* PC);
    void ChangeOption(APadCar& Car,int Direction);
    void OnlineAction(APadCar& Car);
    void Visit(APadCar& Car);
    void Restore(APadCar& Car);
    void Network(APadCar& Car,APlayerController* PC);
    void CoDrive(APadCar& Car,APlayerController* PC,float Dt);
    void ReadInput(APadCar& Car,APlayerController* PC,float Dt);
    void Save(APadCar& Car);
    void Notify(FString Text,double Seconds=2.5) { Note=MoveTemp(Text); NoteLife=Seconds; NoteStart=Clock; }
    int Model() const { return Page==ERivPage::Cars ? Choice : Run.profile.selected; }
    bool InGarage() const;
    double Distortion() const;
    bool OnRoad() const { return Page==ERivPage::Road && Ask==ERivAsk::Nothing; }
    int Price() const;
    FString Prompt() const;
    FString SpeedHint(int Limit) const;
    const RivWay::Setup& Look() const { return Page==ERivPage::Personalise ? Preview : Run.profile.cars[Model()]; }
};
