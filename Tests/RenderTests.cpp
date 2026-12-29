#include "../Source/RivWay/RenderSetup.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

int main()
{
    using namespace RivWay::Graphics;
    static_assert(Count==4 && int(Custom)==int(Count) && ProfileCount==5);
    static_assert(TrafficDetail(Ultra,false)==Ultra && TrafficDetail(High,false)==High);
    static_assert(TrafficDetail(Ultra,true)==Medium && TrafficDetail(High,true)==Medium);
    static_assert(TrafficDetail(Low,true)==Low && TrafficDetail(Medium,true)==Medium);
    static_assert(Select(Low).Visible(1000)==1000 && Select(Medium).Visible(1000)==2000);
    static_assert(Select(High).Visible(1000)==4000 && Select(Ultra).Visible(1000)==0);
    static_assert(FarMipBias(High)==0 && FarMipBias(Ultra)==0);
    static_assert(FarMipBias(Medium)<FarMipBias(Low));
    static_assert(Sharpness(-2)==0.f && Sharpness(12)==Sharpness(10));
    static_assert(Sharpness(DefaultSharpness)>0.f && Sharpness(DefaultSharpness)<.5f);
    for(int i=1;i<=10;++i) assert(Sharpness(i)>Sharpness(i-1));
    for(int i=Low;i<Count;++i)
    {
        const auto defaults=Options::Preset(i);
        assert(defaults.aa==TSR && defaults.Percent({})==100.f);
        assert(FilterSamples[defaults.filter]==(i>=High ? 16 : i==Medium ? 8 : 4));
    }
    static_assert(ScaledDesktop(2048,1152,2560,1440,120));
    static_assert(ScaledDesktop(2048,1129,2560,1440,120));
    static_assert(ScaledDesktop(2560,1440,3840,2160,144));
    static_assert(!ScaledDesktop(1920,1080,2560,1440,120));
    static_assert(!ScaledDesktop(2048,820,2560,1440,120));
    static_assert(!ScaledDesktop(1920,1080,1920,1080,96));
    int cases=0;
    for(int mask=0;mask<16;++mask)
    {
        const Support gpu{bool(mask&1),bool(mask&2),bool(mask&4),bool(mask&8),66.67f};
        for(int standard=Low;standard<Count;++standard)
        {
            Setup prefs;
            prefs.gpu=gpu;
            assert(prefs.Mode(standard)==standard && prefs.Active(standard).distance==standard);
            assert(prefs.Active(standard).Percent(gpu)==100.f && !prefs.Active(standard).frames);
            prefs.SelectProfile(standard,Custom);
            const int start=standard;
            assert(prefs.Mode(standard)==int(Custom));
            for(int direction:{1,-1}) for(int row=0;row<OptionCount;++row)
            {
                for(int i=0;i<16;++i)
                {
                    const bool enabled=prefs.Active(standard).Enabled(row,gpu);
                    const bool changed=prefs.Change(standard,row,direction);
                    assert(standard==start && changed==enabled);
                    const auto o=prefs.Active(standard);
                    assert(Valid(o.distance) && Valid(o.shadows));
                    assert(o.filter>=0 && o.filter<3 && o.water>=0 && o.water<3);
                    assert(o.Percent(gpu)>=50.f && o.Percent(gpu)<=100.f);
                    assert(o.aa!=DLSS || (gpu.dlss && !o.Enabled(SceneScale,gpu)));
                    assert(!o.frames || (gpu.frames && gpu.reflex && o.reflex));
                    assert(!o.reflex || (gpu.reflex && (gpu.boost || o.reflex!=2)));
                    ++cases;
                }
            }
            if(gpu.reflex && gpu.frames)
            {
                prefs.manual.frames=0;
                prefs.manual.reflex=0;
                prefs.Change(standard,FrameGeneration,1);
                assert(prefs.manual.frames && prefs.manual.reflex==1);
                prefs.Change(standard,Reflex,-1);
                assert(!prefs.manual.frames && !prefs.manual.reflex);
            }
            prefs.manual.distance=(start+1)%Count;
            prefs.SelectProfile(standard,Low);
            assert(standard==Low && !prefs.custom && prefs.Active(standard).distance==Low);
            prefs.SelectProfile(standard,Custom);
            assert(prefs.Active(standard).distance==(start+1)%Count);
            for(int bad:{-999,-1,99,999})
            {
                Options o{bad,bad,bad,bad,bad,bad,bad,bad};
                o.Validate(gpu);
                assert(o.scale==0 && o.aa==TSR && o.filter==2 && o.distance==High && !o.frames);
                assert(o.Percent(gpu)==100);
            }
            standard=start;
        }
    }
    std::printf("Graphics profiles PASS %d adjustments, 16 device capability combinations\n",cases);
}
