// Audit the assembled deck rather than one ideal, unbanked straight.
// Units are metres in both the layout and the source Blender geometry.
#include "../Source/RivWay/BridgeKit.h"
#include "../Source/RivWay/OuterSlope.h"
#include "../Source/RivWay/Pavement.h"
#include <cstdio>
#include <cassert>

namespace
{
using namespace RivWay;
using namespace RivWay::Structures;
using enum Prefab;
using Group=std::vector<Placement>;
using Parts=std::array<Group,int(Prefab::Count)>;

const Placement& Match(const Group& group,Point p)
{
    const auto* best=&group.at(0);
    for(const auto& part:group)
        if((part.position-p).length()<(best->position-p).length()) best=&part;
    assert((best->position-p).length()<.0001);
    return *best;
}
void Crossings(const Parts& parts)
{
    const auto& dampers=parts[int(StayDamper)];
    const auto& towers=parts[int(LunaPylon)];
    assert(towers.size()==2 && dampers.size()==96);
    double worst=0.;
    for(const auto& tower:towers) for(double s:{-1.,1.}) for(double k:{-1.,1.})
        for(const auto& stay:Fan)
        {
            const auto base=At(tower,k*stay.x,s*stay.y,stay.z);
            const auto high=At(tower,k*stay.headX,s*stay.headY,stay.headZ);
            const auto& part=Match(dampers,base.p);
            assert(part.sx==1. && part.sy==1. && part.sz==1.);
            assert((part.anchor-tower.position).length()<.0001 && part.base==tower.height);
            for(int i=0;i<=32;++i)
            {
                const auto end=At(part,i*.121,0,0);
                const double t=(end.p-base.p).length()/(high.p-base.p).length();
                const auto centre=base.p+(high.p-base.p)*t;
                const double z=base.z+t*(high.z-base.z)-stay.sag*t*(1.-t);
                const double delta=std::hypot((end.p-centre).length(),end.z-z);
                worst=std::max(delta,worst);
                assert(delta<.003);
                const auto axis=Nearest(end.p);
                assert(axis.segment->kind==RoadKind::LakeBridge && axis.distance>axis.halfWidth+.70);
            }
        }
    const auto& arch=parts[int(SkyArch)];
    assert(arch.size()==1);
    for(double x:{-Arch.support,Arch.support}) for(double y:{-Arch.centre,Arch.centre})
    {
        const auto seat=At(arch.front(),x,y,0.);
        const auto& support=Match(parts[int(PierCap)],seat.p);
        assert(std::abs(support.height-seat.z)<.00001 && seat.z-Surface(seat.p,false)>34.);
        assert(Arch.rib-SharedDeckHalf>2.);
    }
    std::printf("Landmarks %zu inclined stays, worst sheath offset %.5fm, 4 arch seats\n",dampers.size(),worst);
}
void Measure(const Parts& parts)
{
    const auto& decks=parts[int(Girder)];
    const auto& caps=parts[int(PierCap)];
    const auto& feet=parts[int(PierFoot)];
    const auto& heads=parts[int(PierHead)];
    const auto& legs=parts[int(PierLegs)];
    assert(decks.size()>1000 && caps.size()>=150);
    assert(caps.size()*2==feet.size() && heads.size()==feet.size());
    int lifts=0,pads=0,high=0;
    double offset=0.,narrowest=1.e8,minCover=1.e8,bearingGap=0.;
    for(const auto& cap:caps)
    {
        const auto& deck=Match(decks,cap.position);
        for(double x:{-.704,.0,.704})
        for(double y:{-6.227,-2.367,2.367,6.227})
        {
            // The same surface plane runs under all four sliding shoes.
            // The lip of the upper plate enters the flange by 23.5 mm.
            const auto a=At(deck,x/deck.sx,y,-3.205);
            const auto b=At(cap,x,y,-3.205);
            const double gap=std::hypot((a.p-b.p).length(),a.z-b.z);
            bearingGap=std::max(bearingGap,gap);
            assert(gap<1.e-6);
            ++pads;
        }
        for(double side:{-1.,1.})
        {
            const auto pin=At(cap,0,side*SeatY,SeatZ);
            offset=std::max(offset,std::abs(pin.z-(cap.height+SeatZ)));
            const auto& head=Match(heads,pin.p);
            const auto& foot=Match(feet,pin.p);
            assert(std::abs(head.height-pin.z)<.0001 && head.grade.length()<.0001);
            const double soil=Ground(pin.p)-foot.height;
            minCover=std::min(minCover,soil);
            assert(soil>1.2);
            for(const auto& other:feet) if(&foot!=&other)
                narrowest=std::min(narrowest,(foot.position-other.position).length());
            std::vector<std::pair<double,double>> levels;
            for(const auto& lift:legs) if((lift.position-pin.p).length()<.0001)
            {
                assert(lift.sx==1. && lift.sy==1. && lift.grade.length()==0.);
                assert(lift.sz>=.733 && lift.sz<=1.501);
                assert(std::abs(lift.height-lift.base)<85.);
                levels.emplace_back(lift.height,lift.height-lift.sz*Lift);
                ++lifts;
            }
            std::sort(levels.rbegin(),levels.rend());
            assert(!levels.empty());
            double z=head.height;
            for(const auto& [top,toe]:levels)
            {
                assert(std::abs(top-z)<.00001);
                z=toe;
            }
            assert(std::abs(z-foot.height)<.0001);
            high+=(head.height-foot.height)>45.;
        }
    }
    std::printf("Caps %zu lifts %d socket change %.3fm bearing error %.7fm narrowest feet %.3fm cover %.3fm\n",
                caps.size(),lifts,offset,bearingGap,narrowest,minCover);
    assert(size_t(lifts)==legs.size() && high>=12 && narrowest>4.5 && offset>.97);
    assert(pads==int(caps.size()*12));
    int lake=0,river=0;
    for(const auto& band:parts[int(TideMark)])
    {
        if(std::abs(band.height-LakeLevel)<.01) ++lake;
        else { assert(std::abs(band.height-Surface(band.position,false)+14)<.0001); ++river; }
        assert(band.height>Ground(band.position));
        Match(heads,band.position);
    }
    assert(lake>=20 && river>=2);
    int closures=0,west=0,roadPoints=0,errors=0;
    const auto& surface=Pavement::Mesh();
    for(const auto& approach:Roads())
        for(int side:{-1,1}) for(bool end:{false,true})
        {
            int panels=0;
            OuterSlope::EndCap(approach,side,end,[&](auto a,auto b,auto c,auto d,Point n) {
                assert(std::isfinite(a.z+b.z+c.z+d.z));
                assert(std::abs(n.length()-1.)<1.e-7);
                assert((c.p-b.p).dot(n)>.1 && (d.p-a.p).dot(n)>.1);
                if(panels%2)
                    assert(c.z<Ground(c.p)-3. && d.z<Ground(d.p)-3.);
                // A closure can run below an adjoining branch. Trace
                // its actual two triangles, not a bilinear approximation.
                auto under=[&](auto v,auto w) {
                    for(int i=0;i<=48;++i)
                    for(int j=0;j<=48-i;++j)
                    {
                        const auto p=a.p+(v.p-a.p)*(i/48.)+(w.p-a.p)*(j/48.);
                        const double z=a.z+((v.z-a.z)*i+(w.z-a.z)*j)/48.;
                        const auto floor=surface.Find(p,approach.main());
                        if(!floor) continue;
                        ++roadPoints;
                        if(z-floor.height>.058 && ++errors<=7)
                            std::printf("High fill %.3f at %.2f %.2f route %d\n",
                                        z-floor.height,p.x,p.y,approach.route);
                    }
                };
                under(b,c);
                under(c,d);
                ++panels;
            });
            if(panels)
            {
                assert(panels==8);
                west+=((end ? approach.b : approach.a)-MapPosition(334,191)).length()<.01;
                ++closures;
            }
        }
    std::printf("Approach road samples %d excess %d\n",roadPoints,errors);
    assert(west==2 && closures>=180 && roadPoints>40000 && errors==0);
    std::printf("Backfill %d closed approach sections\n",closures);
    int shared=0,count=0;
    for(const auto& road:Roads()) if(road.bridge())
    {
        const auto mid=(road.a+road.b)*.5;
        const auto& deck=Match(decks,mid);
        assert(std::abs(deck.sy*RoadHalf-(road.startWidth+road.endWidth)*.5)<.0001);
        for(double sign:{-1.,1.})
        {
            const auto end=At(deck,6*sign,0,0);
            assert((end.p-(sign>0 ? road.b : road.a)).length()<.0001);
            assert(std::abs(end.z-Surface(end.p,road.main()))<.0001);
        }
        if(road.sharedDeck() && mid.y>CityHub.y)
        {
            const auto& fill=Match(parts[int(MedianGirder)],Point{mid.x,CityHub.y});
            assert(std::abs(fill.sy*RoadHalf+DeckHalf-DeckOffset)<1.e-5);
            ++shared;
        }
        ++count;
    }
    assert(size_t(count)==decks.size() && size_t(shared)==parts[int(MedianGirder)].size());
    for(const auto& piece:parts[int(DeckEdge)]) assert(piece.sy==1 && piece.sz==1);
    assert(parts[int(SoilWall)].size()>50 && parts[int(Abutment)].size()>=10);
    std::printf("Structures PASS: %d decks, %d splice bays, %d pad checks, %d tall posts, water marks %d + %d\n",
                count,shared,pads,high,lake,river);
}
}

int main()
{
    std::setvbuf(stdout,nullptr,_IONBF,0);
    Parts parts;
    Structures::Build([&](const Placement& p){ parts[int(p.model)].push_back(p); });
    Crossings(parts);
    Measure(parts);
}
