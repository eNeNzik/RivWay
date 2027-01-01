#include "RoadAudio.h"

#include "RoadGame.h"
#include "PadGameMode.h"
#include "FleetView.h"
#include "TyreEffects.h"
#include "SharedRoad.h"
#include "Components/AudioComponent.h"
#include "Audio.h"
#include "UObject/StrongObjectPtr.h"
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
    TArray<uint8> Tape;
    RivWay::Field::Bank Clips;
    FStream Streams[RivWay::Radio::Count];
    RivWay::Radio::Player Player;
    int Loaded=0;
    FRivScore()
    {
        static_assert(RivWay::Field::Models==RivWay::CarCount+RivWay::CivilModels);
        if(FFileHelper::LoadFileToArray(Tape,*(FPaths::ProjectContentDir()/TEXT("Audio/Driving.rwa"))) &&
           Clips.Bind(Tape.GetData(),Tape.Num()))
        {
            UE_LOG(LogTemp,Display,TEXT("RivWay recordings | cars=%d effects=%d bytes=%d"),
                   RivWay::Field::Models,RivWay::Field::Count,Tape.Num());
        }
        else UE_LOG(LogTemp,Warning,TEXT("RivWay recordings unavailable, using procedural motor"));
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
        if(Loaded!=RivWay::Radio::Count || !Clips.Ready()) return false;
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
    Motor.Connect(Score->Clips);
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
// Render the same callback as the audio device, on the deterministic
// 60 Hz replay clock. No device, microphone or wall-clock sampling.
// A single WAVE write after the run keeps PNG I/O out of the sound.
struct FRivRaceMix
{
    TStrongObjectPtr<URivMotorWave> Source;
    TArray<uint8> PCM,Block;
    bool bScore=false;
    int PeakTraffic=0;
    int Frame=0;

    void Write(const RivWay::SoundFrame& Control)
    {
        constexpr int Samples=RivWay::MotorSound::Rate/60;
        static_assert(Samples*60==RivWay::MotorSound::Rate);
        Source->OnGeneratePCMAudio(Block,2*Samples);
        PCM.Append(Block);
        PeakTraffic=FMath::Max(PeakTraffic,Control.mix.cars);
        for(int Index=0;Index<Control.mix.hits;++Index)
        {
            const auto& Hit=Control.mix.hit[Index];
            if(!Hit.scrape && Hit.gain>.5f)
            {
                UE_LOG(LogTemp,Display,TEXT("RivWay mix hit frame=%d sample=%d material=%d gain=%.3f wet=%.3f pan=%.3f"),
                       Frame,Frame*Samples,int(Hit.type),Hit.gain,Hit.wet,Hit.pan);
            }
        }
        ++Frame;
    }
    void Save() const
    {
        TArray<uint8> WaveFile;
        SerializeWaveFile(WaveFile,PCM.GetData(),PCM.Num(),2,RivWay::MotorSound::Rate);
        const FString Name=FPaths::ProjectSavedDir()/TEXT("RivWayRace.wav");
        if(PCM.IsEmpty() || !FFileHelper::SaveArrayToFile(WaveFile,*Name))
        {
            UE_LOG(LogTemp,Error,TEXT("RivWay gallery FAIL | could not save race audio"));
            return;
        }
        UE_LOG(LogTemp,Display,TEXT("RivWay race audio | frames=%d samples=%d traffic=%d track=%d"),
               Frame,PCM.Num()/4,PeakTraffic,Source->Track());
    }
};

void FRivAudio::StartReplay(APadCar& Car,bool Score,const RivWay::Radio::Settings& Settings)
{
    TrafficGears.SetNum(RivWay::BotCount+2);
    Take=MakeShared<FRivRaceMix>();
    Take->bScore=Score;
    Take->Source.Reset(NewObject<URivMotorWave>(&Car));
    Wave=Take->Source.Get();
    auto Initial=Settings;
    Initial.enabled&=Score;
    Wave->Prepare(Initial);
}

void FRivAudio::Start(APadCar& Car,bool SilentProbe,const RivWay::Radio::Settings& Settings)
{
    bProbe=SilentProbe;
    Pursuit.Suspend();
    TrafficGears.SetNum(RivWay::BotCount+2);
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
    if(Take) { Take->Save(); Take.Reset(); }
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
void Wheels(RivWay::Field::Driver& D,const FTyreEffects* Source)
{
    if(!Source) return;
    const auto& Contact=Source->NoiseAt(D.token);
    D.slip=FMath::Max(D.slip,Contact.Slip);
    D.brake=Contact.Brake;
    D.wet=FMath::Clamp(Contact.Wet,0.f,1.f);
    D.dirt=Contact.Dirt;
    D.sand=Contact.Sand;
}

void MixTraffic(RivWay::SoundFrame& F,const RivWay::Car& Player,const RivWay::Car& Other,
                RivWay::Field::Driver D,RivWay::Field::Transmission& Gear,double Top,double Dt,
                const FTyreEffects* Tyres=nullptr)
{
    using namespace RivWay;
    const Point Origin{Player.x,Player.y};
    const Point Delta=Point{Other.x,Other.y}-Origin;
    const double Distance=Delta.length();
    if(Distance>(D.siren>0 ? 260. : 110.) ||
       (Other.mainRoad!=Player.mainRoad && DeckRise(Origin+Delta*.5)>4.))
    {
        Gear={};
        return;
    }
    const Point Unit=Delta*(1./std::max(1.,Distance));
    const Point Relative=Player.Direction()*Player.speed-Other.Direction()*Other.speed;
    const double Side=Unit.dot(Point{-std::sin(Player.heading),std::cos(Player.heading)});
    const double Amount=Limit(Relative.length()/67.,0.,1.)*Smooth(1.-Distance/36.);
    if(Amount>F.pass) { F.pass=Amount; F.passSide=Side; }
    D.pan=float(Side);
    D.speed=float(std::abs(Other.speed));
    D.doppler=float(Limit(1.+Relative.dot(Unit)/400.,.79,1.23));
    D.load=float(Limit(.13+.87*Other.longitudinalG+.25*D.boost+.19*Other.Drifting()+.004*D.speed,0.,1.));
    D.slip=float(Limit(std::abs(Other.slip)*2.05-.12,0.,1.)*Smooth((D.speed-5.)/10.));
    D.limit=D.model<CarCount ? float(Fleet[D.model].redline) : D.model==29 ? 4500.f : 6100.f;
    D.cylinders=D.model<CarCount ? Fleet[D.model].cylinders : D.model==24 ? 6 : 4;
    Wheels(D,Tyres);
    Gear.Update(D,Dt,Top);
    const double NearGain=Smooth(1.-Distance/110.)/(1.+Distance*.071);
    const double SirenGain=Smooth(1.-Distance/260.)/(1.+Distance*.016);
    D.gain=float(D.siren>0 ? SirenGain : NearGain);
    if(D.siren>0)
    {
        // The front-mounted speaker loses some level and high end as the car passes.
        const Point Forward{std::cos(Other.heading),std::sin(Other.heading)};
        D.hornFocus=float(Smooth(.5-.5*Forward.dot(Unit)));
        if(SirenGain>F.siren)
        {
            F.siren=SirenGain;
            F.side=Side;
            F.doppler=D.doppler;
        }
        const float Attenuation=float(NearGain/std::max(.0001,SirenGain));
        D.run*=Attenuation;
        D.brake*=Attenuation;
        D.slip*=Attenuation;
        D.dirt*=Attenuation;
        D.sand*=Attenuation;
        D.wet*=Attenuation;
    }
    if(Tyres)
    {
        const auto& WheelsAtCar=Tyres->NoiseAt(D.token);
        F.mix.Splash(float(NearGain)*WheelsAtCar.Splash,D.pan,D.speed);
    }
    F.mix.Add(D);
}

void Contacts(RivWay::SoundFrame& F,const RivWay::Car& Player,const FTyreEffects* Source)
{
    if(!Source) return;
    using namespace RivWay;
    const Point Right{-std::sin(Player.heading),std::cos(Player.heading)};
    for(const auto& Strike:Source->Contacts())
    {
        const auto Diff=Strike.origin-Point{Player.x,Player.y};
        const double Distance=Diff.length();
        if(Distance>98. || (Strike.upper!=Player.mainRoad && DeckRise(Strike.origin)>3.)) continue;
        const double Rub=Strike.scrape ? Smooth((Strike.speed-.15)/1.12) : 1.;
        const float Gain=float(Rub*Smooth(1.-Distance/98.)/(1.+.065*Distance));
        const float Side=float(Diff.dot(Right)/std::max(1.43,Distance));
        const float Energy=float(Limit(Strike.speed/(Strike.scrape ? 8. : 20.),.04,1.));
        F.mix.Add({Strike.material,Side,Gain,Energy,Strike.scrape,float(Strike.wet)});
    }
}
}
void FRivAudio::Update(FRivGame& Game,const APadCar& Car,double Dt)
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
    if(Driving) F.cues=Pursuit.Sample(Session,State,Car.Lobby ? Car.Lobby->Other() : nullptr,Dt);
    else Pursuit.Suspend();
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
        const auto* Tyres=Game.Visuals ? Game.Visuals->TyreEffects() : nullptr;
        auto& Local=F.mix.local;
        Local.token=0;
        Local.model=Session.profile.selected;
        Local.cylinders=CarSpec.cylinders;
        // Pause, map and settings overlays on the road must not crank the
        // starter again. A remote client can also join a car at speed.
        F.mix.start=bGarage && Game.OnRoad() && F.speed<3.;
        Local.gain=1;
        Local.run=float(F.engine);
        Local.rpm=float(F.rpm);
        Local.limit=float(CarSpec.redline);
        Local.pan=0;
        Local.load=float(F.load);
        Local.shift=float(F.shift);
        Local.speed=float(F.speed);
        Local.slip=float(F.slip);
        Local.boost=F.boost>0.;
        Local.siren=float(F.siren);
        Wheels(Local,Tyres);
        if(Tyres)
        {
            const auto& Patches=Tyres->NoiseAt(0);
            F.mix.Splash(Patches.Splash,.55f*Patches.SplashSide,Local.speed);
        }
        F.mix.rain=Game.RainSound;
        F.mix.sand=Game.SandSound;
        F.mix.wind=Game.WindSound;
        F.mix.enclosure=Game.TunnelSound;
        F.mix.rumble=Game.ThunderSound;
        Game.ThunderSound=0;
        Contacts(F,State,Tyres);
        for(int I=0;I<BotCount;++I)
        {
            const auto& Bot=Session.bots[I];
            auto& Gear=TrafficGears[I+2];
            if((!Bot.active && Bot.FireLeft()<=0.) || Session.Concealed(Bot))
            {
                Gear={};
                continue;
            }
            Field::Driver D;
            D.token=I+2;
            D.model=Bot.model;
            D.run=Bot.active ? (Bot.role==Role::Civilian ? .82f : 1.f) : 0.f;
            D.fire=float(Smooth(Bot.FireLeft()/2.));
            D.siren=Bot.active && Bot.Cop() && Bot.Responding() ? 1.f : 0.f;
            D.boost=Bot.active && Bot.boosting;
            const double Top=Bot.model<CarCount ? Bot.Specs(Session.profile).top : Bot.model==29 ? 118. : 185.;
            MixTraffic(F,State,Bot.body,D,Gear,Top,Dt,Tyres);
        }
        if(const auto* Other=Car.Lobby ? Car.Lobby->Other() : nullptr)
        {
            Field::Driver D;
            D.token=1;
            D.model=Car.Lobby->Style().model;
            D.run=1;
            D.boost=Car.Lobby->FriendBoost();
            D.siren=Session.profile.police && Car.Lobby->FriendLights() ? 1.f : 0.f;
            MixTraffic(F,State,*Other,D,TrafficGears[1],Fleet[D.model].top,Dt,Tyres);
        }
        else TrafficGears[1]={};
        if(SameEvent)
        {
            if(Crashed && !bCrash) F.impact=1;
            else if(!Crashed && Session.hitFlash>0 && (Session.hitFlash>LastFlash || Session.health<LastLife))
                F.impact=Limit(.12+(LastLife-Session.health)*.013,.09,.9);
            // A tyre pop is not a body collision, even though it costs HP.
            if(!Crashed && F.cues.shots[RivWay::FX::Puncture].gain==1. && !F.mix.hits) F.impact=0.;
            for(int H=0;H<F.mix.hits && !Crashed;++H)
                if(F.mix.hit[H].scrape && F.mix.hit[H].gain>.68f) F.impact=0.;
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
    bGarage=Game.InGarage();
    bCrash=Crashed;
    Radio::Request Music;
    Music.prefs=Game.Music;
    Music.prefs.enabled&=!bProbe && (!Take || Take->bScore);
    Music.menu=!Driving;
    Music.chase=!Game.InGarage() && Session.Pursuing() && Session.phase!=Phase::Results;
    Music.duck=Driving ? (Crashed ? 1. : Limit(Session.hitFlash*2.,0.,1.)) : 0.;
    if(Game.bRadioPage && Game.SelectionAge>.42 && Music.prefs.Has(Game.Row-2))
        Music.preview=Game.Row-2;
    Game.PlayingTrack=Wave->Track();
    Wave->Submit(F,Music);
    if(Take) Take->Write(F);
}
bool FRivAudio::Verify(APadCar& Car)
{
    RivWay::SoundFrame F;
    RivWay::Car Listener,Police;
    Listener.x=Listener.y=Listener.heading=0;
    Listener.speed=46;
    Police.x=6; Police.y=7; Police.speed=-10;
    RivWay::Field::Transmission Gear;
    RivWay::Field::Driver Patrol;
    Patrol.token=2; Patrol.model=11; Patrol.siren=Patrol.run=1;
    MixTraffic(F,Listener,Police,Patrol,Gear,305.,1./60.);
    if(F.mix.cars!=1 || F.mix.traffic[0].model!=11 || F.mix.traffic[0].pan<=0) return false;
    if(F.pass<.1 || F.side<=0 || F.siren<.4 || F.doppler<=1) return false;
    if(F.mix.traffic[0].hornFocus>.2f) return false;
    RivWay::SoundFrame Facing;
    Police.heading=RivWay::Pi;
    MixTraffic(Facing,Listener,Police,Patrol,Gear,305.,1./60.);
    if(Facing.mix.cars!=1 || Facing.mix.traffic[0].hornFocus<.8f) return false;
    F.engine=F.volume=1;
    F.rpm=4650; F.slip=.6;
    F.mix.local.token=0;
    F.mix.local.gain=F.mix.local.run=1;
    F.mix.local.rpm=4650;
    F.mix.Add({RivWay::ImpactFX::Material::Steel,.7f,.5f,.45f,true});
    auto* Probe=NewObject<URivMotorWave>(&Car);
    RivWay::Radio::Settings Silent;
    Silent.enabled=false;
    Probe->Prepare(Silent);
    RivWay::Radio::Request Request;
    Request.prefs=Silent;
    Probe->Submit(F,Request);
    int16 Stereo[1024]{};
    auto Pull=[&](){ return Probe->GeneratePCMData(reinterpret_cast<uint8*>(Stereo),1024)==int32(sizeof(Stereo)); };
    if(!Pull()) return false;
    bool Heard=false;
    for(int I=0;I<1024;I+=2) Heard|=Stereo[I]!=0 && Stereo[I]!=Stereo[I+1];
    F.volume=0;
    Probe->Submit(F,Request);
    for(int I=0;I<16;++I) if(!Pull()) return false;
    for(const auto Sample:Stereo) if(Sample!=0) return false;
    auto TestScore=MakeUnique<FRivScore>();
    return Heard && Probe->Blocks()==17 && TestScore->Verify();
}
