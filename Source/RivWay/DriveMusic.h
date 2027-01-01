#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace RivWay::Radio
{
// Stable indices double as bits in the listener's saved playlist.
constexpr const char* Titles[]={
    "Coastline Run","Night Ferry","Pine Ridge","Afterimage","Dry Lake",
    "Glass Tunnels","Switchback","Copper Sky","Slipstream","City Limits",
    "Red Sector","No Exit","Closing Ring"
};
constexpr int Roam=10,Count=int(sizeof(Titles)/sizeof(Titles[0])),All=(1<<Count)-1;
constexpr int Rate=48000;
static_assert(Count==13);

struct Settings
{
    int level=6,tracks=All;
    bool enabled=true;
    bool Has(int index) const { return index>=0 && index<Count && (tracks&(1<<index)); }
    void Validate()
    {
        level=std::clamp(level,0,10);
        tracks&=All;
    }
    void Change(int row,int step)
    {
        if(!row) enabled=!enabled;
        else if(row==1) level=std::clamp(level+step,0,10);
        else if(row>=2 && row<Count+2) tracks^=1<<(row-2);
    }
    bool operator==(const Settings&) const = default;
};

struct Request
{
    Settings prefs;
    int preview=-1;
    bool chase=false,menu=false;
    double duck=0.;
};

// The game only submits intent. Playback position, transition timing and
// next-track order belong to the audio clock even during a long game frame.
class Player
{
    struct Voice
    {
        int position=0;
        double fade=0.;
    };
    std::array<Voice,Count> voices{};
    int next[2]={0,Roam},active=-1;
    double master=0.,increment=1./Rate;
    static constexpr int Overlap=Rate*3,Block=256;
    template<class Source> int Select(Source& library,const Request& choice,bool& audition)
    {
        const auto& prefs=choice.prefs;
        if(!prefs.enabled || !prefs.level) return -1;
        auto ready=[&](int index){ return prefs.Has(index) && library.Frames(index)>0; };
        if(ready(choice.preview)) { audition=true; return choice.preview; }
        const int bank=choice.chase ? 1 : 0;
        const int first=bank ? Roam : 0,size=bank ? Count-Roam : Roam;
        const bool same=active>=first && active<first+size && ready(active);
        if(same && voices[active].position+Overlap<library.Frames(active)) return active;
        int candidate=next[bank];
        // Three and ten are coprime. Visit every enabled title before
        // returning to one, with an independent cursor for police chases.
        const auto advance=[&](int i){ return first+(i-first+(bank ? 1 : 3))%size; };
        for(int tries=0;tries<size;++tries,candidate=advance(candidate))
            if(candidate!=active && ready(candidate))
            {
                next[bank]=advance(candidate);
                return candidate;
            }
        return same ? active : -1;
    }
public:
    void Start(unsigned seed)
    {
        next[0]=int(seed%Roam);
        next[1]=Roam+int((seed/11)%(Count-Roam));
    }
    int Current() const { return active; }

    // Source reads from already-open, memory-backed streams. No file access,
    // scene queries, UObject calls or render-thread timers in this loop.
    template<class Source> void Mix(Source& library,const Request& request,int16_t* pcm,int frames)
    {
        while(frames>0)
        {
            const int n=std::min(frames,Block);
            bool audition=false;
            const int chosen=Select(library,request,audition);
            if(chosen!=active)
            {
                const bool manual=chosen<0 || audition || (active>=0 && !request.prefs.Has(active));
                const bool incoming=chosen>=Roam && active<Roam;
                increment=1./(Rate*(manual ? .32 : incoming ? .91 : 2.83));
                active=chosen;
            }
            float mixed[Block*2]{};
            for(int id=0;id<Count;++id)
            {
                auto& v=voices[id];
                if(id!=active && v.fade<=0.) continue;
                const int length=library.Frames(id);
                const int read=std::min(n,length-v.position);
                if(read<=0) { v={}; continue; }
                int16_t samples[Block*2];
                library.Read(id,samples,read,v.position==0);
                for(int k=0;k<read;++k)
                {
                    v.fade=std::clamp(v.fade+(id==active ? increment : -increment),0.,1.);
                    // Equal-power blend, with a short independent seam guard
                    // for one enabled song or the last block of a short clip.
                    const auto window=std::min(1.,(length-v.position-k)/(.24*Rate));
                    const float gain=float(std::sin(1.5707963267948966*v.fade)*window);
                    mixed[k*2]+=samples[k*2]*gain;
                    mixed[k*2+1]+=samples[k*2+1]*gain;
                }
                v.position+=read;
                if(v.position==length || v.fade==0.) v={};
            }
            const double level=request.prefs.level*.1;
            const double to=level*(.5+.5*level)*(request.menu && !audition ? .73 : 1.)*
                            (1.-.45*std::clamp(request.duck,0.,1.));
            for(int k=0;k<n;++k)
            {
                master+=(to-master)*.00062;
                for(int ch=0;ch<2;++ch)
                {
                    const int at=k*2+ch;
                    const double sum=pcm[at]+mixed[at]*master;
                    const double over=std::max(0.,std::abs(sum)-25800.);
                    // Only compress peaks. With the soundtrack muted the
                    // original effects samples pass through bit for bit.
                    pcm[at]=int16_t(over>0 ? std::copysign(25800.+6600.*over/(6600.+over),sum) : sum);
                }
            }
            pcm+=2*n;
            frames-=n;
        }
    }
};
}
