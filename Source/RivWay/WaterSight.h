#pragma once
#include "Waterline.h"

namespace RivWay::Shore
{
// Survey the same bed as IslandMesh::Wet. A deep valley or a road deck
// may hide almost the entire plane although a ray still reaches water.
struct Footprint
{
    double area=0.,tallest=0.,nearest=1.e9;
    double Strength() const
    {
        // Small slivers retain the water shader's Fresnel colour and
        // moving caustics. Blend the planar contribution in continuously.
        const double broad=Smooth((area-.0025)/.0125);
        const double slit=Smooth((tallest-.056)/.125);
        const double close=Smooth((82.-nearest)/42.)*Smooth(tallest/.036);
        // At a shallow angle the horizon can fill an entire edge even
        // when the first visible water is kilometres away. In a narrow
        // view use the material's sky and haze at that range. Wide views
        // (a bridge or an open beach) retain the actual opposite shore.
        const double expanse=Smooth((area-.135)/.192);
        const double reach=193.+547.*expanse;
        const double fog=Smooth((reach-nearest)/(.56*reach));
        return std::max({broad,slit,close})*fog;
    }
};

struct Sight
{
    Point origin,forward;
    double height,halfAngle,pitch=0.,vertical=.617;
    template<class Land,class SurfaceAt>
    Footprint Measure(double reach,Land land,SurfaceAt water,bool horizontal) const
    {
        constexpr int half=11;
        const double low=std::tan(std::max(-1.553,pitch-vertical));
        const double high=std::tan(std::min(1.553,pitch+vertical));
        const double rise=std::tan(pitch),size=2.*std::tan(vertical);
        auto screen=[&](double slope) {
            return .5+(slope-rise)/((1.+slope*rise)*size);
        };
        Footprint visible;
        for(int k=-half;k<=half;++k)
        {
            const double u=double(k)/half*std::tan(halfAngle);
            const double c=1./std::sqrt(1.+u*u);
            const auto dir=(forward+forward.normal()*u)*c;
            double horizon=low,amount=0.;
            if(horizontal && horizon>=0.) break;
            for(double d=2.;d<=reach;)
            {
                const double step=Limit(.044*d,2.8,36.);
                const auto point=origin+dir*d;
                const double bed=land(point,d);
                const double surface=water(point,bed);
                if(surface>bed-.032 && surface<height)
                {
                    // Integrate the projected height of this wet interval.
                    // A run of adjacent intervals must not count twice.
                    const double bottom=std::max(horizon,(surface-height)/((d-step*.5)*c));
                    const double top=std::min(high,(surface-height)/((d+step*.5)*c));
                    if(top>bottom)
                    {
                        amount+=screen(top)-screen(bottom);
                        visible.nearest=std::min(visible.nearest,d);
                        horizon=top;
                    }
                }
                horizon=std::max(horizon,(bed-height-.16)/(d*c));
                if(horizon>=high || (horizontal && horizon>=0.)) break;
                d+=step;
            }
            visible.tallest=std::max(visible.tallest,amount);
            visible.area+=amount/(2*half+1.);
        }
        return visible;
    }
    Footprint Project(Water body,Point bend) const
    {
        auto ground=[&](Point p,double d) {
            const double z=Ground(p);
            if(d>76.) return z;
            const auto road=Nearest(p);
            if(!road.segment || road.distance>road.halfWidth-.25) return z;
            // Only include a deck seen from above. A car under a bridge
            // can still see the opposite bank beneath the girders.
            const double deck=Surface(p,road.main());
            return deck<height ? std::max(z,deck) : z;
        };
        if(body==Water::Sea)
            return Measure(3200.,ground,[](Point,double){ return SeaLevel; },true);
        if(body==Water::Reservoir)
            return Measure(775.+LakeRadius*2.+154.,ground,[](Point p,double z) {
                return z<LakeLevel+.21 && LakeDistance(p)<LakeRadius+130. ? LakeLevel : z-1.;
            },true);
        const auto slope=RiverGradient(bend);
        const double originLevel=RiverLevel(bend);
        return Measure(881.,ground,[&](Point p,double z) {
            if(RiverDistance(p)>173.) return z-1.;
            const double f=RiverLevel(p);
            // Same tangent and 4.23 m plane fade as M_Water.
            const double deviation=std::abs(f-originLevel-slope.dot(p-bend));
            return f>SeaLevel && deviation<4.23*std::sqrt(1.+slope.dot(slope)) ? f : z-1.;
        },false);
    }
};
}
