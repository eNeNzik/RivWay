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
    int roots=0,borders=0,clipped=0,suspect=0;
    double exposed=-1.e9,buried=0.;
    std::array<int,int(Prefab::Count)> variants{};
    auto checkBorder=[&](const Placement& p) {
        stems(p);
        ++borders;
        ++variants[int(p.model)];
        if(land.Covers(p.position,Botany::CrownSpread(p.model)*std::max(p.sx,p.sy))) ++clipped;
        for(auto axis:Botany::Rim) for(int sign:{-1,1})
        {
            const Point offset=axis*(sign*p.sx*Botany::RootSpread(p.model));
            const double clearance=p.height+p.grade.dot(offset)-Gardens::PathLevel(p.position+offset);
            if((clearance>.002 || clearance<-.34) && suspect++<6)
                std::printf("gardens %.2f %.2f %s %.2f\n",p.position.x,p.position.y,Prefabs[int(p.model)].name,clearance);
            exposed=std::max(exposed,clearance);
            buried=std::max(buried,-clearance);
            ++roots;
        }
    };
    Gardens::Fronts({392u,0.},checkBorder);
    assert(!borders);
    for(auto seed:{392u,205u}) Gardens::Fronts({seed,1.},checkBorder);
    const auto species=std::count_if(variants.begin(),variants.end(),[](int x){ return x>0; });
    std::printf("Front borders %d clumps, %d types, %d clips, %d root probes, gap %.4f m burial %.4f m\n",
                borders,int(species),clipped,roots,exposed,buried);
    std::fflush(stdout);
    assert(!clipped && borders>3000 && species>=12 && !suspect);
    std::printf("Entrance plants %d, obstructions %d\n",nearCount,leaks);
    int paths=0,panels=0,steep=0,conflicts=0;
    int flights=0,steps=0,rails=0,raisedWalks=0,raisedLanes=0,fasteners=0;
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
        std::vector<Placement> uprights,bars;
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
                bars.push_back(item);
                ++handrails;
            }
            else if(item.model==Prefab::StairPost) { uprights.push_back(item); ++posts; }
            else assert(false);
        };
        ApproachSteps(p,fixtures,Gardens::PathLevel);
        if(p.grade.length()>.46) { assert(treads>=2); ++steep; }
        if(treads)
        {
            assert(handrails>0 && 2*(posts-(k>=2 ? 1 : 2))==handrails);
            ++flights;
            steps+=treads;
            rails+=handrails;
        }
        else if(posts)
        {
            const bool lane=p.model==Prefab::YardLane;
            if(lane) ++raisedLanes; else ++raisedWalks;
            assert(posts>=4 && handrails==2*(posts-2));
            for(const auto& support:uprights)
            {
                const auto delta=support.position-p.position;
                assert(std::abs(std::abs(delta.dot(face.across))-(lane ? 2.43 : .9265))<.0001);
                const double lift=support.height-p.height-p.grade.dot(delta);
                assert(lift>.03 && lift<.041);
                assert(std::abs(delta.dot(face.across.normal()))+.21<(p.position-toe).length());
            }
        }
        // Exercise the actual sloped socket locations, including
        // downhill paths. No ends in mid-air or criss-cross joins.
        for(const auto& bar:bars) for(double sign:{-1.,1.})
        {
            const Point axis{std::cos(bar.heading),std::sin(bar.heading)};
            const auto tip=bar.position+axis*(sign*.5*bar.sx/std::hypot(1.,bar.grade.length()));
            const double level=bar.height+bar.grade.dot(tip-bar.position);
            int found=0;
            for(const auto& post:uprights)
            {
                if((post.position-tip).length()>.0001) continue;
                const double dz=level-post.height;
                assert(std::abs(dz-.517)<.0001 || std::abs(dz-.912)<.0001);
                ++found;
            }
            assert(found==1);
            ++fasteners;
        }
        steepest=std::max(steepest,p.grade.length());
        deepest=std::max(deepest,(face.toe-face.lip).length());
    }
    int clearances=0;
    double smallest=1.e9,largest=0.;
    auto verify=[&](const Placement& p) {
        if(int(p.model)<first || int(p.model)>=first+4) return;
        if(p.model==Prefab::LodgeGate || p.model==Prefab::GardenGate)
        {
            const auto& all=town.Entrances();
            const auto gate=std::find_if(all.begin(),all.end(),[&](const auto& g){return (g.lip-p.anchor).length()<.001;});
            assert(gate!=all.end() && p.model==gate->model);
            const Threshold apron(*gate,Roads()[gate->link/2],gate->link%2 ? 1 : -1);
            const double leaf=p.model==Prefab::LodgeGate ? .279 : .311;
            for(const auto& lip:apron.rows[0])
            {
                const double bottom=p.height+(lip.p-p.position).dot(p.grade)+leaf*std::hypot(1.,p.grade.length());
                smallest=std::min(smallest,bottom-lip.z);
                largest=std::max(largest,bottom-lip.z);
                ++clearances;
            }
        }
        --counts[int(p.model)-first];
        ++panels;
    };
    VergeKit::Build(verify);
    std::printf("Pedestrian gates %d sill checks, clearance %.3f to %.3f m\n",clearances,smallest,largest);
    std::fflush(stdout);
    assert(clearances && smallest>.018 && largest<.137);
    for(int n:counts) assert(n==0);
    assert(paths==int(town.Entrances().size()) && panels==paths && paths>650);
    std::printf("%d gates, %d intrusions, %d steep, max grades %.3f / %.3f, longest apron %.3f, min above ground %.3f\n",
                panels,conflicts,steep,steepest,ramp,deepest,lowest);
    std::printf("%d flights, %d individual treads, %d rail spans\n",flights,steps,rails);
    std::printf("Guards on %d raised walks and %d driveways, %d rail sockets\n",raisedWalks,raisedLanes,fasteners);
    assert(raisedWalks && raisedLanes && fasteners>0);
    assert(flights>0 && lowest>=0. && ramp<.35);
    if(conflicts || leaks || !nearCount) return 1;
    std::puts("Frontage PASS");
}
