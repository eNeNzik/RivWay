#include "../Source/RivWay/MotorSound.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

using namespace RivWay;
using namespace RivWay::Field;
using Surface=ImpactFX::Material;

namespace
{
void Sanity(const Bank& clips)
{
    assert(clips.Ready());
    for(int i=0;i<Models;++i)
    {
        for(int j=0;j<Layers;++j)
        {
            const auto& s=clips.Engine(i,j);
            assert(s.loop && s.frames>WaveRate/4);
            double mean=0,rms=0,jump=0;
            for(int k=0;k<s.frames;++k)
            {
                const double v=s.At(k);
                mean+=v; rms+=v*v;
                jump=std::max(jump,std::abs(v-s.At((k+1)%s.frames)));
            }
            assert(std::abs(mean/s.frames)<.012 && std::sqrt(rms/s.frames)>.06);
            assert(std::abs(s.At(0)-s.At(s.frames-1))<jump);
            // The game restarts a loop by interpolating into the first sample.
            assert(std::abs(s.Read(s.frames-.5)-.5f*(s.At(0)+s.At(s.frames-1)))<.000001f);
            for(int p=0;p<i;++p)
            {
                const auto& other=clips.Engine(p,j);
                assert(other.frames!=s.frames || std::memcmp(other.data,s.data,s.frames*2)!=0);
            }
        }
    }
    for(int i=0;i<Count;++i)
    {
        const auto& s=clips.Get(Effect(i));
        assert(s.frames>=1800);
        if(s.loop || i>int(Effect::Thud)) assert(s.attack==0);
        else
        {
            // Include the pre-roll kept for the de-click ramp but never
            // 100 ms of silence before a player hears a wall hit.
            int frame=s.attack;
            while(frame<s.frames && std::abs(s.At(frame))<.10f) ++frame;
            assert(frame<s.frames && frame-s.attack<=WaveRate*3/1000);
        }
        double peak=0.;
        for(int k=0;k<s.frames;++k) peak=std::max(peak,std::abs(double(s.At(k))));
        assert(peak>.15 && peak<1.);
    }
}

void Patrol(const Bank& clips)
{
    for(auto id:{Effect::Wail,Effect::Yelp,Effect::Piercer})
    {
        const auto& sample=clips.Get(id);
        assert(sample.loop && sample.frames>WaveRate);
        assert(std::abs(sample.At(0)-sample.At(sample.frames-1))<.09f);
    }

    PatrolSiren car,second;
    int wait=0;
    Driver d;
    d.token=0; d.gain=1; d.siren=.57f; d.speed=31;
    auto play=[&](int frames,bool active=true)
    {
        double energy=0;
        while(frames>0)
        {
            Stereo buffer[128]{};
            const int n=std::min(128,frames);
            car.Mix(clips,d,buffer,n,active,1,wait);
            wait=std::max(0,wait-n);
            for(int k=0;k<n;++k)
            {
                assert(std::abs(buffer[k].left)<.7f && std::abs(buffer[k].right)<.7f);
                energy+=buffer[k].left*buffer[k].left+buffer[k].right*buffer[k].right;
            }
            frames-=n;
        }
        return energy;
    };
    assert(play(OutputRate)>1 && car.mode==Effect::Yelp);
    assert(play(OutputRate)>1 && car.mode==Effect::Wail);
    d.brake=.88f;
    play(128);
    assert(car.mode==Effect::Piercer && wait>0);
    // Simultaneous arrivals share a pause between sharp calls.
    Stereo block[128]{};
    Driver other=d;
    other.token=2; other.doppler=1.1f;
    second.Mix(clips,other,block,128,true,1,wait);
    assert(second.mode!=Effect::Piercer);
    play(OutputRate/2);
    assert(car.mode==Effect::Yelp);
    d.brake=0; play(OutputRate);
    d.brake=1; play(128);
    assert(!wait && car.mode!=Effect::Piercer);
    play(6*OutputRate);
    assert(car.mode!=Effect::Piercer); // Holding brake must not retrigger.
    d.brake=0; play(128);
    d.slip=.8f; play(128);
    assert(car.mode==Effect::Piercer);
    d.siren=0;
    play(OutputRate/3);
    assert(play(128)==0 && car.mode==Effect::Count);

    // A distant car keeps its continuous wail, including across loop wraps.
    d=other; d.gain=.16f; d.pan=-.75f;
    for(int i=0;i<12;++i)
    {
        assert(play(OutputRate)>0 && car.mode==Effect::Wail);
        assert(car.wail.pan<-.7f && car.yelp.gain==0);
    }
    d.gain=.75f; d.pan=.8f;
    play(OutputRate/10);
    assert(car.mode==Effect::Piercer && car.piercer.pan>.7f);
    play(OutputRate/2);
    assert(car.mode==Effect::Yelp);
    // A vehicle evicted from the nearest group must fade even with its siren on.
    assert(play(OutputRate/3,false)>0 && play(128,false)==0);
    std::puts("Patrol PASS: wail, yelp, approach, cooldown, panning, loop and release");
}

void Traffic()
{
    Scene a;
    Driver d;
    d.gain=1; d.run=1;
    for(int i=1;i<=32;++i) { d.gain=.01f*i; d.token=i; a.Add(d); }
    assert(a.cars==Scene::Near);
    for(const auto& car:a.traffic) assert(car.token>32-Scene::Near);
    Transmission gearbox;
    d.model=1; d.speed=10;
    gearbox.Update(d,.1,290);
    d.speed=21;
    gearbox.Update(d,.1,290);
    assert(gearbox.gear==2 && d.shift>.9f);
    d.speed=18;
    gearbox.Update(d,.1,290);
    assert(gearbox.gear==2);
    d.model=26; d.speed=0;
    gearbox.Update(d,.1,145);
    assert(d.run==0 && d.shift==0);
    SoundFrame pending,contact;
    contact.mix.Add({Surface::Timber,-.4f,.8f,.44f,false});
    pending.Merge(contact);
    contact.mix.ClearEvents();
    contact.mix.Add({Surface::Sand,.6f,.4f,.62f,true});
    pending.Merge(contact);
    assert(pending.mix.hits==2);
    pending.ClearEvents(); assert(!pending.mix.hits);
}

void Events(const Bank& clips)
{
    // Several game frames can fit inside one audio request. Each impulse
    // survives merging, then the next request is free of stale hits.
    SoundFrame first,now,pending;
    first.volume=now.volume=.86;
    first.mix.start=true;
    first.mix.local.token=now.mix.local.token=0;
    first.mix.Splash(.83f,-.7f,42);
    first.mix.rumble=.74f;
    first.repair=true;
    now.mix.Splash(.16f,.6f,8);
    now.mix.rumble=.27f;
    now.mix.Add({Surface::Bodywork,.25f,.5f,.91f,false,.87f});
    pending.Merge(first);
    pending.Merge(now);
    assert(pending.repair && pending.mix.start && pending.mix.hits==1);
    assert(pending.mix.rumble==.74f && pending.mix.wash==.83f && pending.mix.washSide==-.7f);
    MotorSound a,b;
    a.Connect(clips);
    b.Connect(clips);
    a.Feed(pending);
    b.Feed(pending);
    pending.ClearEvents();
    assert(!pending.repair && !pending.mix.start && !pending.mix.wash && !pending.mix.hits && !pending.mix.rumble);
    int peak=0;
    for(int i=0;i<120;++i)
    {
        int16_t left[1600],right[1600];
        if(i) a.Feed(pending);
        a.Render(left,800);
        b.Render(right,800);
        assert(!std::memcmp(left,right,sizeof(left)));
        for(auto v:left) peak=std::max(peak,std::abs(int(v)));
    }
    assert(peak>1600);
    // All roadside materials have a distinguishable first second of
    // rubbing. Wet and dry hard hits differ by an added water component.
    auto play=[&](Surface type,bool scrape,float wet)
    {
        Mixer audio;
        audio.Connect(clips);
        Scene f;
        f.Add({type,.58f,.9f,.81f,scrape,wet});
        audio.Feed(f,false);
        double energy=0;
        for(int j=0;j<60;++j)
        {
            Stereo block[800]{};
            audio.Render(block,800);
            for(auto sample:block) energy+=sample.right*sample.right;
        }
        assert(energy>.01 && std::isfinite(energy));
        return energy;
    };
    // In the oncoming replay the first hit is on the left. The weaker
    // second hit on the right must stay audible above the previous tail.
    // Mirror the two strikes and repeat in rain to catch a stereo bias.
    for(float wet:{0.f,1.f}) for(float side:{-1.f,1.f})
    {
        Mixer mix;
        mix.Connect(clips);
        double prior=0.,nearEnergy=0.,farEnergy=0.;
        for(int tick=0;tick<36;++tick)
        {
            Scene s;
            s.rain=wet;
            if(!tick) s.Add({Surface::Bodywork,-.193f*side,.872f,1.f,false,wet});
            if(tick==33) s.Add({Surface::Masonry,.324f*side,.875f,.5f,false,wet});
            mix.Feed(s,false);
            Stereo samples[800]{};
            mix.Render(samples,800);
            if(tick<30) continue;
            for(const auto& p:samples)
            {
                const double l=p.left*p.left,r=p.right*p.right;
                if(tick<33) prior+=l+r;
                else { nearEnergy+=side>0 ? r : l; farEnergy+=side>0 ? l : r; }
            }
        }
        assert(nearEnergy+farEnergy>2.*prior && nearEnergy>1.5*farEnergy);
    }
    std::array<double,8> scrape{};
    for(int i=0;i<8;++i)
    {
        scrape[i]=play(Surface(i),true,0.f);
        assert(std::abs(play(Surface(i),false,0.f)-play(Surface(i),false,1.f))>.1);
        // Body panels and steel barriers share the same bare steel rasp.
        if(i>1) for(int j=0;j<i;++j) assert(std::abs(scrape[i]-scrape[j])>.01);
    }
}

double scene(const Bank& bank,int model,FILE* out)
{
    MotorSound sound;
    sound.Connect(bank);
    SoundFrame state;
    state.volume=.7;
    auto& d=state.mix.local;
    d.token=0;
    d.model=model;
    d.gain=d.run=1;
    d.limit=7200;
    double yy=0;
    for(int n=0;n<180;++n)
    {
        const auto rate=std::clamp((n-17)/112.,0.,1.);
        d.rpm=float(state.rpm=900+6000.*rate-(n>128 ? 1290. : 0.));
        d.load=float(state.load=n>16 && n<163 ? .97 : .12);
        d.shift=float(state.shift=n>128 && n<135);
        d.speed=float(state.speed=38.*rate);
        state.engine=1;
        sound.Feed(state);
        int16_t chunk[1600];
        sound.Render(chunk,800);
        if(out) assert(fwrite(chunk,sizeof(chunk),1,out)==1);
        for(auto v:chunk) yy+=double(v)*v;
    }
    return std::sqrt(yy/(1600*180))/32768.;
}

void Contacts(const Bank& bank,FILE* out)
{
    std::array<double,8> values{};
    for(int i=0;i<8;++i)
    {
        MotorSound sound;
        sound.Connect(bank);
        SoundFrame f;
        f.volume=.81;
        f.mix.Add({Surface(i),.75f,.92f,.92f,false});
        sound.Feed(f);
        int16_t chunk[1600];
        double left=0.,right=0.;
        for(int j=0;j<60;++j)
        {
            sound.Render(chunk,800);
            if(out) assert(fwrite(chunk,sizeof(chunk),1,out)==1);
            for(int k=0;k<1600;k+=2)
            {
                left+=double(chunk[k])*chunk[k];
                right+=double(chunk[k+1])*chunk[k+1];
            }
        }
        assert(right>left*2 && right>1.e8);
        for(int j=0;j<i;++j) assert(std::abs(values[j]-right)>1.e5);
        values[i]=right;
    }
}

void Busy(const Bank& bank,FILE* out)
{
    MotorSound sound;
    sound.Connect(bank);
    SoundFrame f;
    f.volume=.8;
    f.mix.wind=.64f;
    Driver d;
    d.model=6; d.token=0; d.run=d.gain=d.load=1; d.rpm=5800; d.speed=52;
    f.mix.local=d;
    double total=0;
    int peak=0;
    auto start=std::chrono::steady_clock::now();
    for(int j=0;j<540;++j)
    {
        f.mix.cars=0;
        f.mix.ClearEvents();
        f.mix.rain=j>=120 && j<340 ? .85f : 0;
        f.mix.sand=j>=340 ? .9f : 0;
        if(j<120 && j%5==0) f.mix.Add({Surface::Steel,-.62f,1,.7f,true});
        if(j==250) f.mix.Add({Surface::Bodywork,.3f,1,.9f,false});
        if(j==480) f.repair=true;
        d.wet=f.mix.rain;
        d.sand=f.mix.sand;
        for(int k=0;k<Scene::Near;++k)
        {
            d.token=k+1;
            d.model=k+9;
            d.pan=float(std::sin(.023*j+.58*k));
            d.doppler=1.f-.21f*d.pan;
            d.gain=.38f+.035f*k;
            d.siren=k>4 && j<360 ? .81f : 0;
            d.slip=k==1 && j>112 && j<168 ? .81f : 0;
            d.brake=k==2 && j>210 && j<250 ? .9f : 0;
            d.fire=k==0 && j>250 ? 1.f : 0;
            d.run=d.fire>0 ? 0.f : 1.f;
            f.mix.Add(d);
        }
        sound.Feed(f);
        f.ClearEvents();
        int16_t chunk[1600];
        sound.Render(chunk,800);
        if(out) assert(fwrite(chunk,sizeof(chunk),1,out)==1);
        for(auto v:chunk) { total+=double(v)*v; peak=std::max(peak,std::abs(int(v))); }
    }
    auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
    const auto rms=std::sqrt(total/(540*1600))/32768.;
    std::printf("8-car mix: 9 seconds in %.3f s, %.4f rms, peak %d\n",elapsed,rms,peak);
    assert(rms>.02 && rms<.36 && peak<26700);
    f={};
    sound.Feed(f);
    int16_t chunk[2*1024];
    for(int n=0;n<36;++n) sound.Render(chunk,1024);
    for(auto v:chunk) assert(v==0);
}
}

int main(int argc,char** argv)
{
    std::ifstream file("Content/Audio/Driving.rwa",std::ios::binary);
    assert(file);
    std::vector<uint8_t> bytes(std::istreambuf_iterator<char>(file),{});
    Bank bank;
    assert(!bank.Bind(nullptr,0) && !bank.Bind(bytes.data(),16));
    assert(!bank.Bind(bytes.data(),bytes.size()-1));
    bytes[16]^=1;
    assert(!bank.Bind(bytes.data(),bytes.size()));
    bytes[16]^=1;
    assert(bank.Bind(bytes.data(),bytes.size()));
    Sanity(bank);
    Patrol(bank);
    Traffic();
    Events(bank);
    FILE* out=nullptr;
    if(argc>1 && fopen_s(&out,argv[1],"wb")) return 2;
    double loudest=0,quietest=1;
    for(int model=0;model<Models;++model)
    {
        const double rms=scene(bank,model,out);
        assert(rms>.01 && rms<.18);
        loudest=std::max(loudest,rms); quietest=std::min(quietest,rms);
    }
    Contacts(bank,out);
    Busy(bank,out);
    if(out) std::fclose(out);
    std::printf("Field PASS: 30 cars (%.4f .. %.4f rms), 8 contact surfaces, %d effects, stereo, silence and invalid archives\n",quietest,loudest,Count);
}