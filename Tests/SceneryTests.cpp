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
    int total=0;
    double smallest=1e8;
    AssembleIsland({},[&](const Placement& p)
    {
        assert(p.model<Prefab::Count && p.sx>0 && p.sy>0 && p.sz>0);
        assert(std::isfinite(p.position.x+p.position.y+p.height+p.heading+p.grade.x+p.grade.y));
        ++counts[int(p.model)];
        ++total;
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
    });
    assert(counts[int(Prefab::Workshop)]==GarageCount && counts[int(Prefab::Precinct)]==GarageCount);
    assert(counts[int(Prefab::Fuel)]==StationCount && smallest>390);
    std::printf("Scenery PASS: %d placements, %d models, %zu service plots, spacing %.1f m\n",
                total,int(Prefab::Count),SiteSockets().size(),smallest);
}
