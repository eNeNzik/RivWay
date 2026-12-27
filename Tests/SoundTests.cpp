#include "../Source/RivWay/MotorSound.h"
#include <cassert>
#include <cstdio>
#include <string_view>
using namespace RivWay;

// A fixture for the running game synthesizer. Pass a filename to audition
// the same 48 kHz, signed 16-bit stereo blocks consumed by Unreal.
int main(int argc,char** argv)
{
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
    SoundFrame later=input;
    later.gate=false; later.impact=.6;
    input.Merge(later);
    assert(input.gate && input.impact==.6);
    a.Feed(input); b.Feed(input);
    a.Render(original,4096);
    for(int i=0;i<8;++i) b.Render(chunked+i*1024,512);
    assert(std::equal(original,original+8192,chunked));
    std::printf("Audio PASS: stereo, variable blocks, mute, impulse merge and %d peak\n",highest);
}
