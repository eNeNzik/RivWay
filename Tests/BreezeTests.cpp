#include "../Source/RivWay/BreezeModel.h"
#include "../Source/RivWay/Graphics.h"
#include <cassert>
#include <cstdio>
#include <limits>

using namespace RivWay;

int main()
{
    using namespace RivWay::Breeze;
    for(int level=0;level<Graphics::Count;++level)
        assert(Graphics::GroundCover(level)==(level>=Graphics::High));
    for(int i=int(Prefab::Fir);i<=int(Prefab::Cypress);++i)
    {
        for(double v:{0.,.211,.785,.942})
        {
            const auto item=Litter(Prefab(i),v);
            assert(item==Shed::Needle || item==Shed::Wing);
        }
    }
    assert(Litter(Prefab::Maple,.91)==Shed::Maple);
    assert(Litter(Prefab::Cosmos,.21)==Shed::Petal);
    assert(Litter(Prefab::GoldOats,.47)==Shed::Husk);
    assert(Litter(Prefab::Workshop,.1)==Shed::None);
    for(int i=1;i<=int(Shed::Float);++i)
    {
        const auto drop=Motion(Shed(i));
        assert(drop.aspect>0 && drop.aspect<=1. && drop.sink>0 && drop.length>0 && drop.tumble>0);
    }
    for(int j=-6500;j<6500;++j)
    {
        const double a=j*.014,reach=Radius(a);
        assert(reach>.33 && reach<.506);
        assert(std::abs(Radius(a+2.*Pi)-reach)<1.e-8);
        assert(std::abs(Radius(a+.014)-reach)<.01);
    }
    int crossings=0,tracks=0;
    for(const auto& road:Roads())
    {
        const auto p=(road.a+road.b)*.5;
        Crossing way;
        if(!way.PlanAt(p)) continue;
        ++crossings;
        assert(Ecology::Climate(way.centre).arid>.60);
        assert(way.start<-6. && way.finish>6.);
        assert(way.direction.dot(Prevailing)>0.);
        if(crossings%19!=1) continue;
        if(crossings==1) std::printf("First tumbleweed %.4f %.4f dir %.3f %.3f\n",
                                    way.centre.x,way.centre.y,way.direction.x,way.direction.y);
        double halfway=0;
        for(int hz:{30,60,120})
        {
            Roller seed;
            seed.Begin(way,1.15,5.6,.24);
            seed.Tick(1./hz,0.,0.);
            assert(seed.position==way.start);
            for(int i=1;i<=hz*15 && seed.rolling;++i)
            {
                const double last=seed.position;
                seed.Tick(1./hz,double(i)/hz,1.);
                assert(seed.position>last && seed.position<=way.finish+.000001);
                assert(std::abs(seed.Reach()+.009-1.15*Radius(seed.angle))<1.e-6);
                assert(seed.hop>=0 && seed.hop<.25);
                assert(Pavement::Mesh().Find(seed.Anchor(),way.main));
                if(i==hz)
                {
                    if(hz>30) assert(std::abs(seed.position-halfway)<.006);
                    halfway=seed.position;
                }
            }
            assert(!seed.rolling && seed.position>way.finish-1.e-6);
            ++tracks;
        }
    }
    assert(crossings>50 && tracks>6);
    assert(Species(Lake,LakeLevel,.3)==Bird::Gull);
    for(auto bird:{Bird::Swift,Bird::Rook,Bird::Gull,Bird::Hawk})
    {
        const auto body=Shape(bird);
        assert(body.span>body.length*1.89 && body.beat>1.4 && body.cruise>6.);
    }
    std::printf("Breeze PASS: %d arid crossings, %d complete rolls at 30/60/120 Hz, seven kinds of litter and four birds\n",crossings,tracks);
}
