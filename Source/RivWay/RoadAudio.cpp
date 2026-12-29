#include "RoadAudio.h"

#include "RoadGame.h"
#include "PadGameMode.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeLock.h"

URivMotorWave::URivMotorWave(const FObjectInitializer& Initializer) : Super(Initializer)
{
    SetSampleRate(RivWay::MotorSound::Rate);
    NumChannels=2;
    Duration=INDEFINITELY_LOOPING_DURATION;
    bLooping=false;
    VirtualizationMode=EVirtualizationMode::PlayWhenSilent;
}
void URivMotorWave::Submit(const RivWay::SoundFrame& Frame)
{
    FScopeLock Guard(&Lock);
    Pending.Merge(Frame);
}
int32 URivMotorWave::OnGeneratePCMAudio(TArray<uint8>& OutAudio,int32 NumSamples)
{
    // Never stall the audio device on the game thread. If an update is in
    // progress, render this block using the last targets and retry next time.
    if(Lock.TryLock())
    {
        Motor.Feed(Pending);
        Pending.ClearEvents();
        Lock.Unlock();
    }
    NumSamples-=NumSamples%2;
    OutAudio.SetNumUninitialized(NumSamples*sizeof(int16),EAllowShrinking::No);
    Motor.Render(reinterpret_cast<int16*>(OutAudio.GetData()),NumSamples/2);
    Rendered.Increment();
    return NumSamples;
}
void FRivAudio::Start(APadCar& Car,bool SilentProbe)
{
    bProbe=SilentProbe;
    Wave=NewObject<URivMotorWave>(&Car);
    Component=UGameplayStatics::SpawnSound2D(&Car,Wave.Get());
    if(!Component.IsValid())
    {
        Wave.Reset();
        UE_LOG(LogTemp,Warning,TEXT("RivWay audio device unavailable"));
    }
}
void FRivAudio::Stop()
{
    if(Component.IsValid()) Component->Stop();
    Component.Reset();
    Wave.Reset();
}
bool FRivAudio::Playing() const
{
    return Wave.IsValid() && Wave->Blocks()>=2 && Component.IsValid() && Component->IsPlaying();
}
namespace
{
void MixTraffic(RivWay::SoundFrame& F,const RivWay::Car& Player,const RivWay::Car& Other,bool Siren)
{
    using namespace RivWay;
    const Point Origin{Player.x,Player.y};
    const Point Delta=Point{Other.x,Other.y}-Origin;
    const double Distance=Delta.length();
    if(Distance>(Siren ? 260. : 36.)) return;
    if(Other.mainRoad!=Player.mainRoad && DeckRise(Origin+Delta*.5)>4.) return;
    const Point Unit=Delta*(1./std::max(1.,Distance));
    const Point Relative=Player.Direction()*Player.speed-Other.Direction()*Other.speed;
    const double Side=Unit.dot(Point{-std::sin(Player.heading),std::cos(Player.heading)});
    const double Amount=Limit(Relative.length()/67.,0.,1.)*Smooth(1.-Distance/36.);
    if(Amount>F.pass) { F.pass=Amount; F.passSide=Side; }
    if(!Siren) return;
    const double Gain=Smooth(1.-Distance/260.)/(1.+Distance*.016);
    if(Gain<=F.siren) return;
    F.siren=Gain;
    F.side=Side;
    F.doppler=Limit(1.+Relative.dot(Unit)/400.,.79,1.23);
}
}
void FRivAudio::Update(const FRivGame& Game,const APadCar& Car)
{
    if(!Wave.IsValid()) return;
    using namespace RivWay;
    const auto& Session=Game.Run;
    const auto& State=Car.State;
    const auto& Prefs=Session.profile.settings;
    SoundFrame F;
    F.volume=bProbe ? 0. : .1*Prefs.effects;
    F.open=bReady && (LastPage!=int(Game.Page) || LastDialog!=int(Game.Ask));
    const int Focus[]={Game.Home,Game.Row,Game.Choice,Game.Slot,Game.PauseRow,
                       Game.Atlas.pin,Game.Atlas.filter,int(Game.bYes),Prefs.effects};
    static_assert(UE_ARRAY_COUNT(Focus)==UE_ARRAY_COUNT(LastFocus));
    for(int I=0;I<int(UE_ARRAY_COUNT(Focus));++I)
    {
        if(bReady && LastFocus[I]!=Focus[I]) F.click=true;
        LastFocus[I]=Focus[I];
    }
    if(Game.Page==ERivPage::Settings && Game.SelectionAge==0) F.click=true;
    const bool Driving=Game.OnRoad() || (!Game.bWorldPaused && !Game.InGarage() && Game.Page!=ERivPage::Results);
    const bool Crashed=Session.crash.Sliding();
    const bool SameEvent=bDriving && LastEvent==Session.event;
    if(Driving)
    {
        constexpr int Cylinders[]={6,8,8,10,8,12,12,8,8,12};
        constexpr double Resonance[]={1.13,1.05,.84,.96,1.18,.9,.83,1.09,1.16,.92};
        static_assert(UE_ARRAY_COUNT(Cylinders)==CarCount && UE_ARRAY_COUNT(Resonance)==CarCount);
        const int Model=Session.profile.selected;
        F.cylinders=Cylinders[Model];
        F.tone=Resonance[Model];
        F.rpm=Crashed ? 1000. : Game.Dials.rpm;
        F.engine=Crashed ? .26 : Session.disabled>0 ? .35 : 1.;
        F.speed=std::abs(State.speed)*(Crashed ? .36 : 1.);
        F.shift=Game.Dials.shift/.18;
        F.boost=!Crashed && (Session.boosting || Session.turbo>0);
        F.load=Limit(.15+.96*State.longitudinalG+.29*F.boost+.27*State.Drifting()+.003*F.speed,0.,1.);
        const double Spin=std::max(std::abs(State.slip)*2.05-.12,std::abs(State.lateralG)-.9);
        if(!Crashed) F.slip=Limit(Spin,0.,1.)*Smooth((F.speed-5.)/10.);
        if(!Crashed && State.Burnout()) { F.load=.9; F.slip=.88; }
        if(Session.profile.police && (Game.bLights || Session.suspects || (Session.RacePolice() && Session.phase==Phase::Running)))
            F.siren=.57;
        for(const auto& Bot:Session.bots)
            if(Bot.active) MixTraffic(F,State,Bot.body,Bot.Cop() && Bot.Responding());
        if(Car.Lobby)
            if(const auto* Other=Car.Lobby->Other()) MixTraffic(F,State,*Other,false);
        if(SameEvent)
        {
            if(Crashed && !bCrash) F.impact=1;
            else if(!Crashed && Session.hitFlash>0 && (Session.hitFlash>LastFlash || Session.health<LastLife))
                F.impact=Limit(.12+(LastLife-Session.health)*.013,.09,.9);
            F.repair=Session.ServiceWait()>LastService;
        }
    }
    F.gate=SameEvent && (Driving || Game.Page==ERivPage::Results) && Session.cleared>LastGate;
    LastGate=Session.cleared;
    LastLife=Session.health;
    LastFlash=Session.hitFlash;
    LastService=Session.ServiceWait();
    LastEvent=Session.event;
    LastPage=int(Game.Page);
    LastDialog=int(Game.Ask);
    bReady=true;
    bDriving=Driving;
    bCrash=Crashed;
    Wave->Submit(F);
}
bool FRivAudio::Verify(APadCar& Car)
{
    RivWay::SoundFrame F;
    RivWay::Car Listener,Police;
    Listener.x=Listener.y=Listener.heading=0;
    Listener.speed=46;
    Police.x=6; Police.y=7; Police.speed=-10;
    MixTraffic(F,Listener,Police,true);
    if(F.pass<.1 || F.side<=0 || F.siren<.4 || F.doppler<=1) return false;
    F.engine=F.volume=1;
    F.rpm=4650; F.slip=.6;
    auto* Probe=NewObject<URivMotorWave>(&Car);
    Probe->Submit(F);
    int16 Stereo[1024]{};
    auto Pull=[&](){ return Probe->GeneratePCMData(reinterpret_cast<uint8*>(Stereo),1024)==int32(sizeof(Stereo)); };
    if(!Pull()) return false;
    bool Heard=false;
    for(int I=0;I<1024;I+=2) Heard|=Stereo[I]!=0 && Stereo[I]!=Stereo[I+1];
    F.volume=0;
    Probe->Submit(F);
    for(int I=0;I<16;++I) if(!Pull()) return false;
    for(const auto Sample:Stereo) if(Sample!=0) return false;
    return Heard && Probe->Blocks()==17;
}
