#include "RoadAudio.h"

#include "RoadGame.h"
#include "PadGameMode.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ScopeLock.h"
#include "Decoders/VorbisAudioInfo.h"
#include "Interfaces/IAudioFormat.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

static_assert(RivWay::Radio::Rate==RivWay::MotorSound::Rate);

// Pre-open the small compressed catalogue once on the loading screen.
// The procedural callback decodes only the active song and fading tails,
// directly from those buffers. No synchronous file loads while racing.
struct FRivScore
{
    struct FStream
    {
        TArray<uint8> Ogg;
        FVorbisAudioInfo Decoder;
        int Samples=0;
    };
    FStream Streams[RivWay::Radio::Count];
    RivWay::Radio::Player Player;
    int Loaded=0;
    FRivScore()
    {
        LoadVorbisLibraries();
        int Bytes=0;
        for(int Id=0;Id<RivWay::Radio::Count;++Id)
        {
            auto& S=Streams[Id];
            const FString File=FPaths::ProjectContentDir()/FString::Printf(TEXT("Audio/Radio/T%02d.ogg"),Id+1);
            FSoundQualityInfo Info{};
            if(!FFileHelper::LoadFileToArray(S.Ogg,*File) || S.Ogg.Num()<50 ||
               !S.Decoder.ReadCompressedInfo(S.Ogg.GetData(),S.Ogg.Num(),&Info) ||
               Info.NumChannels!=2 || Info.SampleRate!=RivWay::Radio::Rate || Info.SampleDataSize<4*48000*5)
            {
                UE_LOG(LogTemp,Warning,TEXT("RivWay radio | unavailable track %d"),Id+1);
                continue;
            }
            S.Samples=int(Info.SampleDataSize)/4;
            Bytes+=S.Ogg.Num();
            ++Loaded;
        }
        Player.Start(uint32(FPlatformTime::Cycles()));
        UE_LOG(LogTemp,Display,TEXT("RivWay radio | ready=%d compressed=%d"),Loaded,Bytes);
    }
    int Frames(int Id) const { return Streams[Id].Samples; }
    void Read(int Id,int16* Stereo,int Count,bool Start)
    {
        auto& S=Streams[Id];
        if(Start) S.Decoder.SeekToFrame(0);
        S.Decoder.ReadCompressedData(reinterpret_cast<uint8*>(Stereo),false,Count*4);
    }
    bool Verify()
    {
        if(Loaded!=RivWay::Radio::Count) return false;
        for(int I=0;I<Loaded;++I)
        {
            int16 Block[2048]{};
            int Peak=0;
            for(int J=0;J<80;++J)
            {
                Read(I,Block,1024,!J);
                for(int16 Sample:Block) Peak=FMath::Max(Peak,FMath::Abs(int(Sample)));
            }
            if(Peak<128) return false;
        }
        return true;
    }
};

URivMotorWave::URivMotorWave(const FObjectInitializer& Initializer) : Super(Initializer)
{
    SetSampleRate(RivWay::MotorSound::Rate);
    NumChannels=2;
    Duration=INDEFINITELY_LOOPING_DURATION;
    bLooping=false;
    VirtualizationMode=EVirtualizationMode::PlayWhenSilent;
}
void URivMotorWave::Prepare(const RivWay::Radio::Settings& Settings)
{
    NextSong.prefs=Settings;
    NextSong.menu=true;
    Score=MakeShared<FRivScore,ESPMode::ThreadSafe>();
}
void URivMotorWave::Submit(const RivWay::SoundFrame& Frame,const RivWay::Radio::Request& Music)
{
    FScopeLock Guard(&Lock);
    NextSong=Music;
    Pending.Merge(Frame);
}
int32 URivMotorWave::OnGeneratePCMAudio(TArray<uint8>& OutAudio,int32 NumSamples)
{
    // Never stall the audio device on the game thread. If an update is in
    // progress, render this block using the last targets and retry next time.
    if(Lock.TryLock())
    {
        Song=NextSong;
        Motor.Feed(Pending);
        Pending.ClearEvents();
        Lock.Unlock();
    }
    NumSamples-=NumSamples%2;
    OutAudio.SetNumUninitialized(NumSamples*sizeof(int16),EAllowShrinking::No);
    Motor.Render(reinterpret_cast<int16*>(OutAudio.GetData()),NumSamples/2);
    if(Score)
    {
        Score->Player.Mix(*Score,Song,reinterpret_cast<int16*>(OutAudio.GetData()),NumSamples/2);
        PlayingTrack.Set(Score->Player.Current()+1);
    }
    Rendered.Increment();
    return NumSamples;
}
void FRivAudio::Start(APadCar& Car,bool SilentProbe,const RivWay::Radio::Settings& Settings)
{
    bProbe=SilentProbe;
    Wave=NewObject<URivMotorWave>(&Car);
    auto Initial=Settings;
    Initial.enabled&=!bProbe;
    Wave->Prepare(Initial);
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
void FRivAudio::Update(FRivGame& Game,const APadCar& Car)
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
        const auto& CarSpec=Fleet[Session.profile.selected];
        F.cylinders=CarSpec.cylinders;
        F.tone=CarSpec.resonance;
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
    Radio::Request Music;
    Music.prefs=Game.Music;
    Music.prefs.enabled&=!bProbe;
    Music.menu=!Driving;
    Music.chase=!Game.InGarage() && Session.Pursuing() && Session.phase!=Phase::Results;
    Music.duck=Driving ? (Crashed ? 1. : Limit(Session.hitFlash*2.,0.,1.)) : 0.;
    if(Game.bRadioPage && Game.SelectionAge>.42 && Music.prefs.Has(Game.Row-2))
        Music.preview=Game.Row-2;
    Game.PlayingTrack=Wave->Track();
    Wave->Submit(F,Music);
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
    auto TestScore=MakeUnique<FRivScore>();
    return Heard && Probe->Blocks()==17 && TestScore->Verify();
}
