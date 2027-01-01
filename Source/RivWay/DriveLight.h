#pragma once
#include "WeatherCycle.h"

namespace RivWay::DriveLight
{
// Only these small preferences are persisted. Derived values are evaluated
// at the active camera, never written to a car, network packet or save.
constexpr int DefaultShutter=3;
enum Look : int { Neutral, Natural, Film, Looks };
constexpr int Shutter(int v) { return v<0 ? 0 : v>10 ? 10 : v; }
constexpr int Profile(int v) { return v>=0 && v<Looks ? v : Natural; }

// Match projected screen size, preserving the 8:5 reflection frustum.
// Resize only on a real quality or viewport change, never on a wave crest.
constexpr int MirrorPixels(int water,int viewport,bool optimize)
{
    if(water<=0) return 0;
    if(water==1) return 768;
    if(viewport>=2340) return optimize ? 1280 : 1536;
    return viewport>=1660 ? 1024 : 832;
}

struct Exposure
{
    double amount=0.,maximum=0.;
    Exposure(double metresPerSecond,int setting,bool driving)
    {
        // Native velocity vectors keep the player at rest relative to the
        // chase camera. Limit the peripheral streak in percent of view width.
        const double slider=.1*Shutter(setting);
        if(!driving || !slider) return;
        const double travel=Weather::Rise(std::abs(metresPerSecond),19.,73.);
        amount=slider*travel*.32;
        maximum=(.24+1.31*slider)*travel;
    }
};

// Palettes are computed before the tonemapper. White signs and HUD pixels
// are rendered later and are never passed through the colour transform.
struct Grade
{
    double contrast=1.,saturation=1.,shade=0.,warm=0.,toe=0.,high=1.;
    Grade(const Weather::Conditions& w,int profile)
    {
        const int look=Profile(profile);
        if(look==Neutral) return;
        const double power=look==Film ? 1. : .58;
        const double night=1.-w.sun.daylight;
        const double gold=w.sun.gold;
        const double cover=w.cloud;
        shade=power*(.041+.024*gold+.017*night-.018*cover);
        warm=power*(.029+.046*gold-.038*cover-.017*night);
        contrast+=power*(.068-.066*night-.038*cover);
        saturation-=power*(.058+.067*cover+.042*gold+.032*night);
        // Preserve dark paint and the road shoulder in the rain.
        toe=power*(.00034+.00041*night+.00039*cover);
        high-=power*(.037+.031*gold);
    }
};

struct Scatter
{
    double skyMix,angle,penumbra,fog,phase,street,beam,contact;
    explicit Scatter(const Weather::Conditions& w)
    {
        const double overcast=w.cloud,water=w.rain;
        const double dust=w.sand,twilight=w.sun.gold;
        skyMix=Weather::Rise(overcast,.075,.945);
        angle=1.45+twilight*.64+overcast*2.91+1.29*w.loft;
        penumbra=.37+.62*overcast+.18*twilight+.42*w.loft;
        fog=.64+.205*water+.079*dust+.074*twilight+.163*w.loft+.067*w.storm;
        phase=.48-.21*water-.057*dust+.16*w.loft;
        street=.086+.41*water+.106*overcast+.27*w.loft;
        beam=.36+.73*water+.24*dust+.14*overcast+.38*w.loft+.21*w.storm;
        contact=.65-.24*overcast;
    }
};
}
