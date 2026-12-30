#include "../Source/RivWay/DriveLight.h"
#include <cassert>
#include <cmath>
#include <cstdio>

int main()
{
    using namespace RivWay;
    using namespace DriveLight;
    static_assert(Shutter(-12)==0 && Shutter(11)==10 && Shutter(DefaultShutter)==3);
    static_assert(Profile(-1)==Natural && Profile(Looks)==Natural && Profile(Film)==Film);
    static_assert(MirrorPixels(0,3840,false)==0 && MirrorPixels(1,1920,true)==768);
    static_assert(MirrorPixels(2,1920,true)==1024 && MirrorPixels(2,2560,true)==1280);
    for(int width:{1280,1920,2560,3840})
    {
        const int pixels=MirrorPixels(2,width,true);
        assert(pixels%8==0 && pixels<=MirrorPixels(2,width,false));
    }
    assert(Exposure(140.,0,true).amount==0.);
    assert(Exposure(140.,10,false).amount==0.);
    for(int slider=0;slider<=10;++slider)
    {
        double previous=0.;
        for(int n=0;n<=3200;++n)
        {
            const double speed=n/20.;
            const Exposure shutter(speed,slider,true),backwards(-speed,slider,true);
            assert(shutter.amount==backwards.amount && shutter.maximum==backwards.maximum);
            assert(shutter.amount>=previous && shutter.amount<=.32 && shutter.maximum<=1.551);
            assert(shutter.amount-previous<.0005);
            if(speed<=19. || !slider) assert(shutter.amount==0. && shutter.maximum==0.);
            if(slider==DefaultShutter) assert(shutter.amount<.097 && shutter.maximum<.64);
            previous=shutter.amount;
        }
        if(slider>0) assert(previous>Exposure(100.,slider-1,true).amount);
    }
    int samples=0;
    for(int forecast=Weather::Variable;forecast<Weather::ForecastCount;++forecast)
    {
        Weather::System air;
        const Weather::Choice scene{Weather::Cycle,forecast};
        air.Reset(0.,scene);
        for(int tick=0;tick<14400;++tick)
        {
            air.Advance(.1,scene);
            for(double sand:{0.,.45,1.})
            {
                const auto w=air.Sample(sand);
                const Grade none(w,Neutral),daily(w,Natural),cinema(w,Film);
                const Scatter s(w);
                assert(none.saturation==1. && none.contrast==1. && none.high==1. && none.toe==0.);
                assert(cinema.saturation<daily.saturation && daily.saturation<1.);
                assert(cinema.saturation>.79 && cinema.contrast>=.96 && cinema.contrast<1.07);
                assert(cinema.toe>0. && cinema.toe<.0012 && cinema.high>.93);
                assert(s.skyMix>=0. && s.skyMix<=1. && s.fog>.6 && s.fog<=1.);
                assert(s.beam>=.31 && s.beam<1.7 && s.street<.61);
                assert(s.contact>=.4 && s.contact<=.65 && s.angle>=1.45 && s.angle<5.1);
                if(sand==1.) assert(w.rain==0.);
                ++samples;
            }
        }
    }
    Weather::Conditions storm;
    storm.cloud=storm.rain=1.;
    const Scatter wet(storm),dry(Weather::Conditions{});
    assert(wet.beam>dry.beam && wet.street>dry.street && wet.fog>dry.fog && wet.phase<dry.phase);
    assert(wet.skyMix==1. && dry.skyMix==0. && wet.penumbra>dry.penumbra && wet.contact<dry.contact);
    std::printf("Drive light PASS | %d weather samples, 3 palettes, 11 shutter steps\n",samples);
}
