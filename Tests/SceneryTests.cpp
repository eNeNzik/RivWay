#include "../Source/RivWay/Scenery.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <set>
#include <string_view>
using namespace RivWay;
int main()
{
    std::set<std::string_view> names;
    for(const auto& spec:Prefabs)
    {
        assert(names.insert(spec.name).second);
        assert(spec.range>0 && spec.group && spec.group[0]);
    }
    std::array<int,int(Prefab::Count)> counts{};
    std::vector<Placement> beacons;
    int borders=0,slopes=0,stacks=0,shoes=0;
    int total=0,wood=0,flower=0,herb=0,bush=0,outer=0;
    double smallest=1e8;
    double depthNeeded[3]={},buried[3]={};
    AssembleIsland({},[&](const Placement& p)
    {
        assert(p.model<Prefab::Count && p.sx>0 && p.sy>0 && p.sz>0);
        assert(std::isfinite(p.position.x+p.position.y+p.height+p.heading+p.grade.x+p.grade.y));
        ++counts[int(p.model)];
        ++total;
        if(p.model==Prefab::LightHouse || p.model==Prefab::Daymark) beacons.push_back(p);
        if(p.model==Prefab::BeaconLens)
        {
            assert(!beacons.empty());
            const auto& body=beacons.back();
            const bool large=body.model==Prefab::LightHouse;
            assert(!Harbour::Floats(p.model));
            assert((body.position-p.position).length()<1.e-6);
            assert((body.position-p.anchor).length()<1.e-6);
            assert(std::abs((p.height-body.height)/body.sz-(large ? 31.102 : 12.834))<.00001);
            assert(std::abs(p.sx/body.sx-(large ? 2.166 : 1.))<.00001);
        }
        if(p.model<=Prefab::Fuel)
        {
            assert(WithinSite(p.position));
            for(const auto& other:SiteSockets())
            {
                const double gap=(p.position-other.position).length();
                if(gap>0) smallest=std::min(smallest,gap);
            }
            const Point f{std::cos(p.heading),std::sin(p.heading)};
            const bool bay=p.model==Prefab::Fuel;
            const auto hit=Nearest(p.position);
            assert(!hit.segment->tunnel() && !hit.segment->bridge());
            const bool shed=p.model==Prefab::Workshop;
            const double half=bay ? 12.16 : shed ? 13.6 : 16.1;
            const double depth=bay ? 12.88 : shed ? 21.5 : 22.32;
            for(int a=-16;a<=16;++a)
            for(int b=0;b<=23;++b)
            {
                const auto pt=Structures::At(p,half*(a/16.),(bay ? 5.116 : 0.)+depth*(b/23.),0.);
                const double drop=pt.z-Ground(pt.p);
                depthNeeded[int(p.model)]=std::max(depthNeeded[int(p.model)],drop);
                buried[int(p.model)]=std::max(buried[int(p.model)],-drop);
            }
            const Foundations::Slab frame(p.model);
            const double headroom=frame.Height(p);
            int walls=0,beams=0;
            std::vector<Placement> posts;
            auto verifySubstructure=[&](const Placement& part) {
                assert((part.anchor-p.position).length()<.00001);
                assert(part.sx>0. && part.sy>0. && part.sz>0.);
                if(part.model==Prefab::CutStone)
                {
                    ++walls;
                    assert(part.height<=p.height+p.grade.dot(part.position-p.position)-.767);
                }
                if(part.model==Prefab::ServiceBeam)
                {
                    ++beams;
                    assert(part.sx<1.033 && part.sx>.399);
                }
                if(part.model==Prefab::ServicePile)
                {
                    assert(part.grade.length()<1.e-6 && part.sz<=1.);
                    posts.push_back(part);
                }
                if(part.model!=Prefab::BasePlate) return;
                ++shoes;
                assert(part.height<Ground(part.position));
                for(int i=-1;i<=1;++i) for(int j=-1;j<=1;++j)
                    assert(part.height-.743<Ground(part.position+Point{.976*i,.976*j}));
            };
            Foundations::Build(p,verifySubstructure);
            if(headroom>5.45)
            {
                ++slopes;
                assert(!walls && beams && !posts.empty());
                for(size_t i=0;i<posts.size();)
                {
                    const auto& top=posts[i];
                    double foot=top.height;
                    ++stacks;
                    const double slab=p.height+p.grade.dot(top.position-p.position);
                    assert(slab-foot>.967 && slab-foot<1.22);
                    while(i<posts.size() && (top.position-posts[i].position).length()<.001)
                    {
                        assert(std::abs(posts[i].height-foot)<.001);
                        foot-=4.*posts[i].sz;
                        ++i;
                    }
                    assert(foot<Ground(top.position)+.333);
                }
            }
            else
            {
                assert(!beams && posts.empty());
                if(headroom>1.33) assert(walls>0);
            }
            if(bay)
            {
                const auto* stop=ServiceAt(*hit.segment);
                assert(stop && (p.position-stop->Pump()).length()<.02);
                assert(std::abs(hit.distance-hit.halfWidth-6)<.05);
            }
            else
            {
                const auto* access=DrivewayAt(*hit.segment);
                assert(access && access->forward.dot(f)>.999);
                const auto street=p.position-f.normal()*hit.halfWidth;
                for(double x=-10;x<=10;x+=.5)
                {
                    const auto r=Nearest(access->origin+access->forward*x);
                    const auto shoulder=r.centre+r.dir.normal()*(access->side*r.halfWidth);
                    const auto edge=shoulder+f.normal()*access->Extra(access->Along(shoulder));
                    Point n;
                    const auto border=Nearest(edge);
                    assert(std::abs(Clearance(border,edge,n))<.29);
                    assert(std::abs(n.length()-1)<.01);
                }
                Car body;
                body.x=street.x; body.y=street.y;
                body.mainRoad=hit.main();
                const bool police=p.model==Prefab::Precinct;
                assert(NearbyGarage(body,42,police)>=0 && NearbyGarage(body,42,!police)<0);
                for(int x=-15;x<=15;x+=3)
                {
                    const Point door=p.position+f*x+f.normal()*5.5;
                    const auto road=Nearest(door);
                    assert(road.distance-road.halfWidth>3.6);
                }
            }
        }
        else if(p.model==Prefab::LunaPylon)
        {
            const auto axis=Nearest(p.position);
            assert(axis.segment->kind==RoadKind::LakeBridge && axis.distance<.01);
            assert(axis.halfWidth<=8.02);
            assert(std::abs(Surface(p.position,false)-p.height)<.01);
            assert(p.height-52.<Ground(p.position));
        }
        else if(p.model==Prefab::PierCap)
        {
            const auto road=Nearest(p.position);
            assert(HasBridgeDeck(*road.segment));
            assert(Structures::PierClear(*road.segment,p.position));
        }
        else if(p.model==Prefab::PierFoot)
        {
            assert(p.height<Ground(p.position));
            assert(p.sx==1. && p.sy==1. && p.sz==1.);
        }
        else if(p.model==Prefab::Girder || p.model==Prefab::TunnelRib || p.model==Prefab::TunnelWideRib)
        {
            const auto dir=Point{std::cos(p.heading),std::sin(p.heading)};
            const auto axis=Nearest(p.position);
            const bool tunnel=p.model!=Prefab::Girder;
            assert((tunnel && axis.segment->tunnel()) || (!tunnel && HasBridgeDeck(*axis.segment)) ||
                   Nearest(p.position,axis.segment->route).distance<.01);
            const auto d=dir*(6*p.sx/std::hypot(1.,p.grade.dot(dir)));
            for(double sign:{-1.,1.})
            {
                const Point end=p.position+d*sign;
                const double height=p.height+p.grade.dot(d)*sign;
                const double delta=std::min(std::abs(Surface(end,true)-height),std::abs(Surface(end,false)-height));
                assert(delta<.01);
            }
        }
        else if(p.model>=Prefab::Fir && p.model<=Prefab::Palm)
        {
            const auto road=Nearest(p.position);
            assert(road.distance>=road.halfWidth+6.19);
            const auto profile=Botany::Radius(p.model);
            const double reach=p.sx*profile.leaves;
            assert(profile.wood>0 && profile.leaves>=profile.wood);
            assert(p.sz*profile.height>4.4 && p.sz*profile.height<55.);
            assert(reach+.409<road.distance-road.halfWidth-MarginAt(road,p.position));
            assert(!WithinSite(p.position,6) && Botany::DryLand(p.position));
            assert(std::abs(p.height-Ground(p.position))<.36);
            assert(!TownPlan::Settlements().Occupied(p.position,5.9));
            ++wood;
        }
        else if(p.model>=Prefab::BentGrass && p.model<=Prefab::Fireweed)
        {
            const auto road=Nearest(p.position);
            assert(road.distance>road.halfWidth+MarginAt(road,p.position)+.37);
            if(WithinSite(p.position,1))
            {
                // Gardens are rooted on the sloping slab. No free-standing
                // wilderness plants or shrubs are allowed on service bays.
                bool fitted=false;
                for(const auto& site:SiteSockets())
                {
                    if(site.model!=Prefab::Workshop || (p.anchor-site.position).length()>1.e-6) continue;
                    const auto a=Structures::At(site,0,0,Gardens::Soil);
                    const auto u=Structures::At(site,1,0,Gardens::Soil);
                    const auto v=Structures::At(site,0,1,Gardens::Soil);
                    const Point d=p.position-a.p;
                    const double z=p.height-a.z;
                    assert(std::abs(site.grade.dot(d)-z)<1.e-6);
                    const double x=d.dot(u.p-a.p)+z*(u.z-a.z);
                    const double y=d.dot(v.p-a.p)+z*(v.z-a.z);
                    assert(Gardens::Room(x,y)+1.e-6>=Botany::CrownSpread(p.model)*p.sx);
                    fitted=true;
                }
                assert(fitted);
                ++borders;
                return;
            }
            if(p.model==Prefab::Poppy) assert(.443*p.sz<.45);
            if(p.model==Prefab::Clover) assert(.183*p.sz<.18);
            if(p.model==Prefab::Spirea) assert(2.90*p.sx<2.2 && 1.709*p.sz<1.83);
            if(p.model==Prefab::GoldOats) assert(1.335*p.sz<1.27);
            if(p.model==Prefab::Yucca) assert(1.81*p.sx<1.56);
            if(p.model<=Prefab::Fallow)
            {
                ++herb;
                outer+=road.distance>road.halfWidth+MarginAt(road,p.position)+3.5;
            }
            else if(p.model<=Prefab::Yucca) ++bush;
            else ++flower;
        }
    });
    assert(counts[int(Prefab::LunaPylon)]==2);
    assert(counts[int(Prefab::StayDamper)]==96 && counts[int(Prefab::SkyArch)]==1);
    assert(counts[int(Prefab::TunnelGate)]==6 && counts[int(Prefab::TunnelGateWide)]==6);
    for(int i=0;i<6;++i) assert(counts[int(Prefab::TunnelPlate1)+i]==2);
    assert(counts[int(Prefab::TunnelHelp)]>=36);
    assert(counts[int(Prefab::TunnelRotor)]==2*counts[int(Prefab::TunnelFan)]);
    assert(counts[int(Prefab::TunnelFan)]>=15);
    assert(2*counts[int(Prefab::PierCap)]==counts[int(Prefab::PierHead)]);
    assert(counts[int(Prefab::PierHead)]==counts[int(Prefab::PierFoot)]);
    assert(counts[int(Prefab::PierLegs)]>counts[int(Prefab::PierHead)]);
    int spans=0,ribs=0;
    for(const auto& road:Roads()) { spans+=HasBridgeDeck(road); ribs+=road.tunnel()!=0; }
    assert(counts[int(Prefab::Girder)]==spans && counts[int(Prefab::TunnelRib)]+counts[int(Prefab::TunnelWideRib)]==ribs);
    std::printf("Structures: %d spans, %d piers, %d tunnel sections, %d ventilation units\n",
                spans,counts[int(Prefab::PierCap)],ribs,counts[int(Prefab::TunnelFan)]);
    const auto& town=TownPlan::Settlements();
    assert(town.Lots().size()>500);
    for(const auto& p:town.Lots())
    {
        const double r=PlotSize(p.model);
        assert(r>0 && town.Occupied(p.position,0));
        const auto road=Nearest(p.position);
        assert(!WithinSite(p.position,r+6.2) && road.distance>road.halfWidth+r+6.);
        for(const auto& q:town.Lots())
            if(&p!=&q) assert((p.position-q.position).length()>=r+PlotSize(q.model)+2.599);
    }
    for(int i=int(Prefab::LakeCottage);i<=int(Prefab::Pallets);++i)
    {
        std::printf("%s %d ",Prefabs[i].name,counts[i]);
        if(!TownPlan::BridgeQuarter && (Prefab(i)==Prefab::GlassTower || Prefab(i)==Prefab::NorthSpire))
            assert(counts[i]==0);
        else assert(counts[i]>0);
    }
    for(const auto& p:town.Details())
    {
        assert(town.Occupied(p.position,.6) && town.Occupied(p.anchor,0));
        assert(std::abs(p.height-p.base)<12.);
        if(p.model==Prefab::Walkway || p.model==Prefab::YardLane)
        {
            const Point front{std::sin(p.heading),-std::cos(p.heading)};
            const Point end=p.position+front*(2.*p.sy/std::hypot(1.,p.grade.length()));
            const auto road=Nearest(end);
            assert(road.distance-road.halfWidth>=3.53);
        }
    }
    assert(counts[int(Prefab::BeaconLens)]==int(beacons.size()) && beacons.size()>3);
    assert(counts[int(Prefab::WindTower)]==counts[int(Prefab::WindBlade)]);
    std::printf("\nTowns: %zu building sites\n",town.Lots().size());
    for(int i=int(Prefab::Fir);i<=int(Prefab::MossPatch);++i)
    {
        if(!counts[i]) std::printf("Missing vegetation: %s\n",Prefabs[i].name);
        assert(counts[i]>0);
    }
    std::printf("Cover: %d trees, %d grass patches, %d bushes, %d flowers\n",wood,herb,bush,flower);
    assert(wood>95000 && herb>235000 && bush>28000 && flower>13000 && outer>39000);
    int wild=0;
    AssembleIsland({392,0},[&](const Placement& p) {
        wild+=p.model>=Prefab::Fir && p.model<=Prefab::Fireweed;
    });
    assert(!wild);
    assert(borders>3400);
    assert(slopes && stacks>=shoes && shoes>0);
    std::printf("Open platforms: %d, columns %d, buried footings %d\n",slopes,stacks,shoes);
    for(int k=0;k<3;++k)
        std::printf("Site foundations %s, required %.3f m, raised ground %.3f m\n",
            Prefabs[k].name,depthNeeded[k],buried[k]);
    assert(counts[int(Prefab::CommandGlass)]==GarageCount);
    std::printf("Garage borders: %d rooted clumps\n",borders);
    assert(counts[int(Prefab::Workshop)]==GarageCount && counts[int(Prefab::Precinct)]==GarageCount);
    assert(counts[int(Prefab::Fuel)]==StationCount && smallest>390);
    std::printf("Scenery PASS: %d placements, %d models, %zu service plots, spacing %.1f m\n",
                total,int(Prefab::Count),SiteSockets().size(),smallest);
}
