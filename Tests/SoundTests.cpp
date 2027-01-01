#include "../Source/RivWay/MotorSound.h"
#include "../Source/RivWay/DriveMusic.h"
#include <cassert>
#include <cstdio>
#include <string_view>
using namespace RivWay;

namespace
{
void RadioTest()
{
    using namespace Radio;
    struct Library
    {
        int start[Count]{},offset[Count]{};
        int missing=-1;
        int Frames(int id) const { return missing==id ? 0 : Rate*7; }
        void Read(int id,int16_t* out,int frames,bool reset)
        {
            if(reset) { ++start[id]; offset[id]=0; }
            assert(offset[id]+frames<=Frames(id));
            offset[id]+=frames;
            for(int i=0;i<frames;++i)
            {
                out[2*i]=id<Roam ? 8000 : 0;
                out[2*i+1]=id<Roam ? 0 : 8000;
            }
        }
    } audio;
    Player mix;
    Request r;
    r.prefs.level=10;
    std::array<int16_t,2*509> buffer{};
    auto play=[&](double seconds)
    {
        for(int todo=int(Rate*seconds);todo>0;todo-=509)
        {
            const int n=std::min(todo,509);
            std::fill(buffer.begin(),buffer.end(),int16_t(0));
            mix.Mix(audio,r,buffer.data(),n);
        }
    };
    play(3.);
    assert(mix.Current()==0 && buffer[0]>7900 && !buffer[1]);
    r.chase=true;
    play(.45);
    assert(mix.Current()==10 && buffer[0]>5000 && buffer[1]>5000);
    play(.65);
    assert(!buffer[0] && buffer[1]>7900);
    // Change category twice inside one fade and remove the current song.
    r.chase=false; play(.1); r.chase=true; play(.14);
    const int exclude=mix.Current();
    r.prefs.Change(exclude+2,1);
    play(.45);
    assert(mix.Current()>=Roam && mix.Current()!=exclude);
    r.preview=2; play(.6);
    assert(mix.Current()==2 && buffer[0]>7900 && !buffer[1]);
    r.preview=-1;
    r.prefs.enabled=false;
    play(.8);
    assert(mix.Current()<0 && !buffer[0] && !buffer[1]);
    r.prefs.enabled=true;
    r.prefs.tracks=1;
    play(.25);
    assert(mix.Current()==-1); // all pursuit titles are off
    r.chase=false;
    play(15.);
    assert(audio.start[0]>=4 && mix.Current()==0);
    r.prefs.level=0;
    play(.6);
    assert(!buffer[0] && !buffer[1] && mix.Current()<0);
    r.prefs={};
    r.prefs.tracks=0;
    buffer.fill(12003);
    mix.Mix(audio,r,buffer.data(),509);
    for(int16_t sample:buffer) assert(sample==12003);
    r.prefs={};
    audio.missing=5;
    mix.Start(5);
    play(36.);
    for(int i=0;i<Roam;++i) assert(bool(audio.start[i])==(i!=5));
    assert(!audio.start[5]);
    r.prefs.level=-55; r.prefs.tracks=1<<16; r.prefs.Validate();
    assert(!r.prefs.level && !r.prefs.tracks);
    std::puts("Radio PASS: chase crossfade, interrupted fades, track selection, mute, repeat and playlist");
}
}

// A fixture for the running game synthesizer. Pass a filename to audition
// the same 48 kHz, signed 16-bit stereo blocks consumed by Unreal.
int main(int argc,char** argv)
{
    RadioTest();
    FILE* out=nullptr;
    if(argc>1 && fopen_s(&out,argv[1],"wb")) return 2;
    MotorSound sound;
    SoundFrame f;
    constexpr int Block=MotorSound::Rate/60;
    int highest=0;
    auto section=[&](const char* name,int frames,auto tick)
    {
        int16_t audio[2*Block];
        double total=0,right=0,left=0;
        int peak=0;
        for(int i=0;i<frames;++i)
        {
            f.ClearEvents();
            tick(i);
            sound.Feed(f);
            sound.Render(audio,Block);
            if(out) assert(fwrite(audio,sizeof(audio),1,out)==1);
            for(int j=0;j<2*Block;++j)
            {
                const int n=audio[j];
                peak=std::max(peak,std::abs(n));
                total+=double(n*n);
                (j%2 ? right : left)+=double(n*n);
            }
        }
        highest=std::max(peak,highest);
        const double rms=std::sqrt(total/(frames*2*Block))/32768.;
        std::printf("%-9s rms=%.5f peak=%.4f\n",name,rms,peak/32768.);
        std::fflush(stdout);
        assert(peak<27000);
        if(std::string_view(name)=="mute") assert(!peak);
        else assert(rms>.001 && rms<.32);
        return right-left;
    };
    f.volume=.7;
    section("countdown",180,[&](int i){ if(i%60==0) f.cues.shots[FX::Countdown].Offer(.86,0); });
    section("start",60,[&](int i){ if(!i) f.cues.shots[FX::Launch].Offer(1,0); });
    section("spikes",60,[&](int i){ if(!i) f.cues.shots[FX::Strip].Offer(.77,.18); });
    const double puncture=section("puncture",120,[&](int i)
    {
        if(!i) f.cues.shots[FX::Puncture].Offer(1.,-.56);
        f.cues.flat={i<97 ? .94 : 0.,-.56};
        f.cues.wheelHz=13.-i*.055;
    });
    assert(puncture<0);
    section("pressure",90,[&](int i){ if(!i) f.cues.shots[FX::Pressure].Offer(1.,0); });
    section("barrier",60,[&](int i){ if(!i) f.cues.shots[FX::Panel].Offer(.95,.56); });
    section("aircraft",240,[&](int i)
    {
        const double t=(i-120)/120.;
        f.cues.rotor={.88*(1.-t*t),t};
        f.cues.doppler=1.-t*.15;
    });
    f.cues={};
    section("buttons",60,[&](int i){ f.open=i==5; f.click=i==28 || i==42; });
    f.engine=1;
    section("idle",60,[&](int){});
    section("sprint",300,[&](int i)
    {
        f.rpm=i<180 ? 900+6700.*i/180 : 4950+(i-180)*22.;
        f.load=1; f.speed=i*.117;
        f.shift=i>=180 && i<188;
    });
    section("nitrous",120,[&](int i){ f.boost=1; f.speed+=.24; f.gate=i==82; });
    f.boost=0;
    section("drift",120,[&](int i){ f.slip=std::min(.8,i/25.); f.speed-=.1; });
    f.slip=0; f.siren=1.; f.side=1.; f.load=.3;
    const auto pan=section("siren",180,[&](int i){ f.doppler=1.17-i*.002; });
    assert(pan>0);
    f.siren=0; f.engine=0; f.speed=0;
    section("impact",90,[&](int i){ if(i==6) f.impact=1; });
    section("service",60,[&](int i){ f.repair=i==4; });
    f.volume=1; f.engine=f.siren=f.load=f.slip=f.boost=f.pass=1; f.speed=120;
    section("stress",120,[&](int i){
        f.cylinders=6+2*((i/30)%4);
        f.rpm=9000; f.gate=i%14==0;
        if(i%15==0) f.impact=1;
    });
    f.volume=0;
    section("fade",30,[&](int){});
    section("mute",30,[&](int){});
    if(out) fclose(out);
    // Packet boundaries and block size cannot reset oscillators or filters.
    MotorSound a,b;
    int16_t original[8192],chunked[8192];
    SoundFrame input;
    input.volume=input.engine=input.load=1;
    input.rpm=4700;
    input.gate=true;
    input.cues.shots[FX::Launch].Offer(1.,0.);
    SoundFrame later=input;
    later.ClearEvents(); later.impact=.6;
    later.cues.rotor={.4,.5};
    input.Merge(later);
    assert(input.gate && input.impact==.6 && input.cues.shots[FX::Launch].gain==1.);
    a.Feed(input); b.Feed(input);
    a.Render(original,4096);
    for(int i=0;i<8;++i) b.Render(chunked+i*1024,512);
    assert(std::equal(original,original+8192,chunked));
    std::printf("Audio PASS: stereo, variable blocks, mute, impulse merge and %d peak\n",highest);
}
