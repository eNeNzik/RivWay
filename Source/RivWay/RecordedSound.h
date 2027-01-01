#pragma once
#include "ContactMaterial.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace RivWay::Field
{
// Immutable views into one memory-backed, mono PCM archive. The array of
// compressed songs is separate so a muted radio never has to be decoded.
constexpr int Models=30,Layers=3,WaveRate=36000,OutputRate=48000;
enum class Effect
{
    RailHit,SteelPing,SteelDrag,Grind,Collision,Panel,Rattle,Glass,
    Rock,Pebbles,Plank,Splinters,Branch,Plastic,Thud,Dirt,
    Tyre,Skid,Brake,Wail,Yelp,Piercer,Horn,Beep,Shift,Release,
    Burn,Crackle,Wrench,Service,Gust,Sand,Gale,Rain,Storm,WetRoad,Scrub,Gravel,SandRoad,Thunder,
    Puddle,Spatter,StartSix,StartBMW,StartV8,StartV10,Count
};
constexpr int Count=int(Effect::Count);
struct Sample
{
    const uint8_t* data=nullptr;
    int frames=0;
    bool loop=false;
    int attack=0; // First frame to play, retaining a short lead into the transient.
    float At(int i) const
    {
        int16_t v;
        std::memcpy(&v,data+i*2,sizeof(v));
        return v*(1.f/32768);
    }
    float Read(double cursor) const
    {
        const int i=int(cursor);
        const float a=At(i);
        const float b=i+1<frames ? At(i+1) : loop ? At(0) : 0.f;
        return a+float(cursor-i)*(b-a);
    }
};

class Bank
{
    Sample clips[Models*Layers+Count]{};
    bool loaded=false;
public:
    bool Ready() const { return loaded; }
    const Sample& Engine(int model,int layer) const { return clips[model*Layers+layer]; }
    const Sample& Get(Effect e) const { return clips[Models*Layers+int(e)]; }

    bool Bind(const uint8_t* data,size_t size)
    {
        loaded=false;
        // RWA2 is little-endian, like the Win64 mixer and its output buffer.
        auto number=[](const uint8_t* p){ uint32_t x; std::memcpy(&x,p,4); return x; };
        if(!data || size<16 || std::memcmp(data,"RWA2",4) || number(data+4)!=WaveRate ||
           number(data+8)!=Models*Layers || number(data+12)!=Count) return false;
        data+=16;
        size-=16;
        constexpr const char* labels[]={
            "RailHit","SteelPing","SteelDrag","Grind","Collision","Panel","Rattle","Glass",
            "Rock","Pebbles","Plank","Splinters","Branch","Plastic","Thud","Dirt",
            "Tyre","Skid","Brake","Wail","Yelp","Piercer","Horn","Beep","Shift","Release",
            "Burn","Crackle","Wrench","Service","Gust","Sand","Gale","Rain","Storm",
            "WetRoad","Scrub","Gravel","SandRoad","Thunder",
            "Puddle","Spatter","StartSix","StartBMW","StartV8","StartV10"
        };
        static_assert(sizeof(labels)/sizeof(*labels)==Count);
        for(int i=0;i<Models*Layers+Count;++i)
        {
            if(size<24 || data[15]) return false;
            const int model=i/Layers;
            const char id[]={'V',char('0'+model/10),char('0'+model%10),'_',char('0'+i%Layers),0};
            const char* expected=model<Models ? id : labels[i-Models*Layers];
            if(std::strcmp(reinterpret_cast<const char*>(data),expected)) return false;
            const uint32_t frames=number(data+16),loop=number(data+20);
            if(loop>1 || (!loop && model<Models) || frames<1800 || frames>WaveRate*24 ||
               size<24+size_t(frames)*2) return false;
            auto& clip=clips[i];
            clip={data+24,int(frames),loop!=0};
            // Some field recordings have 35–165 ms of room tone before
            // contact. Align the initial pulse once, before the audio thread
            // starts. Keep intentional delays (e.g. falling chips) in Strike.
            const int effect=i-Models*Layers;
            if(!clip.loop && effect>=0 && effect<=int(Effect::Thud))
            {
                const int end=std::min(clip.frames,WaveRate/5);
                for(int j=0;j<end;++j) if(std::abs(clip.At(j))>=.10f)
                {
                    clip.attack=std::max(0,j-WaveRate*3/1000);
                    break;
                }
            }
            size-=24+frames*2;
            data+=24+frames*2;
        }
        loaded=size==0;
        return loaded;
    }
};

// All gains describe the source before the listener's effects volume.
// No pointers to actors, meshes, roads or physics objects cross threads.
struct Driver
{
    int token=-1,model=0,cylinders=4;
    float pan=0,gain=0,doppler=1;
    float rpm=900,limit=7000,load=0,shift=0,run=0;
    float speed=0,slip=0,brake=0,dirt=0,sand=0,wet=0,siren=0,fire=0;
    float hornFocus=.75f; // 1 when the patrol loudspeaker faces the listener.
    bool boost=false;
    float Priority() const { return gain*(.5f+run+slip+brake+.8f*fire+1.6f*siren); }
};

// The simulation transmits speed, not gear. Apply the same hysteresis as
// the driver's tachometer to traffic and keep a separate history per car.
struct Transmission
{
    int model=-1,gear=1;
    double rpm=900,shift=0;
    void Update(Driver& d,double dt,double top)
    {
        const bool first=d.model!=model;
        model=d.model;
        if(first) { gear=1; shift=0; }
        constexpr double stages[]={.234,.372,.514,.647,.777,.903,1.025};
        const double ratio=d.speed*3.6/std::max(90.,top);
        const int old=gear;
        while(gear<7 && ratio>stages[gear-1]) ++gear;
        while(gear>1 && ratio<stages[gear-2]*.84) --gear;
        shift=std::max(0.,shift-dt);
        if(!first && gear!=old) shift=.18;
        const bool hybrid=model==23 || model==25;
        const bool electric=model==26;
        double wheel=std::clamp(ratio/stages[gear-1]+.12*d.slip,0.,1.04);
        if(electric || hybrid)
        {
            wheel=std::clamp(ratio*(electric ? 1.65 : 1.)+(hybrid ? .49*d.load : 0.),0.,1.);
            shift=0;
            if(d.speed<1.) d.run*=d.speed;
        }
        const double target=900.+(d.limit-900.)*wheel;
        rpm+=(target-rpm)*(first ? 1. : 1.-std::exp(-dt*(shift>0 ? 22. : 14.)));
        d.rpm=float(rpm);
        d.shift=float(shift/.18);
    }
};

struct Contact
{
    ImpactFX::Material type=ImpactFX::Material::None;
    float pan=0,gain=0,energy=0;
    bool scrape=false;
    float wet=0;
};

struct Scene
{
    static constexpr int Near=7,Hits=10;
    Driver local{},traffic[Near]{};
    Contact hit[Hits]{};
    int cars=0,hits=0;
    float wind=0,sand=0,rain=0,rumble=0,enclosure=0;
    bool start=false;
    // A short splash can start and finish between two audio callbacks.
    // Keep the strongest splash with its original position across updates.
    float wash=0,washSide=0,washSpeed=0;
    void Splash(float gain,float pan,float speed)
    {
        if(gain>wash) { wash=gain; washSide=std::clamp(pan,-1.f,1.f); washSpeed=speed; }
    }
    void Add(Driver d)
    {
        if(d.token<1 || d.gain<.001f) return;
        int slot=cars;
        if(slot==Near)
        {
            slot=0;
            for(int i=1;i<Near;++i) if(traffic[i].Priority()<traffic[slot].Priority()) slot=i;
            if(d.Priority()<=traffic[slot].Priority()) return;
        }
        else ++cars;
        traffic[slot]=d;
    }
    void Add(Contact c)
    {
        if(c.type==ImpactFX::Material::None || c.gain<=.001f) return;
        int slot=hits;
        if(slot==Hits)
        {
            auto weight=[](Contact h){ return h.gain*(h.energy+.2f); };
            slot=0;
            for(int i=1;i<Hits;++i) if(weight(hit[i])<weight(hit[slot])) slot=i;
            if(weight(c)<=weight(hit[slot])) return;
        }
        else ++hits;
        hit[slot]=c;
    }
    void MergeEvents(const Scene& prior)
    {
        start|=prior.start;
        Splash(prior.wash,prior.washSide,prior.washSpeed);
        rumble=std::max(prior.rumble,rumble);
        for(int i=0;i<prior.hits;++i) Add(prior.hit[i]);
    }
    void ClearEvents() { hits=0; rumble=wash=0; start=false; }
};

struct Stereo { float left=0,right=0; };

// One uninterrupted cursor per layer. Gain, playback rate and panning
// approach the new target on the sample clock even at low frame rates.
struct Loop
{
    double cursor=0;
    float gain=0,pan=0,speed=1,filtered=0;
    void Mix(const Sample& s,Stereo* out,int n,float to,float side,float pitch,float cutoff=.89f,float response=.00104f)
    {
        if(to<.00002f && gain<.00002f) { gain=filtered=0; return; }
        if(!gain) { speed=pitch; pan=side; }
        constexpr double step=double(WaveRate)/OutputRate;
        for(int k=0;k<n;++k)
        {
            speed+=(pitch-speed)*.00161f;
            pan+=(side-pan)*.00138f;
            gain+=(to-gain)*response;
            filtered+=cutoff*(s.Read(cursor)-filtered);
            const float value=filtered*gain;
            out[k].left+=value*(1-pan*.76f);
            out[k].right+=value*(1+pan*.76f);
            cursor+=speed*step;
            if(cursor>=s.frames) cursor-=s.frames;
        }
    }
};

// Independent on each car. The outdoor wail carries over distance, the
// faster yelp comes in close, and the piercer only sounds on a hard approach.
// All timing is in audio samples, independent of render and network updates.
struct PatrolSiren
{
    Loop wail,yelp,piercer;
    Effect mode=Effect::Count;
    int remaining=0,cooldown=0;
    float offset=0;
    bool passing=false;

    void Mix(const Bank& bank,const Driver& d,Stereo* out,int n,bool active,float crowd,int& burstWait)
    {
        const bool on=active && d.siren>0;
        if(!on)
        {
            mode=Effect::Count;
            remaining=cooldown=0;
            passing=false;
            if(wail.gain==0 && yelp.gain==0 && piercer.gain==0) return;
        }
        const bool local=d.token==0;
        const bool close=local || d.gain>.31f;
        const bool rush=on && d.speed>16 && (local ? d.brake>.69f || d.slip>.61f :
                                             d.gain>.48f && d.doppler>1.045f);
        // Only one sharp call per approach, even when several units arrive together.
        const bool chirp=rush && !passing && cooldown==0 && burstWait==0;
        passing=rush;
        const float pitch=std::clamp(d.doppler,.79f,1.23f)*(local ? 1.f : .978f+.042f*offset);
        const float focus=local ? .55f : d.hornFocus;
        const float level=on ? d.gain*d.siren*crowd*(local ? .82f : .56f+.13f*focus) : 0.f;
        const float filter=.16f+(.27f+.31f*focus)*std::min(1.f,d.gain);
        auto start=[&](Effect next,Loop& voice,float length,float position=0.f)
        {
            mode=next;
            remaining=int(length*OutputRate);
            // A rapid off/on must not reset a cursor while its tail is audible.
            if(voice.gain==0) voice.cursor=position*bank.Get(next).frames;
        };
        if(chirp)
        {
            start(Effect::Piercer,piercer,.37f+.13f*offset);
            cooldown=7*OutputRate;
            burstWait=OutputRate;
        }
        while(n>0)
        {
            if(on && remaining==0)
            {
                if(mode==Effect::Count && !local && (!close || offset>.4f))
                    start(Effect::Wail,wail,1.1f+4.1f*offset,.49f*offset);
                else if(mode==Effect::Yelp || !close)
                    start(Effect::Wail,wail,4.8f/pitch);
                else
                    start(Effect::Yelp,yelp,(local ? 1.90f : 1.27f+.94f*offset)/pitch,local ? 0.f : .081f*offset);
            }
            const int count=on ? std::min(n,remaining) : n;
            auto layer=[&](Effect tone,Loop& loop,float scale)
            {
                if(mode==tone || loop.gain>0)
                    loop.Mix(bank.Get(tone),out,count,mode==tone ? level*scale : 0.f,
                             d.pan,pitch,filter,.00096f);
            };
            layer(Effect::Wail,wail,1.f);
            layer(Effect::Yelp,yelp,.94f);
            layer(Effect::Piercer,piercer,.83f);
            out+=count;
            n-=count;
            if(on) remaining-=count;
            cooldown=std::max(0,cooldown-count);
        }
    }
};

struct Event
{
    Effect id=Effect::Count;
    double cursor=0;
    float gain=0,pan=0,step=1;
    int delay=0,age=0;
    void Mix(const Bank& bank,Stereo* out,int n)
    {
        if(gain<=0) return;
        const auto& sound=bank.Get(id);
        int k=std::min(delay,n);
        delay-=k;
        const int end=sound.loop ? std::min(sound.frames,WaveRate) : sound.frames;
        while(k<n && cursor<end)
        {
            const float envelope=sound.loop ? std::min(1.f,float(end-cursor)/(end*.86f)) : 1.f;
            // Let a second impact cut through a long body crunch. Ramp
            // back in over 1 ms at a trimmed start to avoid a splice click.
            const float onset=sound.attack && age<OutputRate/1000 ? float(age)/(OutputRate/1000) : 1.f;
            const float v=gain*sound.Read(cursor)*envelope*onset;
            if(++age>OutputRate/6 && (id==Effect::Collision || id==Effect::Panel))
                gain*=.999955f; // 7.2 dB down by 0.55 s at 48 kHz.
            out[k].left+=v*(1-.78f*pan);
            out[k].right+=v*(1+.78f*pan);
            cursor+=step;
            ++k;
        }
        if(cursor>=end) gain=0;
    }
};

class Mixer
{
    const Bank* bank=nullptr;
    struct CarVoice
    {
        Driver driver{};
        Loop engine[Layers],rubber,braking,flame,cinders,loose,spray,dune;
        PatrolSiren police;
        int release=0,horn=0,change=0;
        float phase=0,hz=0,pressure=0,balance=0;
        bool active=false;
    };
    // Keep extra release voices so a car leaving the nearest group does
    // not abruptly disappear when another vehicle overtakes the listener.
    CarVoice voices[Scene::Near+5]{};
    Event sounds[28]{};
    Loop wind,sand,gale,rain,downpour,drag,abrasion;
    float grit=0,gritSide=0,gritPitch=1,metal=0,metalSide=0,metalPitch=1;
    int ringWait=0,brushWait=0,burstWait=0;
    ImpactFX::Material brush=ImpactFX::Material::None;
    Loop rockDust,sandDust;
    float rock=0,sandRub=0,rockSide=0,sandSide=0,rockPitch=1,sandPitch=1;
    float rainLevel=0,dustLevel=0,windLevel=0;
    float tunnel=0,patrolGain=1;
    uint32_t random=0x97e43f61;
    float Noise()
    {
        random^=random<<13;
        random^=random>>17;
        random^=random<<5;
        return (random>>8)*(1.f/16777216);
    }
    static float Saturate(float t) { return std::clamp(t,0.f,1.f); }
    void Play(Effect id,float gain,float side,float pitch=1,int delay=0)
    {
        if(gain<.002f) return;
        auto* voice=&sounds[0];
        for(auto& e:sounds)
        {
            if(!e.gain) { voice=&e; break; }
            if(e.gain<voice->gain) voice=&e;
        }
        if(voice->gain>gain) return;
        *voice={id,double(bank->Get(id).attack),gain,side,pitch*(.94f+.12f*Noise())*(float(WaveRate)/OutputRate),delay};
    }
    void Strike(Contact h)
    {
        using enum ImpactFX::Material;
        const float energy=Saturate(h.energy),side=h.pan;
        const float hardness=1.14f-.31f*energy;
        const float level=h.gain*(.19f+1.03f*energy);
        if(h.scrape)
        {
            if(h.type==Steel || h.type==Bodywork)
            {
                if(level>=metal*.72f) { metal=level; metalSide=side; metalPitch=.63f+.52f*energy; }
                if(ringWait<=0)
                {
                    Play(Effect::Grind,.22f*level,side,.54f+energy*.52f);
                    ringWait=int(OutputRate*(.34f+.45f*Noise()));
                }
            }
            else if(h.type==Gravel || h.type==Sand)
            {
                if(h.type==Gravel && level>=rock*.72f)
                {
                    rock=level; rockSide=side; rockPitch=.71f+.62f*energy;
                }
                if(h.type==Sand && level>=sandRub*.72f)
                {
                    sandRub=level; sandSide=side; sandPitch=.66f+.59f*energy;
                }
            }
            else
            {
                const float strength=level*(h.type==Masonry ? 1.f : h.type==Foliage ? .21f : .48f);
                if(strength>=grit*.72f) { grit=strength; gritSide=side; gritPitch=.66f+.56f*energy; }
                if(h.type!=Masonry && (h.type!=brush || brushWait<=0))
                {
                    const Effect texture=h.type==Foliage ? Effect::Branch :
                        h.type==Timber ? Effect::Splinters : Effect::Plastic;
                    Play(texture,.61f*level,side,.74f+.44f*energy);
                    brushWait=int(OutputRate*(.19f+.29f*Noise()));
                    brush=h.type;
                }
            }
            return;
        }
        // The first onset is on the contact side. Lighter debris follows
        // a few dozen milliseconds later with a small amount of spread.
        const int delay=900+int(3400*Noise());
        const float scatter=std::clamp(side+.4f*Noise()-.2f,-1.f,1.f);
        Play(Effect::Thud,(h.type==Foliage ? .18f : h.type==Gravel ? .31f : .62f)*level,side,
            h.type==Sand ? .51f : hardness);
        if(h.wet>.09f)
            Play(Effect::Spatter,.62f*level*h.wet,scatter,.86f+energy*.33f,delay/2);
        switch(h.type)
        {
        case Steel:
            Play(Effect::RailHit,.94f*level,side,hardness);
            Play(Effect::SteelPing,.57f*level,side,.79f*hardness,280);
            if(energy>.46f) Play(Effect::Rattle,.27f*level,scatter,.87f,delay);
            break;
        case Bodywork:
            Play(Effect::Panel,.78f*level,side,.82f*hardness);
            Play(Effect::RailHit,.41f*level,side,.67f*hardness,138);
            if(energy>.43f) Play(Effect::Collision,.62f*level,side,.94f,348);
            if(energy>.68f) Play(Effect::Glass,.38f*level,scatter,1.03f,delay);
            break;
        case Masonry:
            Play(Effect::Rock,.94f*level,side,.76f*hardness);
            Play(Effect::Panel,.49f*level,side,.61f);
            Play(Effect::Pebbles,.48f*level,scatter,.76f,delay);
            break;
        case Timber:
            Play(Effect::Plank,1.07f*level,side,.67f*hardness);
            Play(Effect::Splinters,.85f*level,scatter,.95f,delay);
            break;
        case Foliage:
            Play(Effect::Branch,.89f*level,side,hardness);
            Play(Effect::Splinters,.4f*level,scatter,1.18f,delay);
            break;
        case Gravel:
            Play(Effect::Pebbles,.77f*level,side,hardness);
            Play(Effect::Dirt,.65f*level,scatter,.86f,delay);
            break;
        case Sand:
            Play(Effect::Dirt,.46f*level,side,.52f);
            Play(Effect::SandRoad,.34f*level,side,1.41f,delay);
            break;
        case Polymer:
            Play(Effect::Plastic,.83f*level,side,.72f*hardness);
            Play(Effect::Plastic,.39f*level,scatter,.93f,delay);
            break;
        case None: break;
        }
    }
    void Assign(const Driver& d)
    {
        if(d.token<0 || d.model<0 || d.model>=Models) return;
        auto* slot=&voices[0];
        if(d.token!=0)
        {
            slot=nullptr;
            for(auto& v:voices) if(!v.active && &v!=voices)
            {
                if(v.driver.token==d.token && v.driver.model==d.model) { slot=&v; break; }
                if(!slot || v.driver.token<0 || v.release>slot->release) slot=&v;
            }
            if(!slot) return;
        }
        auto& v=*slot;
        if(v.driver.token!=d.token || v.driver.model!=d.model)
        {
            v={};
            // Offset matching cars rather than summing identical phases.
            for(int i=0;i<Layers;++i) v.engine[i].cursor=double(Noise())*bank->Engine(d.model,i).frames;
            // Tyres in a convoy should not all play a phase-locked sample.
            // Scale offsets by each recording, including very short loops.
            auto seed=[&](Loop& loop,Effect fx){ loop.cursor=double(Noise())*bank->Get(fx).frames; };
            v.police.offset=Noise();
            seed(v.rubber,Effect::Tyre);
            seed(v.braking,Effect::Brake);
            seed(v.flame,Effect::Burn);
            seed(v.cinders,Effect::Crackle);
            seed(v.loose,Effect::Gravel);
            seed(v.spray,Effect::WetRoad);
            seed(v.dune,Effect::SandRoad);
        }
        else if(d.run>0)
        {
            if(d.model!=26 && d.shift>v.driver.shift+.35f && v.change<=0)
            {
                Play(Effect::Shift,.104f*d.gain,d.pan,1.03f);
                v.change=OutputRate/5;
            }
            if(d.slip>.68f && v.driver.slip<.31f && d.dirt+d.sand<.35f)
                Play(Effect::Skid,.47f*d.gain,d.pan,.92f);
            if(v.driver.boost && !d.boost && d.speed>8)
                Play(Effect::Release,.31f*d.gain,d.pan);
            if(d.token>0 && d.brake>.81f && v.driver.brake<.57f && d.speed>5 &&
               d.siren==0 && d.gain>.19f && !v.horn)
            {
                Play(d.model>=20 ? Effect::Beep : Effect::Horn,.37f*d.gain,d.pan);
                v.horn=OutputRate*5;
            }
        }
        v.driver=d;
        v.active=true;
        v.release=0;
    }

    void Vehicle(CarVoice& v,Stereo* out,int n)
    {
        const auto& d=v.driver;
        if(d.token<0) return;
        if(!v.active && (v.release+=n)>OutputRate/3) { v={}; return; }
        v.horn=std::max(0,v.horn-n);
        v.change=std::max(0,v.change-n);
        const float a=v.active ? d.gain : 0.f;
        const bool local=!d.token,ev=d.model==26;
        const float pan=d.pan,doppler=d.doppler;
        const float rpm=Saturate((d.rpm-850.f)/std::max(2100.f,d.limit-850.f));
        const float power=Saturate(d.load);
        const float throttle=(.51f+.4f*power+.16f*rpm)*(1-.37f*d.shift);
        const float motor=d.run*throttle*a*(local ? 1.12f : .81f)*(ev ? .34f : 1.f);
        const float filter=(.23f+.53f*power+.11f*rpm)*(.56f+.44f*std::min(1.f,d.gain));
        // Equal-power crossfades between idle, rolling and loaded takes.
        // Keep a modest amount of mechanical texture audible off throttle.
        const float climb=Saturate((rpm-.038f)/.36f);
        const float pull=Saturate((rpm-.36f+.14f*power)/.51f);
        const float mix[]={std::sqrt(1-climb),std::sqrt(climb*(1-pull)),std::sqrt(pull)};
        constexpr float ref[]={.046f,.36f,.825f};
        for(int j=0;j<Layers;++j)
        {
            const float relative=(rpm+.17f)/(ref[j]+.17f);
            const float pitch=std::clamp(relative,.61f,1.76f)*doppler;
            v.engine[j].Mix(bank->Engine(d.model,j),out,n,motor*mix[j],pan,pitch,filter);
        }
        // Reinforce the firing order on distant, bandwidth-limited takes.
        // The player already has its own pulse train. The Leaf gets only
        // a faint inverter tone over the recorded rolling and motor noise.
        if((!local || ev) && (motor>0.f || v.pressure>.00002f))
        {
            const float hz=std::min(3900.f,ev ? (326.f+42.f*d.speed)*doppler :
                                    d.rpm*(d.cylinders/120.f)*doppler);
            const float pressure=motor*(ev ? .083f*Saturate(d.speed/4.f) : .053f);
            if(!v.hz) v.hz=hz;
            for(int k=0;k<n;++k)
            {
                v.hz+=(hz-v.hz)*.00161f;
                v.pressure+=(pressure-v.pressure)*.00104f;
                v.phase+=v.hz/OutputRate;
                if(v.phase>=1.f) v.phase-=1.f;
                const float wave=std::sin(v.phase*6.28318531f);
                const float tone=v.pressure*(wave+.19f*(2*wave*wave-1));
                v.balance+=(pan-v.balance)*.00138f;
                out[k].left+=tone*(1-.76f*v.balance);
                out[k].right+=tone*(1+.76f*v.balance);
            }
        }
        const float road=Saturate(d.speed/19.f);
        const float speed=std::min(1.f,d.speed/50.f);
        const float travel=a*road;
        const float grip=Saturate(1.f-.72f*d.dirt-.65f*d.sand-.23f*d.wet);
        v.rubber.Mix(bank->Get(Effect::Tyre),out,n,
                      a*.76f*d.slip*grip,pan,(.71f+.29f*speed+.07f*d.slip+.018f*(d.model%5))*doppler);
        v.braking.Mix(bank->Get(Effect::Brake),out,n,travel*.46f*d.brake*grip,pan,(.8f+.25f*speed)*doppler);
        v.loose.Mix(bank->Get(Effect::Gravel),out,n,travel*.57f*d.dirt,pan,(.68f+.68f*speed)*doppler);
        v.spray.Mix(bank->Get(Effect::WetRoad),out,n,travel*.41f*d.wet,pan,(.69f+.54f*speed)*doppler);
        v.dune.Mix(bank->Get(Effect::SandRoad),out,n,travel*.45f*d.sand,pan,(.64f+.62f*speed)*doppler);
        v.police.Mix(*bank,d,out,n,v.active,patrolGain,burstWait);
        v.flame.Mix(bank->Get(Effect::Burn),out,n,a*d.fire*.61f,pan,doppler*.81f);
        v.cinders.Mix(bank->Get(Effect::Crackle),out,n,a*d.fire*.57f,pan,doppler);
    }

public:
    void Connect(const Bank& recordings) { bank=recordings.Ready() ? &recordings : nullptr; }
    bool Ready() const { return bank!=nullptr; }
    void Feed(const Scene& scene,bool repair)
    {
        if(!bank) return;
        for(auto& v:voices) v.active=false;
        Assign(scene.local);
        for(int i=0;i<scene.cars;++i) Assign(scene.traffic[i]);
        // Share headroom between nearby units without ducking engines or tyres.
        float policePower=0;
        for(const auto& v:voices) if(v.active)
        {
            const float strength=v.driver.gain*v.driver.siren;
            policePower+=strength*strength;
        }
        patrolGain=1.f/std::sqrt(std::max(1.f,policePower));
        for(int i=0;i<scene.hits;++i) Strike(scene.hit[i]);
        if(scene.start && scene.local.token==0 && scene.local.model!=26)
        {
            const auto& d=scene.local;
            const auto ignition=d.model==1 ? Effect::StartBMW : d.cylinders<=6 ? Effect::StartSix :
                d.cylinders==8 ? Effect::StartV8 : Effect::StartV10;
            Play(ignition,.89f,0.f,d.cylinders>12 ? .84f : d.cylinders>10 ? .95f : 1.f);
        }
        if(scene.wash>.006f)
        {
            const float speed=Saturate(scene.washSpeed/51.f);
            Play(Effect::Spatter,.38f*scene.wash,scene.washSide,.83f+.56f*speed);
            Play(Effect::Puddle,.53f*scene.wash,scene.washSide*.78f,.78f+.53f*speed,506);
        }
        if(repair)
        {
            Play(Effect::Wrench,.84f,-.32f);
            Play(Effect::Service,.78f,.38f,1.16f,15200);
        }
        windLevel=scene.wind;
        tunnel=scene.enclosure;
        rainLevel=scene.rain;
        dustLevel=scene.sand;
        if(scene.rumble>0) Play(Effect::Thunder,.82f*scene.rumble,.8f*Noise()-.4f,.92f);
    }

    float Enclosure() const { return tunnel; }
    void Render(Stereo* out,int n)
    {
        if(!bank) return;
        for(auto& v:voices) Vehicle(v,out,n);
        for(auto& e:sounds) e.Mix(*bank,out,n);
        drag.Mix(bank->Get(Effect::SteelDrag),out,n,metal*.64f,metalSide,metalPitch,.69f);
        abrasion.Mix(bank->Get(Effect::Scrub),out,n,grit*.86f,gritSide,gritPitch);
        rockDust.Mix(bank->Get(Effect::Gravel),out,n,rock*.91f,rockSide,rockPitch);
        sandDust.Mix(bank->Get(Effect::SandRoad),out,n,sandRub*.78f,sandSide,sandPitch);
        // The visual contact observer can emit every 83 ms. Bridge the gap
        // with a short decay and then release, including on a lost frame.
        const float release=std::exp(-float(n)/(OutputRate*.115f));
        metal=metal<.0001f ? 0.f : metal*release;
        grit=grit<.0001f ? 0.f : grit*release;
        rock=rock<.0001f ? 0.f : rock*release;
        sandRub=sandRub<.0001f ? 0.f : sandRub*release;
        brushWait=std::max(0,brushWait-n);
        ringWait=std::max(0,ringWait-n);
        burstWait=std::max(0,burstWait-n);
        wind.Mix(bank->Get(Effect::Gust),out,n,.29f*windLevel,.19f,.76f+.26f*windLevel,.67f,.00016f);
        sand.Mix(bank->Get(Effect::Sand),out,n,.34f*dustLevel,-.24f,.81f+.27f*dustLevel,.8f,.00021f);
        gale.Mix(bank->Get(Effect::Gale),out,n,.35f*std::max(dustLevel,windLevel*windLevel),.13f,.87f,.7f,.00017f);
        rain.Mix(bank->Get(Effect::Rain),out,n,.39f*std::sqrt(rainLevel),-.18f,.97f,.85f,.00018f);
        downpour.Mix(bank->Get(Effect::Storm),out,n,.48f*rainLevel*rainLevel,.22f,1.01f,.85f,.00018f);
    }
};
}
