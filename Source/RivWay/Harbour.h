#pragma once
#include "Waterline.h"

// Fixed landing places and vessels. Coordinates are in metres. The wet
// side of a dock is +X and the mooring sockets are on its two flanks.
namespace RivWay::Harbour
{
using enum Prefab;
inline bool Floats(Prefab model) { return model>=ChannelBuoy && model<=Freighter; }

struct Circle
{
    Point p;
    double r;
};
struct Moorings
{
    std::vector<Placement> models;
    std::vector<Circle> reservations;

    struct Pier { Point shore,into; };
    std::vector<Pier> piers;

    bool ClearOfPiers(Point p,double radius) const
    {
        for(const auto& pier:piers)
        {
            const auto d=p-pier.shore;
            if(d.dot(d)>(radius+36.)*(radius+36.)) continue;
            const double across=d.dot(pier.into.normal());
            const double x=d.dot(pier.into);
            auto nearDeck=[&](double start,double end,double left,double right) {
                const double dx=x-Limit(x,start,end),dy=across-Limit(across,left,right);
                return dx*dx+dy*dy<radius*radius;
            };
            if(nearDeck(-4.8,6.,-2.8,2.8) || nearDeck(4.,28.,-8.5,5.9)) return false;
        }
        return true;
    }

    bool Free(Point p,double r) const
    {
        if(!Shore::Available(p,r+3.)) return false;
        for(const auto& spot:reservations)
        {
            const auto d=p-spot.p;
            if(d.dot(d)<(r+spot.r)*(r+spot.r)) return false;
        }
        return true;
    }

    static bool Depth(Point p,double level,double size,double draft)
    {
        if(level-Ground(p)<draft) return false;
        for(int i=0;i<8;++i)
        {
            const double a=i*.25*Pi;
            const auto q=p+Point{std::cos(a),std::sin(a)}*size;
            if(level-Ground(q)<draft || (level==LakeLevel && LakeDistance(q)>LakeRadius+77.)) return false;
        }
        return true;
    }

    bool Dock(Point p,Point into,double level,int variant)
    {
        if(!Free(p+into*13.,31.4) || Ground(p-into*3.85)>level+1.59 ||
           Ground(p-into*3.85)<level+.221 || Ground(p+into*18.)<level-17.) return false;
        const auto right=into.normal();
        for(int s:{-1,1}) for(double x:{-3.8,1.,9.,15.,24.})
        {
            const auto q=p+into*x+right*(s*2.32);
            if(Ground(q)>level+(x<0 ? 1.81 : .43)) return false;
        }
        const auto skiff=p+into*12.37+right*3.641;
        if(!Depth(skiff,level,2.36,.61)) return false;
        // An open timber shed sits on some outer decks. The boats, shed,
        // ropes and pier share the same clearing anchor in the editor.
        const double angle=into.heading();
        auto fixture=[&](Prefab model,Point q,double z,double yaw) {
            models.push_back({model,q,z,yaw,{},1.,1.,1.,p,level});
        };
        piers.push_back({p,into});
        fixture(FishingPier,p,level,angle);
        if(variant%3!=1) fixture(NetShed,p+into*15.88,level+1.371,angle);
        fixture(Skiff,skiff,level,angle);
        const auto boat=p+into*18.22-right*5.524;
        if(Depth(boat,level,8.9,1.543))
            fixture(variant%2 ? Trawler : Sloop,boat,level,angle+Pi);
        reservations.push_back({p+into*13.,31.4});
        return true;
    }

    void Place(Prefab model,Point p,double level,double angle,double r,double scale=1.)
    {
        models.push_back({model,p,level,angle,{},scale,scale,scale});
        reservations.push_back({p,r});
    }
    Moorings()
    {
        int variant=0;
        // Inspect the true bank on both shores of the reservoir and reserve
        // a clear approach to the cable-stayed crossing for each boat.
        for(int j=0;j<9;++j)
        {
            for(int k=0;k<41;++k)
            {
                const double a=j*(2*Pi/9.)+(k%2 ? 1 : -1)*.0073*(k+1);
                const Point normal{std::cos(a),std::sin(a)/LakeAspect};
                Point p;
                if(!Shore::Edge(Shore::Water::Reservoir,Lake+normal*(LakeRadius-151),
                                Lake+normal*(LakeRadius+141),p)) continue;
                if(Dock(p,normal*(-1./normal.length()),LakeLevel,variant)) { ++variant; break; }
            }
        }
        for(int j=0;j<19;++j)
        {
            Scatter r(166,j);
            const auto pos=Lake+Point{r.between(-883,873),r.between(-581,588)};
            const double angle=r.between(-.832,1.43);
            const auto model=j%4 ? Sloop : Trawler;
            if(Free(pos,37.) && Depth(pos,LakeLevel,11.,3.2))
                Place(model,pos,LakeLevel,angle,37.);
        }
        for(double x:{-610.,-477.,-271.,-41.,149.,513.,636.})
            for(double y:{-332.,301.})
            {
                const auto p=Lake+Point{x,y};
                if(Free(p,11.) && Depth(p,LakeLevel,2.,1.5)) Place(ChannelBuoy,p,LakeLevel,0.,11.);
            }
        // Low-lying stretches can accept a pier. March until the first
        // crossing instead of assuming the coast follows the outer road.
        double last=-1800.;
        double distance=0.;
        for(const auto& s:Roads())
        {
            if(s.route) break;
            distance+=s.length;
            if(distance-last<864.) continue;
            const auto mid=(s.a+s.b)*.5;
            if(Elevation(mid)>158.) continue;
            const auto into=s.dir.normal();
            for(int j=1;j<=16;++j)
            {
                const auto wet=mid+into*(27.*j);
                if(Ground(wet)>SeaLevel) continue;
                Point p;
                if(Shore::Edge(Shore::Water::Sea,wet,wet-into*27.,p) &&
                   Dock(p,into,SeaLevel,variant))
                {
                    ++variant;
                    last=distance;
                }
                break;
            }
        }
        // A chain of sea stacks between the coves. Never cross a bay and
        // reappear on a road: the whole footprint is checked independently.
        double nextRock=46.,nextMark=340.,nextShip=818.,nextSail=239.;
        int cliff=0,beacon=0;
        distance=0.;
        for(const auto& s:Roads())
        {
            if(s.route) break;
            distance+=s.length;
            const auto n=s.dir.normal();
            const auto middle=(s.a+s.b)*.5;
            Scatter r(5282u,unsigned(&s-Roads().data()));
            if(distance>=nextRock)
            {
                const bool dark=Relief::Noise(middle*(1./604))>-.16;
                nextRock=distance+(dark ? r.between(84.,192.) : r.between(293.,674.));
                const auto model=cliff%13==0 ? SeaArch : dark && cliff%3 ? SeaStack : Skerry;
                const double scale=model==Skerry ? r.between(.69,1.22) : r.between(.946,1.627);
                const double radius=scale*(model==SeaStack ? 29. : 37.);
                for(int j=0;j<11;++j)
                {
                    const auto p=middle+n*(116.+37.*j);
                    if(!Free(p,radius) || Ground(p)>SeaLevel-1.413) continue;
                    Place(model,p,SeaLevel,s.dir.heading()+r.between(-.798,.792),radius,scale);
                    ++cliff;
                    break;
                }
            }
            if(distance>=nextMark)
            {
                nextMark=distance+r.between(536.,1221.);
                const bool tower=(beacon++%3==0);
                for(int j=0;j<14;++j)
                {
                    const auto p=middle+n*(141.+31.*j);
                    if(!Free(p,18.) || !Depth(p,SeaLevel,6.,tower ? .569 : 1.71)) continue;
                    Place(tower ? Daymark : ChannelBuoy,p,SeaLevel,s.dir.heading()+Pi,18.);
                    break;
                }
            }
            if(distance>=nextSail)
            {
                const auto p=middle+n*r.between(310.,653.);
                if(Free(p,78.) && Depth(p,SeaLevel,11.,3.))
                {
                    Place(r.noise()>.44 ? Trawler : Sloop,p,SeaLevel,
                          s.dir.heading()+r.between(-.93,.93),78.);
                    nextSail=distance+r.between(412.,836.);
                }
                else nextSail=distance+113.;
            }
            if(distance<nextShip) continue;
            const auto p=middle+n*r.between(693.,1540.);
            if(Free(p,149.) && Depth(p,SeaLevel,57.,8.7))
            {
                Place(Freighter,p,SeaLevel,s.dir.heading()+r.between(-.364,.476),149.);
                nextShip=distance+r.between(2822.,5473.);
            }
        }
    }
};
inline const Moorings& FleetAtAnchor()
{
    static const Moorings map;
    return map;
}
}
