#include "../Source/RivWay/IslandGuide.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;
int main()
{
    IslandGuide g;
    Profile p;
    Car car;
    Events[0].Line().Place(car,2);
    for(bool cop:{false,true})
    {
        p.police=cop;
        g.Open(0,&car);
        g.Update(.5);
        assert(g.atPlayer && g.zoom>1.1);
        for(int i=0;i<IslandGuide::Filters;++i)
        {
            assert(g.ChangeFilter(p,i));
            for(int j=0;j<IslandGuide::Count;++j)
            {
                assert(g.Matches(p,i,g.pin));
                g.Step(p,1);
                g.Update(.016);
                assert(std::isfinite(g.zoom) && g.zoom>=.48);
            }
        }
        p.Driver().stars.fill(3);
        g.ChangeFilter(p,0);
        assert(!g.ChangeFilter(p,7) && g.filter==0);
    }
    g.Pan(1.e5,-1.e5); g.Magnify(500);
    assert(g.desired==3.7 && g.target.x==1536 && g.target.y==0);
    g.Magnify(.001);
    assert(g.desired==.48);
    int n=0;
    Guidance route;
    for(auto id:{0,10,11,12})
    {
        const auto at=Events[id].Line();
        for(int to=0;to<IslandGuide::Count;++to)
        {
            assert(route.Build(at,to) && route.goal==to && route.Active());
            const auto end=IslandGuide::At(to);
            assert((route.path.front()-at.Centre()).length()<.01);
            assert((route.path.back()-end.Centre()).length()<.01);
            double total=0;
            for(size_t i=1;i<route.path.size();++i)
            {
                const auto delta=route.path[i]-route.path[i-1];
                total+=delta.length();
                assert(delta.length()<100);
            }
            assert(std::abs(route.length-total)<1);
            if(total>400 && route.path.size()>3 && (route.path[2]-end.Centre()).length()>40)
            {
                const auto next=route.path[2];
                car.x=next.x; car.y=next.y;
                route.Update(car,1./60.);
                assert(route.Active() && (route.path.front()-next).length()<.01);
                assert(route.length<total && route.refresh>1);
            }
            end.Place(car,2.4);
            route.Update(car,.1);
            assert(!route.Active());
            ++n;
        }
    }
    std::printf("Guide PASS: %d routed trips, both careers, filters, drag, zoom, arrival\n",n);
}
