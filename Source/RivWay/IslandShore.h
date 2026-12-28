#pragma once
#include "Harbour.h"

namespace RivWay::Shore
{
// The pier, boats and mooring ropes are already in place when we dress
// the beach. Protect the whole landing, including the dry end of the ramp.
inline bool Unoccupied(Point p,double size)
{
    return Available(p,size) && Harbour::FleetAtAnchor().ClearOfPiers(p,size);
}

template<class Emit> void Beach(Water body,Point water,Point land,unsigned id,
                                const LayoutSettings& layout,Emit& emit)
{
    using enum Prefab;
    Point strand;
    if(!Edge(body,water,land,strand) || !Unoccupied(strand,8)) return;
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
        if(Unoccupied(p,w*14))
            emit(Placement{coast ? BasaltCut : SlateCut,p,soil.height-1.72*z,bearing+r.between(-.21,.21),
                 {},w,w,z});
    }
    const int pebbles=coast ? 5 : 3;
    for(int j=0;j<pebbles;++j)
    {
        const double scale=(coast ? 2.27 : .773)*r.between(.183,1.873);
        const Point p=strand+along*r.between(-6,6)+inland*r.between(-5.6,5.2);
        const double h=Ground(p);
        if(h+scale*1.16<Level(body,p) || !Unoccupied(p,scale*2.7) || r.noise()>weight+.714) continue;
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
        if(!Unoccupied(p,2.4) || rise<-.19 || patch.grade.length()>.71) continue;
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
        // Follow each outward ray to the nearest bay. On a concave
        // coastline a very long ray may already be on the next headland.
        Point dry=p;
        for(int j=1;j<=15;++j)
        {
            const Point wet=p+road.dir.normal()*(j*28.);
            if(Ground(wet)<SeaLevel)
            {
                Beach(Water::Sea,wet,dry,sample,layout,emit);
                break;
            }
            dry=wet;
        }
    }
}
}
