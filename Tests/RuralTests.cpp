#include "../Source/RivWay/Wildland.h"
#include "../Source/RivWay/GroundPlans.h"
#include <array>
#include <cassert>
#include <cstdio>
using namespace RivWay;

int main()
{
    using enum Prefab;
    std::array<int,int(Prefab::Count)> count{};
    const auto& plots=Rural::Layout().parts;
    const auto& yards=GroundPlans::Map();
    auto masked=[&](Point p)
    {
        using Map=GroundPlans::Ground;
        const int cell=Map::Cell(p.x)+Map::Width*Map::Cell(p.y);
        assert(cell>=0 && cell<Map::Directory);
        for(int i:yards.bins[cell]) if(yards.pads[i].Distance(p)<-.01) return true;
        return false;
    };
    int contacts=0;
    const Placement* tower=nullptr;
    for(const auto& part:plots)
    {
        const auto kind=part.model;
        ++count[int(kind)];
        const Point p=part.position,d=Wayside::Head(part),n=d.normal();
        assert(!Understory::Garden(p,1.));
        assert(Rural::Occupied(p,.31) && masked(p));
        if(kind==WindPump)
        {
            tower=&part;
            for(double x:{-1.55,1.55}) for(double y:{-1.55,1.55})
            {
                const auto foot=p+d*x+n*y;
                assert(std::abs(Ground(foot)-part.height)<.24 && masked(foot));
                ++contacts;
            }
        }
        else if(kind==PumpRotor)
        {
            assert(tower && (p+n*.823-tower->position).length()<.0001);
            assert(std::abs(part.height-10.547-tower->height)<.0001);
            assert((tower->position-part.anchor).length()<.001 && tower->base==part.base);
            assert(part.heading==tower->heading);
            tower=nullptr;
        }
        else if(kind==FieldWall || kind==GrapeTrellis)
        {
            const double extent=kind==FieldWall ? 3. : 3.871;
            const auto shift=d*(extent*part.sx/std::hypot(1.,d.dot(part.grade)));
            assert(std::abs(shift.length()-extent)<.001);
            for(int t=-8;t<=8;++t)
            {
                const auto delta=shift*(t*.125);
                const auto sample=p+delta;
                const auto floor=part.height+part.grade.dot(delta);
                assert(floor-Ground(sample)<.021 && Ground(sample)-floor<.412);
                if(std::abs(t)<8) assert(masked(sample));
                ++contacts;
            }
        }
        else
        {
            assert(kind==HayRoll);
            assert(part.height<=Ground(p) && part.height>=Ground(p)-.143);
        }
    }
    auto inspect=[&](const Placement& v)
    {
        if(v.model<JoshuaTree || v.model>SilverSnag) return;
        ++count[int(v.model)];
        const auto road=Nearest(v.position);
        assert(road.distance-road.halfWidth-MarginAt(road,v.position)>6.);
        assert(!Rural::Occupied(v.position,.57) && !Understory::Garden(v.position,.66));
        assert(v.height<=Ground(v.position) && v.height>Ground(v.position)-.38);
        assert(!FirStand::Belt(v.position));
    };
    PlantIsland({},inspect);
    Wildland::Plant({},inspect);
    for(int i=int(JoshuaTree);i<=int(PumpRotor);++i)
    {
        std::printf("%s %d\n",Prefabs[i].name,count[i]);
        assert(count[i]>=10);
    }
    assert(!tower && count[int(WindPump)]==count[int(PumpRotor)]);
    assert(count[int(HayRoll)]>1000 && count[int(FieldWall)]>1000 && count[int(GrapeTrellis)]>1000);
    assert(count[int(JoshuaTree)]+count[int(Saguaro)]>12000);
    std::printf("Rural PASS | %d field contacts\n",contacts);
}
