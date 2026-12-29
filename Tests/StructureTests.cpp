// Audit the assembled deck rather than one ideal, unbanked straight.
// Units are metres in both the layout and the source Blender geometry.
#include "../Source/RivWay/TunnelGeometry.h"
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
void Tunnels(const Parts& parts)
{
    using namespace Bores;
    const auto& roads=Roads();
    const auto& pavement=Pavement::Mesh();
    assert(!parts[int(TunnelFan)].empty());
    int motors=0,plates=0,seams=0,over=0,mistakes=0,checks=0;
    double least=1.e10;
    for(const auto& fan:parts[int(TunnelFan)]) for(double y:{-1.72,1.72})
    {
        const auto home=At(fan,0.,y,7.853);
        const auto& motor=Match(parts[int(TunnelRotor)],home.p);
        for(double f:{-1.91,1.91}) for(int i=0;i<45;++i)
        {
            const double a=2*Pi*i/45;
            const auto tip=At(motor,f,.527*std::sin(a),.527*std::cos(a));
            const auto hub=At(fan,f,y,7.853);
            assert(std::abs(std::hypot((hub.p-tip.p).length(),hub.z-tip.z)-.527)<1.e-6);
        }
        ++motors;
    }
    assert(size_t(motors)==parts[int(TunnelRotor)].size());
    for(size_t i=0;i<roads.size();++i)
    {
        const auto& s=roads[i];
        const int bore=s.tunnel();
        if(!bore) continue;
        const bool first=i==0 || roads[i-1].tunnel()!=bore;
        const bool last=i+1==roads.size() || roads[i+1].tunnel()!=bore;
        for(bool end:{false,true}) if(end ? last : first)
        {
            const auto shell=GateFrame(s,end);
            const auto mount=At(shell,-2.029,0.,13.148);
            const auto& panel=Match(parts[int(TunnelPlate1)+bore-1],mount.p);
            assert(std::abs(panel.height-mount.z)<.00001);
            assert(panel.sx==1. && panel.sy==1. && panel.sz==1.);
            // Check conservative outer bounds of the chipped formation
            // at both flared wing walls and over the inspection railing.
            const auto axis=At(shell,1,0,0),across=At(shell,0,1,0),up=At(shell,0,0,1);
            const double width=shell.model==TunnelGateWide ? 12.9 : 8.9;
            int ledges=0;
            PortalCliffs(shell,bore,end,[&](const Placement& rock)
            {
                for(double x:{-10.84,10.84}) for(double y:{.0,12.75})
                for(double h:{-6.16,14.})
                {
                    const auto q=At(rock,x,y,h);
                    auto distance=[&](Socket basis) {
                        return (q.p-shell.position).dot(basis.p-shell.position)+
                               (q.z-shell.height)*(basis.z-shell.height);
                    };
                    const double u=distance(axis),v=std::abs(distance(across))/(shell.sy*shell.sy);
                    if(v<width+5.) assert(distance(up)>=10.53);
                    if(distance(up)>16.31 || u>.04) continue;
                    assert(v>width+6. && u+1.14*(v-width-5.16)>-.18);
                }
                ++ledges;
            });
            assert(ledges==5);
            ++plates;
        }
        auto panel=[&](Socket a,Socket b,Socket c,Socket d)
        {
            auto triangle=[&](Socket v,Socket w) {
                const int n=std::clamp(int(std::max((v.p-a.p).length(),(w.p-a.p).length())*1.4),4,42);
                for(int m=0;m<=n;++m) for(int j=0;j<=n-m;++j)
                {
                    const Point p=a.p+(v.p-a.p)*(m/double(n))+(w.p-a.p)*(j/double(n));
                    const double z=a.z+((v.z-a.z)*m+(w.z-a.z)*j)/n;
                    ++checks;
                    const auto hit=pavement.Find(p,s.main());
                    if(!hit || z<hit.height-.01) continue;
                    ++over;
                    least=std::min(least,z-hit.height);
                    if(z-hit.height<4.5 && ++mistakes<=9)
                        std::printf("Low lining at tunnel %d over %.3f %.3f dist %.3f height %.3f\n",
                                    bore,p.x,p.y,Nearest(p).distance,z-hit.height);
                }
            };
            triangle(b,c);
            triangle(c,d);
        };
        auto a=SurveyRing(s,false,first,0),b=SurveyRing(s,true,last,0);
        for(int j=1;j<=Slices;++j)
        {
            const auto v=SurveyRing(s,false,first,j),w=SurveyRing(s,true,last,j);
            panel(a.inner,b.inner,w.inner,v.inner);
            panel(a.outer,v.outer,w.outer,b.outer);
            for(int k=0;k<Steps;++k)
            {
                if(first) panel(a.face[k],v.face[k],v.face[k+1],a.face[k+1]);
                if(last) panel(w.face[k],b.face[k],b.face[k+1],w.face[k+1]);
            }
            if(!last)
            {
                const auto next=SurveyRing(roads[i+1],false,false,j);
                assert((w.inner.p-next.inner.p).length()<.00001 && std::abs(w.inner.z-next.inner.z)<.00001);
                assert((w.outer.p-next.outer.p).length()<.00001 && std::abs(w.outer.z-next.outer.z)<.00001);
                ++seams;
            }
            a=v; b=w;
        }
    }
    std::printf("Bores %d plates, %d motors, %d joins, %d probes, %d over road, min %.3fm, %d low\n",
                plates,motors,seams,checks,over,least,mistakes);
    assert(over>100000 && seams>6000 && plates==12 && mistakes==0);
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
        else { assert(std::abs(band.height-RiverLevel(band.position))<.0001); ++river; }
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
                assert(panels==2*(OuterSlope::Rows+1));
                west+=((end ? approach.b : approach.a)-MapPosition(334,191)).length()<.01;
                ++closures;
            }
        }
    std::printf("Approach road samples %d excess %d\n",roadPoints,errors);
    assert(west==2 && closures>=180 && roadPoints>40000 && errors==0);
    std::printf("Backfill %d closed approach sections\n",closures);
    int shared=0,count=0,tidal=0,upland=0;
    double furthest=0.,least=1.e6;
    for(const auto& road:Roads()) if(HasBridgeDeck(road))
    {
        const auto mid=(road.a+road.b)*.5;
        const auto& deck=Match(decks,mid);
        assert(std::abs(deck.sy*RoadHalf-(road.startWidth+road.endWidth)*.5)<.0001);
        if(!road.bridge())
        {
            // New bridgework under a local road must retain the original
            // traffic surface and barriers and have room for a pier.
            assert(!OuterSlope::Drawn(road) && !road.tunnel());
            assert(!ServiceAt(road) && !DrivewayAt(road) && road.kind==RoadKind::Local);
            double support=1.e6;
            for(const auto& cap:caps) support=std::min(support,(cap.position-mid).length());
            furthest=std::max(furthest,support);
            for(int k:{-1,1})
            {
                const auto& rim=EdgeOf(road,k);
                assert(!rim.Loose() && !rim.Natural() && !rim.Raised());
                const auto at=mid+road.dir.normal()*(k*5.5);
                auto lane=surface.Find(at,road.main());
                assert(lane && std::abs(lane.height-Surface(at,road.main()))<.25);
                least=std::min(least,lane.height+SeatZ-RiverLevel(at));
            }
            if(road.route==0) ++tidal;
            else ++upland;
        }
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
    std::printf("River crossings %d tidal + %d upland, max support distance %.2f m, lowest seat %.2f m above water\n",
                tidal,upland,furthest,least);
    assert(tidal>=16 && upland>=10 && furthest<41. && least>9.);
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
    Tunnels(parts);
    Measure(parts);
}
