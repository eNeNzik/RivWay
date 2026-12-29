#include "../Source/RivWay/Scenery.h"
#include <array>
#include <cassert>
#include <cstdio>
using namespace RivWay;

int main()
{
    using enum Prefab;
    std::array<int,int(Prefab::Count)> count{};
    int failed=0,approach=0,mainRoute=0;
    const auto& parts=Street::Components();
    std::vector<Placement> poles;
    for(const auto& p:parts)
    {
        ++count[int(p.model)];
        const auto point=p.position;
        assert(std::isfinite(point.x+point.y+p.height+p.heading));
        assert(p.sx>0 && p.sy>0 && p.sz>0);
        if(p.model==LinePole) poles.push_back(p);
        if(p.model==WireRun || p.model==RoadStud) continue;
        const bool upper=p.height-Surface(point,false)>DeckRise(point)*.5;
        const auto lane=DrivingRoad(point,upper);
        if(p.model==BusShelter || p.model==ConeCluster || p.model==Hotline)
            assert(!Street::CanPlant(*lane.segment,point,.1));
        const bool raised=p.model==HighLamp || p.model==GantryEast || p.model==GantryWest;
        Point n;
        const auto gap=Clearance(lane,point,n);
        const bool mounted=p.model>=BoardFuel && p.model<=BoardPolice && HasBridgeDeck(*lane.segment);
        const bool clear=p.model==CrashDrum ? std::abs(gap+.24)<.04 && ServiceAt(*lane.segment) :
            mounted ? std::abs(gap)<.4 && std::abs(p.height-Surface(point,lane.main())-.43)<.1 :
            raised ? std::abs(gap)<.4 && std::abs(p.height-Surface(point,lane.main()))<.1 :
            gap<-.484 && !WithinSite(point);
        if(!clear)
        {
            if(failed<8) std::printf("Overlap %s (%.1f %.1f) gap %.2f route %d height %.2f\n",
                Prefabs[int(p.model)].name,point.x,point.y,gap,lane.segment->route,p.height);
            ++failed;
        }
        if(p.model>=BoardFuel && p.model<=BoardPolice)
        {
            ++approach;
            const auto sign=Point{std::cos(p.heading),std::sin(p.heading)};
            assert(sign.normal().dot(point-lane.centre)>lane.halfWidth-(mounted ? .41 : 0.));
            if(lane.main()) ++mainRoute;
        }
    }
    for(int i=int(SignStop);i<=int(GuideTown);++i)
        std::printf("%s=%d%c",Prefabs[i].name,count[i],(i-int(SignStop))%5==4 ? '\n' : ' ');
    std::printf("\n%d obstructions, %d signs at service stops (%d on main roads)\n",failed,approach,mainRoute);
    std::fflush(stdout);
    assert(!failed);
    for(int i=int(SignStop);i<=int(GuideTown);++i) assert(count[i]>0);
    assert(count[int(HighLamp)]>100 && count[int(StreetLamp)]>190);
    assert(count[int(GantryEast)]==1 && count[int(GantryWest)]==1);
    assert(count[int(BoardFuel)]==StationCount*2 && count[int(BoardPolice)]==GarageCount*2);
    assert(count[int(BoardDepot)]==GarageCount*2 && count[int(CautionTunnel)]==12);
    assert(count[int(CrashDrum)]==StationCount*2);
    assert(count[int(GuideLake)]>=2 && count[int(GuideCape)]>=2);
    assert(count[int(WireRun)]%3==0 && poles.size()>500);
    // Invert Unreal's rotation and scale of a wire instance. Both endpoints
    // must terminate on a pole insulator, including on a sloped section.
    std::vector<int> touched(poles.size());
    for(const auto& p:parts) if(p.model==WireRun)
    {
        const Point f{std::cos(p.heading),std::sin(p.heading)};
        const double slope=p.grade.dot(f);
        const double half=30.*p.sx/std::hypot(1.,slope);
        for(int side:{-1,1})
        {
            const auto q=p.position+f*(side*half);
            const double top=p.height+side*half*slope;
            bool found=false;
            for(size_t i=0;i<poles.size() && !found;++i)
            {
                const auto& k=poles[i];
                if(std::abs(top-k.height-10.4)>.001 || (q-k.position).length()>1.69) continue;
                for(int wire=-1;wire<=1;++wire)
                {
                    if((Street::PoleSocket(k,wire)-q).length()>.001) continue;
                    ++touched[i];
                    found=true;
                    break;
                }
            }
            assert(found);
        }
        for(double t:{.25,.5,.75})
        {
            const auto q=p.position+f*((2*t-1)*half);
            const double h=p.height+(2*t-1)*half*slope-4.8*t*(1-t)*p.sz;
            assert(h>Surface(q,Nearest(q).main())+5.5);
        }
    }
    for(int n:touched) assert(n==3 || n==6);
    std::printf("Street PASS: %zu fixtures, %zu poles, %d conductors anchored\n",
                parts.size(),poles.size(),count[int(WireRun)]);
}
