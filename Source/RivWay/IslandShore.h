#pragma once
#include "IslandTowns.h"

namespace RivWay::Shore
{
enum class Water { Sea, Reservoir, Stream };

inline double Level(Water body,Point p)
{
    if(body==Water::Sea) return SeaLevel;
    if(body==Water::Reservoir) return LakeLevel;
    return Surface(p,false)-14.;
}

// Locate the waterline on the actual, triangulated bed instead of assuming
// that either side follows a circle, spline or constant river width.
inline bool Edge(Water body,Point wet,Point dry,Point& edge)
{
    if(Ground(wet)>=Level(body,wet) || Ground(dry)<=Level(body,dry)) return false;
    for(int i=0;i<11;++i)
    {
        const Point q=(wet+dry)*.5;
        if(Ground(q)<Level(body,q)) wet=q;
        else dry=q;
    }
    edge=(wet+dry)*.5;
    return true;
}

inline bool Available(Point p,double size)
{
    const auto h=Nearest(p);
    return h.distance>h.halfWidth+size+5 && !WithinSite(p,size+3) &&
           !TownPlan::Settlements().Occupied(p,size+2);
}

template<class Emit> void Beach(Water body,Point water,Point land,unsigned id,
                                const LayoutSettings& layout,Emit& emit)
{
    using enum Prefab;
    Point strand;
    if(!Edge(body,water,land,strand) || !Available(strand,8)) return;
    Scatter r(layout.seed+612u,id);
    const bool coast=body==Water::Sea;
    const auto soil=SampleGround(strand);
    const double steep=soil.grade.length();
    const Point inland=(land-water)*(1./(land-water).length());
    const Point along=inland.normal();
    const double bearing=inland.heading()-.5*Pi;
    const double weight=Relief::Noise(strand*(1./143.));
    if(steep>.554 && weight+r.noise()>.31)
    {
        const double w=coast ? r.between(1.12,2.73) : r.between(.59,1.42);
        const double z=w*Limit(steep*.725,.43,1.38);
        // The local positive Y half of the ledge is buried in the bank.
        const Point p=strand-inland*(1.754*w);
        if(Available(p,w*14))
            emit(Placement{coast ? BasaltCut : SlateCut,p,soil.height-1.72*z,bearing+r.between(-.21,.21),
                 {},w,w,z});
    }
    const int pebbles=coast ? 5 : 3;
    for(int j=0;j<pebbles;++j)
    {
        const double scale=(coast ? 2.27 : .773)*r.between(.183,1.873);
        const Point p=strand+along*r.between(-6,6)+inland*r.between(-5.6,5.2);
        const double h=Ground(p);
        if(h+scale*1.16<Level(body,p) || !Available(p,scale*2.7) || r.noise()>weight+.714) continue;
        const auto model=coast ? (j%3 ? Basalt : Shale) : (j%2 ? Granite : MossStone);
        emit(Placement{model,p,h-.197*scale,r.noise()*Pi*2,{},scale*1.18,scale,scale*r.between(.69,1.43)});
    }
    if(steep>.764) return;
    const int tufts=int((weight+.764)*layout.density*12.);
    for(int j=-2;j<tufts;++j)
    {
        const Point p=strand+along*r.between(-4.8,4.8)+inland*r.between(-.66,6.4);
        const auto patch=SampleGround(p);
        const double rise=patch.height-Level(body,p);
        if(!Available(p,2.4) || rise<-.19 || patch.grade.length()>.71) continue;
        const double t=r.between(.81,1.63);
        const auto type=j<0 ? (r.noise()>.82 ? Driftwood : Shingle) :
            coast ? SeaGrass : rise<.49 ? Reed : (j%3 ? Sedge : DitchGrass);
        emit(Placement{type,p,patch.height-.016,r.noise()*2*Pi,patch.grade,t,t,t});
    }
}

template<class Emit> void ScatterBanks(const LayoutSettings& layout,Emit& emit)
{
    for(int i=0;i<442;++i)
    {
        const double angle=i*2*Pi/442;
        const Point d{std::cos(angle),std::sin(angle)/LakeAspect};
        Beach(Water::Reservoir,Lake+d*(LakeRadius-136),Lake+d*(LakeRadius+124),i,layout,emit);
    }
    unsigned sample=711;
    for(unsigned j=1;j<std::size(River);++j)
    {
        const auto a=MapPosition(River[j-1].x,River[j-1].y);
        const auto b=MapPosition(River[j].x,River[j].y);
        const double distance=(b-a).length();
        const auto axis=(b-a)*(1./distance);
        for(double x=8;x<distance;x+=21.)
            for(int side:{-1,1})
            {
                const Point p=a+axis*x;
                Beach(Water::Stream,p,p+axis.normal()*(172.*side),++sample,layout,emit);
            }
    }
    sample=5282;
    for(const auto& road:Roads())
    {
        if(road.route!=0) continue;
        if(++sample%2) continue;
        const Point p=(road.a+road.b)*.5;
        Beach(Water::Sea,p+road.dir.normal()*127,p,sample,layout,emit);
    }
}
}
