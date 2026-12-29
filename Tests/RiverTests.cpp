#include "../Source/RivWay/WaterSight.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;

namespace
{
// Reconstruct the actual planar surface drawn by IslandMesh::Wet. A
// continuous analytic water profile alone does not rule out exposed
// triangles on a bend or at a level-of-detail boundary.
double WaterTriangle(Point p)
{
    const Relief::Cell cell(int(std::floor(p.x/Grid)),int(std::floor(p.y/Grid)));
    const auto face=cell.Shape().Locate((p-cell.Origin())*(1./Relief::DetailSurvey::Step));
    const auto a=cell.Position(face.a),b=cell.Position(face.b),c=cell.Position(face.c);
    assert(RiverDistance((a+b+c)*(1./3))<162.);
    const Point relative=p-a,u=b-a,v=c-a;
    const auto normal=v.normal();
    const double k=1./u.dot(normal);
    const double x=relative.dot(normal)*k,y=u.dot(relative.normal())*k;
    return RiverLevel(a)*(1.-x-y)+RiverLevel(b)*x+RiverLevel(c)*y;
}
}

int main()
{
    // Seeing water through a gap matters just as much as preventing a
    // capture of a lake on the other side of a mountain.
    const Shore::Sight eye{{0.,0.},{1.,0.},4.,.65};
    const auto tide=[](Point,double){return 0.;};
    const auto plain=[](Point p,double) { return p.x<104. ? 1. : -1.; };
    const auto ridge=[&](Point p,double d) { return p.x>32. && p.x<78. ? 13. : plain(p,d); };
    const auto inlet=[&](Point p,double d) { return p.y>.279*p.x ? plain(p,d) : ridge(p,d); };
    assert(eye.Measure(1600.,plain,tide,true).Strength());
    assert(!eye.Measure(1600.,ridge,tide,true).Strength());
    assert(eye.Measure(1600.,inlet,tide,true).Strength());
    auto rear=eye;
    rear.forward={-1.,0.};
    assert(!rear.Measure(1600.,plain,tide,true).Strength());
    const Shore::Sight high{{0.,0.},{1.,0.},56.,.72};
    assert(high.Measure(1600.,ridge,tide,true).Strength());
    const auto sea=[](Point,double){return -12.;};
    const auto miles=[](Point p,double){return p.x<2245. ? 1. : -1.;};
    const auto deck=[](Point,double d){return d<44. ? 3.93 : -1.;};
    const auto nearby=eye.Measure(3200.,sea,tide,true);
    assert(nearby.Strength()==1. && nearby.area>.35 && nearby.tallest>.4);
    assert(!eye.Measure(3200.,miles,tide,true).Strength());
    // Terrain hides all but a sliver over a roadside parapet. The far
    // horizon uses the water shader, while a broad panorama keeps the
    // reflection at the same distance. Check the entire blend for steps.
    const Shore::Footprint margin{.083,.363,232.},panorama{.37,.413,232.};
    assert(margin.Strength()==0. && panorama.Strength()==1.);
    double previousWeight=1.;
    for(int d=0;d<1200;++d)
    {
        const Shore::Footprint water{.085,.3,double(d)};
        const double k=water.Strength();
        assert(k<=previousWeight && k>=0. && previousWeight-k<.02);
        previousWeight=k;
    }
    assert(previousWeight==0.);
    auto above=eye;
    above.pitch=.724;
    assert(!above.Measure(3200.,sea,tide,true).Strength());
    assert(eye.Measure(3200.,deck,tide,true).area<nearby.area*.025);
    auto down=eye;
    down.pitch=-.37;
    assert(down.Measure(1000.,sea,tide,true).area>nearby.area);
    std::puts("Planar visibility PASS: open shore, ridge, inlet, reverse, pitch, hidden deck and distant sliver");
    double last=1.e6,minDepth=10000.,worst=0.,spill=0.;
    int count=0,outer=0,open=0,wet=0;
    int banks=0,gentle=0,abrupt=0,split=0;
    double length=0.;
    for(unsigned j=1;j<std::size(River);++j)
    {
        const auto a=MapPosition(River[j-1].x,River[j-1].y);
        const auto b=MapPosition(River[j].x,River[j].y);
        const double span=(b-a).length();
        length+=span;
        const Point forward=(b-a)*(1./span);
        // Test the same inlet search used for gravel and reeds. A wide
        // meander can have two wet stretches within a single cross-section.
        for(double s=8.;s<span;s+=8.) for(double side:{-1.,1.})
        {
            const Point start=a+forward*s,normal=forward.normal()*side;
            const Point end=start+normal*172.;
            Point edge;
            if(!Shore::Strand(Shore::Water::Stream,start,end,edge)) continue;
            assert(std::abs(Ground(edge)-RiverLevel(edge))<.02);
            if(Ground(end)<RiverLevel(end)) ++split;
            const auto h=[&](double d){ return Ground(edge+normal*d); };
            const double grade=std::abs(h(3.)-h(-3.))/6.;
            const double bend=std::abs(h(6.)+h(-6.)-2.*h(0.))/6.;
            ++banks;
            gentle+=grade<.44;
            abrupt+=bend>.14;
        }
        for(double s=0.;s<span;s+=2.)
        {
            const auto p=a+forward*s;
            const double level=Shore::Level(Shore::Water::Stream,p);
            assert(level<=last+.00001 && level>=SeaLevel-.00001);
            last=level;
            worst=std::max(worst,RiverGradient(p).length());
            for(int offset:{-8,0,8})
            {
                const auto q=p+forward.normal()*offset;
                const double depth=WaterTriangle(q)-Ground(q);
                minDepth=std::min(minDepth,depth);
                wet+=depth>0.;
            }
            for(int side:{-1,1})
            {
                const auto q=p+forward.normal()*(side*151.);
                if(RiverDistance(q)<150. || RiverLevel(q)<SeaLevel+.002) continue;
                ++outer;
                double gap=RiverLevel(q)-Ground(q);
                if(gap>0.) ++open;
                spill=std::max(spill,gap);
            }
            ++count;
        }
    }
    const auto mouth=River[std::size(River)-1];
    assert(std::abs(RiverLevel(MapPosition(mouth.x,mouth.y))-SeaLevel)<.001);
    double channel=1.e5;
    for(int along=0;along<=440;++along)
        for(int side:{-12,0,12})
        {
            const auto p=MapPosition(mouth.x,mouth.y)+Point{side+along*.09,double(along)};
            channel=std::min(channel,SeaLevel-Ground(p));
        }
    std::printf("Tidal outlet 441 sections, 24 m wide corridor, minimum depth %.2f m\n",channel);
    std::fflush(stdout);
    assert(channel>1.5);
    int roads=0,flooded=0;
    double clearance=1.e5;
    for(const auto& road:Roads())
    {
        if(RiverDistance(road.a)>200.) continue;
        for(int side:{-1,0,1})
        {
            auto point=side ? road.edge(side,false) : road.a;
            if(RiverDistance(point)>162. || Ground(point)>=RiverLevel(point)) continue;
            const double gap=Surface(point,road.main())-RiverLevel(point);
            ++roads;
            if(gap<.5) ++flooded;
            clearance=std::min(clearance,gap);
        }
    }
    std::printf("Flow %.1fm %d samples, %d wet, min depth %.3f, max grade %.3f\n",
                length,count,wet,minDepth,worst);
    std::printf("Checks %d banks %d open max %.2f, %d road contacts %d flooded min %.3fm\n",
                outer,open,spill,roads,flooded,clearance);
    std::fflush(stdout);
    assert(count>5500 && wet==count*3 && minDepth>.45);
    assert(worst<.35 && roads>5 && flooded==0);
    assert(outer>9000 && open==0 && spill==0.);
    std::printf("Bank shape %d sections, %d gravel slopes, %d abrupt changes, %d inside bends\n",
                banks,gentle,abrupt,split);
    assert(banks>2750 && gentle*5>banks*2 && abrupt*100<banks && split>0);
    std::puts("River PASS");
}
