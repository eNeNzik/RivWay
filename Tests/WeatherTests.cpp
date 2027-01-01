#include "../Source/RivWay/RainCover.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;

int main()
{
    namespace Wx=RivWay::Weather;
    static_assert(Wx::Variable==0 && Wx::Clear==1 && Wx::Windy==2 && Wx::Showers==3);
    Wx::Choice invalid{777,-5};
    invalid.Validate();
    assert(invalid==Wx::Choice{});
    Wx::System cloud;
    cloud.Reset(0.,{});
    bool darkness=false,sunset=false,morning=false,downpour=false,wind=false,after=false;
    int daylight=0;
    const int frames=int(Wx::DaySeconds*60);
    double last=Wx::SolarHour(0.),total=0.;
    for(int frame=0;frame<frames;++frame)
    {
        const auto previous=cloud.Sample(0.);
        cloud.Advance(1./60.,{});
        const auto w=cloud.Sample(0.);
        const auto hour=Wx::SolarHour(cloud.seconds);
        const auto delta=std::fmod(hour+24.-last,24.);
        assert(delta>0 && delta<.001);
        total+=delta;
        last=hour;
        assert(std::abs(previous.sun.daylight-w.sun.daylight)<.002);
        assert(std::abs(previous.gust-w.gust)<.024 && w.gust>0.);
        assert(std::abs(previous.rain-w.rain)<.003);
        assert(w.wet>=0. && w.wet<=1. && w.pools>=0. && w.pools<=1.);
        if(w.sun.daylight>.5) ++daylight;
        morning|=w.sun.gold>.98 && w.sun.dawn>.97;
        sunset|=w.sun.gold>.98 && w.sun.dawn<.03;
        darkness|=w.sun.moon>.99 && w.sun.daylight==0.;
        downpour|=w.rain>.99 && w.pools>.94;
        wind|=w.gust>1.62;
        after|=w.rain<.001 && w.pools>.4;
        for(double dry:{.416,.52,.75,1.})
        {
            const auto desert=cloud.Sample(dry);
            assert(desert.rain==0. && desert.wet==0. && desert.pools==0.);
        }
    }
    assert(std::abs(total-24.)<.00001 && daylight>frames/2);
    assert(morning && sunset && darkness && downpour && wind && after);
    // Fixed camera time must agree with continuous driving on the same day.
    Wx::System wet,seek;
    const Wx::Choice passing{Wx::Afternoon,Wx::Variable};
    for(int i=0;i<248*60;++i) wet.Advance(1./60.,passing);
    seek.Reset(248.,passing);
    const auto later=seek.Sample(0.);
    assert(later.rain<.001 && later.pools>.4 && later.wet>.35);
    assert(std::abs(later.pools-wet.Sample(0.).pools)<.005);
    assert(seek.Sample(.52).pools==0. && seek.Sample(.52).wet==0.);
    cloud.Reset(133.,{Wx::Night,Wx::Showers});
    for(int i=0;i<240;++i) cloud.Advance(0.,cloud.choice);
    assert(cloud.seconds==133. && cloud.Sample(0.).rain==1.);
    assert(cloud.Sample(0.,1.).rain==0.);
    int bores=0,desert=0,fields=0,alpine=0;
    for(const auto& road:Roads())
    {
        const auto here=(road.a+road.b)*.5;
        const Wx::Habitat zone(here);
        const auto rain=cloud.Sample(zone.arid);
        if(zone.arid>.52) { ++desert; assert(rain.pools==0. && rain.rain==0.); }
        fields+=zone.grain>.73;
        alpine+=zone.mountain>.73;
        if(!road.tunnel()) continue;
        const Wx::Cover roof(here,road.main());
        assert(roof.tunnel && roof.Shade(here)==1.);
        ++bores;
    }
    assert(bores && desert && fields && alpine);
    for(const auto& station:ServiceBays())
    {
        const auto p=station.Pump();
        const Wx::Cover roof(p,Nearest(station.origin).main());
        assert(roof.bay && roof.Shade(p)==1.);
        assert(roof.Shade(p+station.forward*17.)==0.);
        assert(roof.Shade(station.origin)==0.);
    }
    for(int i=0;i<600;++i) cloud.Advance(.02,{Wx::Morning,Wx::Clear});
    assert(cloud.current.rain<.001 && cloud.film>.1 && cloud.basin>.3);
    for(int i=0;i<30000;++i) cloud.Advance(.02,{Wx::Afternoon,Wx::Clear});
    assert(cloud.film<.001 && cloud.basin<.001);
    // Water remains attached at a standstill. A roof stops new drops,
    // driving clears them faster and a new vehicle starts from its own site.
    Wx::PanelFilm body;
    body.Advance(1./60.,1.,1.,0.,false);
    assert(body.beads==1. && !body.wind);
    Wx::PanelFilm fast=body;
    for(int f=0;f<8*60;++f)
    {
        body.Advance(1./60.,0.,0.,0.,true);
        fast.Advance(1./60.,0.,0.,75.,true);
    }
    assert(body.beads>.48 && fast.beads<.1 && fast.wind>.99);
    fast.Advance(1./60.,0.,0.,0.,false);
    assert(fast.beads==0. && !fast.wind);
    fast.Advance(.02,0.,1.,70.,false);
    assert(fast.beads>.1 && fast.beads<.2);
    const double paused=fast.beads;
    fast.Advance(0.,1.,1.,0.,true);
    assert(fast.beads==paused);
    // Verify dry biomes, roof cutouts, the delayed single report and
    // continuity of the weather presets at real and low render rates.
    for(int fps:{16,60,144})
    {
        Wx::System air;
        Wx::Thunder echo;
        const Wx::Choice storm{Wx::Afternoon,Wx::Thunderstorm};
        air.Reset(0.,storm);
        int claps=0;
        double brightest=0.;
        const double dt=1./fps;
        for(int i=0;i<107*fps;++i)
        {
            air.Advance(dt,storm);
            const auto over=air.Sample(0.);
            const auto dry=air.Sample(.76);
            assert(over.rain>.79 && over.storm>.77 && over.loft==0.);
            assert(!dry.rain && !dry.flash && !dry.storm && !dry.wet && !dry.pools);
            assert(over.flash>=0. && over.flash<=1.);
            brightest=std::max(brightest,over.flash);
            if(echo.Advance(air.seconds,dt,over)>0.)
            {
                ++claps;
                const double elapsed=air.seconds-over.discharge;
                assert(std::abs(elapsed-over.distance/343.)<dt+.0001);
                assert(!over.flash);
            }
            const double before=echo.delay;
            assert(echo.Advance(air.seconds,0.,over)==0. && echo.delay==before);
        }
        assert(claps==4 && brightest>.65);
        air.Reset(7.,storm);
        echo={};
        for(int f=0;f<10*fps;++f)
        {
            air.Advance(dt,storm);
            assert(echo.Advance(air.seconds,dt,air.Sample(0.))==0.);
        }
    }
    for(int mode=0;mode<Wx::ForecastCount;++mode)
    {
        Wx::System air;
        const Wx::Choice preset{Wx::Night,mode};
        air.Reset(0.,preset);
        double peak=0.,minimum=2.;
        for(int i=0;i<9000;++i)
        {
            air.Advance(.1,preset);
            const auto wetland=air.Sample(0.);
            const auto desertAir=air.Sample(.99);
            assert(!wetland.sand && !wetland.loft && !desertAir.rain && !desertAir.pools);
            assert(!air.Sample(0.,1.).rain);
            assert(desertAir.sand<=.5 && desertAir.loft<=.5 && desertAir.loft>=0.);
            if(mode==Wx::Drizzle) assert(wetland.rain>.12 && wetland.rain<.33 && wetland.pools<.5);
            if(mode==Wx::Sandstorm) assert(wetland.rain==0. && !wetland.storm);
            peak=std::max(peak,desertAir.loft);
            minimum=std::min(minimum,desertAir.loft);
        }
        if(mode==Wx::Variable || mode==Wx::Sandstorm) assert(peak>.405 && peak<=.5 && peak-minimum>.155);
        if(mode==Wx::Windy) assert(peak>.125 && peak<.255);
        if(mode==Wx::Clear) assert(!peak);
    }
    std::printf("RivWay weather PASS | frames=%d daylight=%d desert=%d farms=%d mountains=%d tunnel=%d canopies=%d\n",
        frames,daylight,desert,fields,alpine,bores,int(ServiceBays().size()));
}
