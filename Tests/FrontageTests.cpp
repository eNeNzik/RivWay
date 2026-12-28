#include "../Source/RivWay/Scenery.h"
#include "../Source/RivWay/GroundPlans.h"
#include <cassert>
#include <cstdio>

using namespace RivWay;

int main()
{
    const auto& town=TownPlan::Settlements();
    const auto& land=GroundPlans::Map();
    // Query the CPU planting layer independently against every paved
    // trapezoid. Include unswept stems and woody shrubs outside the
    // narrow threshold that could otherwise lean through the pavers.
    const int aprons=int(land.pads.size()-town.Entrances().size());
    int leaks=0,nearCount=0;
    auto stems=[&](const Placement& stem) {
        if(stem.model<Prefab::BentGrass || stem.model>Prefab::Fireweed) return;
        using G=GroundPlans::Ground;
        const int x=G::Cell(stem.position.x),y=G::Cell(stem.position.y);
        if(x<0 || x>=G::Width || y<0 || y>=G::Height) return;
        const double radius=Botany::CrownSpread(stem.model)*std::max(stem.sx,stem.sy);
        for(int id:land.bins[y*G::Width+x])
        {
            if(id<aprons) continue;
            auto clearance=land.pads[id].Distance(stem.position);
            if(clearance<7.) ++nearCount;
            if(clearance<radius && ++leaks<=3)
                std::printf("Obstruction at %d %s, clearance %.2f / %.2f m\n",id-aprons,
                    Prefabs[int(stem.model)].name,clearance,radius);
        }
    };
    for(auto seed:{392u,205u}) PlantIsland({seed,1.},stems);
    std::printf("Entrance plants %d, obstructions %d\n",nearCount,leaks);
    int paths=0,panels=0,steep=0,conflicts=0;
    int flights=0,steps=0,rails=0;
    double steepest=0.,deepest=0.,ramp=0.,lowest=1.e9;
    int counts[4]={};
    const int first=int(Prefab::GardenGate);
    for(const auto& p:town.Details())
    {
        if(p.model!=Prefab::Walkway && p.model!=Prefab::YardLane) continue;
        const auto& face=town.Entrances().at(paths++);
        const auto toe=p.position-face.across.normal()*(2.*p.sy/std::hypot(1.,p.grade.length()));
        assert((toe-face.toe).length()<.0001);
        assert(std::abs(p.height+p.grade.dot(toe-p.position)-face.height)<1.e-5);
        const int k=int(face.model)-first;
        assert(k>=0 && k<4);
        ++counts[k];
        assert((k>=2)==(p.model==Prefab::YardLane));
        const auto& s=Roads()[face.link/2];
        const int side=face.link%2 ? 1 : -1;
        const auto& form=EdgeOf(s,side);
        assert(town.Access(s,side)==&face);
        assert(!form.Natural() && !form.Raised() && !form.Loose());
        assert(!s.tunnel() && !s.bridge() && !DrivewayAt(s) && !ServiceAt(s));
        assert(!Wayside::Layout().Replaced(s,side));
        int matched=0;
        BarrierEdges(s,side,[&](Point a,Point b) {
            if(!face.Split(a,b)) return;
            assert(((b-a)*(side/(b-a).length())-face.axis).length()<1.e-6);
            int blocks=0;
            RoadsideContact::Spans(s,side,a,b,[&](const auto& block) {
                assert(block.kind==RoadsideContact::PartKind::Wall);
                if(std::abs(block.length-face.width)<.001) ++blocks;
            });
            assert(blocks==1);
            ++matched;
        });
        assert(matched==1);
        const Threshold path(face,s,side);
        for(int i=0;i<=Threshold::Bands;++i)
        {
            const auto& row=path.rows[i];
            assert((row[1].p-row[0].p).dot(face.across)>1.8);
            for(int j=0;j<2;++j)
            {
                const auto& vertex=row[j];
                lowest=std::min(lowest,vertex.z-Ground(vertex.p));
                assert(town.Occupied(vertex.p,.06));
                if(i)
                {
                    const auto& prev=path.rows[i-1][j];
                    const auto length=(vertex.p-prev.p).dot(face.across.normal());
                    assert(length>.45);
                    ramp=std::max(ramp,std::abs(vertex.z-prev.z)/length);
                }
                else assert(std::abs((vertex.p-face.lip).dot(face.axis.normal()))<1.e-5);
            }
        }
        auto object=[&](const Placement& item) {
            const auto d=item.position-face.lip;
            if(std::abs(d.dot(face.axis))>face.width+.16 || std::abs(d.dot(face.axis.normal())-1.96)>2.23) return;
            std::printf("Inside ramp %d %s %.2f %.2f\n",paths-1,Prefabs[int(item.model)].name,d.dot(face.axis),d.dot(face.axis.normal()));
            ++conflicts;
        };
        for(const auto& detail:Street::Components()) object(detail);
        for(const auto& detail:Wayside::Layout().parts) object(detail);
        int posts=0,handrails=0,treads=0;
        auto fixtures=[&](const Placement& item) {
            if(item.model==Prefab::StoneTread)
            {
                ++treads;
                const double base=p.height+(item.position-p.position).dot(p.grade);
                assert(item.height>=base && item.height-base<.118);
                assert(.17*item.sz<=.17701 && item.sy>.6);
            }
            else if(item.model==Prefab::StairRail)
            {
                assert(item.sx>0 && item.sx<2.25);
                ++handrails;
            }
            else if(item.model==Prefab::StairPost) ++posts;
            else assert(false);
        };
        ApproachSteps(p,fixtures);
        if(p.grade.length()>.46) { assert(treads>=2); ++steep; }
        if(treads)
        {
            assert(handrails>0 && 2*(posts-(k>=2 ? 1 : 2))==handrails);
            ++flights;
            steps+=treads;
            rails+=handrails;
        }
        steepest=std::max(steepest,p.grade.length());
        deepest=std::max(deepest,(face.toe-face.lip).length());
    }
    auto verify=[&](const Placement& p) {
        if(int(p.model)<first || int(p.model)>=first+4) return;
        --counts[int(p.model)-first];
        ++panels;
    };
    VergeKit::Build(verify);
    for(int n:counts) assert(n==0);
    assert(paths==int(town.Entrances().size()) && panels==paths && paths>650);
    std::printf("%d gates, %d intrusions, %d steep, max grades %.3f / %.3f, longest apron %.3f, min above ground %.3f\n",
                panels,conflicts,steep,steepest,ramp,deepest,lowest);
    std::printf("%d flights, %d individual treads, %d rail spans\n",flights,steps,rails);
    assert(flights>0 && lowest>=0. && ramp<.35);
    if(conflicts || leaks || !nearCount) return 1;
    std::puts("Frontage PASS");
}
