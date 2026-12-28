#include "../Source/RivWay/Scenery.h"
#include <cstdio>
#include <cassert>
#include <array>
using namespace RivWay;

int main()
{
    using enum Prefab;
    const auto& pieces=Wayside::Layout().parts;
    std::array<int,int(Count)> numbers{};
    std::vector<Placement> pylons;
    double minGap=1e5,minOverhead=1e5;
    int terminals=0,clipped=0,missed=0,orphan=0;
    for(const auto& p:pieces) if(p.model==Pylon) pylons.push_back(p);
    std::vector<int> ends(pylons.size());
    for(const auto& part:pieces)
    {
        const auto kind=part.model;
        ++numbers[int(kind)];
        const auto heading=Wayside::Head(part);
        const auto n=heading.normal();
        const auto centre=part.position;
        if(kind==LineSpan)
        {
            const double grade=part.grade.dot(heading);
            const double run=70.*part.sx/std::hypot(grade,1.);
            for(int tip:{-1,1})
            {
                const auto p=centre+heading*(tip*run);
                const double z=part.height+tip*run*grade;
                int hits=0;
                for(size_t i=0;i<pylons.size();++i)
                {
                    const auto& pole=pylons[i];
                    if((p-pole.position).length()>7.1) continue;
                    for(int level=0;level<3;++level) for(int side:{-1,1})
                    {
                        if(std::abs(pole.height+Wayside::Insulators[level]-z)>.001) continue;
                        if((Wayside::Terminal(pole,level,side)-p).length()>.001) continue;
                        ++hits;
                        ++ends[i];
                    }
                }
                if(hits!=1) ++missed;
                ++terminals;
            }
            for(int j=-16;j<=16;++j)
            {
                const double t=j/16.;
                const auto p=centre+heading*(run*t);
                const double z=part.height+run*t*grade-3.9*part.sz*(1.-t*t);
                if(Ground(p)+8.41>z) ++clipped;
            }
            continue;
        }
        const auto road=Nearest(centre);
        Point out;
        const double gap=-Clearance(road,centre,out);
        if(kind==WorkStrip || kind==HazardStrip)
        {
            if(gap<-.02 || gap>.7 || !Wayside::Layout().Replaced(*road.segment,Street::Shoulder(Lane::From(road,part.heading))))
                ++clipped;
            continue;
        }
        if(kind>=SnowMesh && kind<=OrchardGate && !road.segment->route && n.dot(road.dir.normal())>0.) ++clipped;
        if(kind==Pylon || kind==StaveTank)
        {
            if(!Wayside::Layout().high.Blocked(centre,.1)) ++clipped;
            continue;
        }
        minGap=std::min(minGap,gap);
        if(gap<.779 || WithinSite(centre) || !Wayside::Occupied(centre,.01)) ++clipped;
        if(kind>=OverheadLake && kind<=OverheadTown)
        {
            const auto zone=Street::Signs[int(kind)-int(OverheadLake)];
            const auto lane=Lane::From(road,part.heading);
            bool found=false;
            for(int i=0;i<=385;i+=2)
                if(zone.Contains(lane.Ahead(i).Centre())) { found=true; break; }
            if(!found || n.dot(centre-road.centre)<road.halfWidth) ++missed;
            for(double u=1.5;u<=11.;u+=.25)
            {
                const auto p=centre-n*(u*part.sy);
                minOverhead=std::min(minOverhead,part.height+6.816-Surface(p,road.main()));
            }
        }
    }
    for(int n:ends) if(n!=6 && n!=12) ++orphan;
    int absent=0;
    // Rural kits follow the road dressing in PrefabList and are placed
    // separately. RuralTests checks those parcels and crop supports.
    for(int i=int(OverheadLake);i<=int(WorkCabin);++i)
    {
        if(!numbers[i]) ++absent;
        std::printf("%s=%d%c",Prefabs[i].name,numbers[i],(i-int(OverheadLake))%4==3 ? '\n' : ' ');
    }
    std::printf("\n%zu fixtures, %d missing models, %d overlaps, %d missed targets, %d unattached poles\n",
                pieces.size(),absent,clipped,missed,orphan);
    std::printf("%d wire endpoints, closest anchor %.3fm, sign clearance %.3fm\n",terminals,minGap,minOverhead);
    if(missed || clipped || absent || orphan || minOverhead<5.5 || !terminals) return 1;
    std::puts("Wayside PASS");
}
