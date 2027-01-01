#pragma once
#include "ContactMaterial.h"
#include <algorithm>
#include <cmath>

namespace RivWay::ImpactFX
{
// Rendering policy only. Part counts describe a single contact, not speed
// along the road. A glancing rub is renewed by Witnesses roughly every 83 ms.
struct Plume
{
    int sparks=0,chunks=0,flakes=0,grains=0,clouds=0,drops=0;
    double energy=0.,force=0.,pulse=0.,water=0.,dust=0.;
    bool glass=false;
    int Count() const { return sparks+chunks+flakes+grains+clouds+drops+int(pulse>0.); }
    Plume(Material material,double speed,bool scrape,double wet)
    {
        if(material==Material::None || !(speed>0.)) return;
        // A slow brush produces friction audio before enough heat builds
        // to throw sparks. Keep quiet manoeuvres free of large fragments.
        if(scrape && speed<.58) return;
        water=std::clamp(wet,0.,1.);
        const double raw=std::clamp((speed-.9)/(scrape ? 8.4 : 25.5),0.,1.);
        energy=raw*raw*(3.-2.*raw);
        const bool steel=material==Material::Steel,body=material==Material::Bodywork;
        const bool metal=steel || body;
        force=scrape ? .27+.43*energy : .29+.71*std::sqrt(energy);
        const double amount=scrape ? .06+.13*energy : .095+.905*energy;
        if(metal)
        {
            const double ignition=scrape ? std::clamp((speed-.95)/.93,0.,1.) :
                                         std::clamp((speed-3.4)/3.6,0.,1.);
            const double heat=ignition*(steel ? 1. : .64)*(1.-.53*water);
            sparks=int((scrape ? 4.+13.*energy : 2.+59.*energy)*heat+.5);
            pulse=std::max(0.,energy-.08)*heat*(scrape ? .27 : .95);
            glass=body && !scrape && speed>=13.6;
            flakes=int((body ? 28. : 11.)*amount);
            chunks=int((body ? 30. : 14.)*amount);
            grains=int(15.*amount);
            dust=body ? .38 : .25;
        }
        else
        {
            using enum Material;
            switch(material)
            {
            case Timber: chunks=int(47.*amount); grains=int(41.*amount); dust=.61; break;
            case Masonry: chunks=int(37.*amount); grains=int(54.*amount); dust=.84; break;
            case Foliage: chunks=int(55.*amount); grains=int(31.*amount); dust=.48; break;
            case Sand: grains=int(92.*amount); dust=.96; break;
            case Gravel: chunks=int(22.*amount); grains=int(69.*amount); dust=.83; break;
            case Polymer: chunks=int(38.*amount); grains=int(17.*amount); dust=.29; break;
            default: break;
            }
        }
        drops=int((scrape ? 11. : 45.)*water*(.16+.84*energy));
        dust*=force*(1.-.84*water);
        clouds=int((metal ? 5. : material==Material::Sand ? 16. : 12.)*amount+(!scrape || !metal));
    }
};
}
