#include "../Source/RivWay/IslandGuide.h"
#include "../Source/RivWay/IslandPhoto.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;
int main()
{
    IslandPhoto lens;
    lens.Toggle();
    lens.Pan({240,-116});
    assert(lens.active && (lens.target-IslandPhoto::Home).length()==0.);
    const Point cursor{94,-95};
    const auto anchor=lens.centre+cursor*(1./lens.zoom);
    lens.Magnify(2.,cursor);
    for(int i=0;i<75;++i)
    {
        lens.Update(1./60);
        assert((lens.centre+cursor*(1./lens.zoom)-anchor).length()<1.e-6);
    }
    assert(lens.reveal==1.);
    lens.Magnify(40.);
    lens.Pan({9000,-9000});
    assert(lens.desired==IslandPhoto::Maximum);
    assert(lens.target.x<1536 && lens.target.x>1250 && lens.target.y>0 && lens.target.y<169);
    lens.Magnify(.001);
    lens.Update(.95);
    assert((lens.centre-IslandPhoto::Home).length()<.001 && std::abs(lens.zoom-IslandPhoto::Fit)<.0001);
    lens.Toggle();
    lens.Update(.2);
    assert(!lens.active && lens.reveal==0.);
    IslandGuide g;
    Profile p;
    Car car;
    Events[0].Line().Place(car,2);
    for(bool cop:{false,true})
    {
        p.ChangeCareer(cop);
        g.Open(0,&car,cop);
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
        g.ChangeFilter(p,1);
        g.Update(2.);
        const auto origin=g.displayed;
        g.Aim(1,0,.04);
        assert((g.displayed-origin).length()<1e-8);
        g.Update(.016);
        assert(g.displayed.x>origin.x && g.displayed.x<g.cursor.x);
        assert(g.freeAim && !g.atPlayer);
        const auto markers=g.Arrange(p,{});
        assert(markers.count>0);
        g.cursor=g.centre+markers.pins[0].pos*(1./g.zoom);
        assert(!g.Snap(p,.08) && g.freeAim);
        const auto before=g.cursor;
        const int selected=g.pin;
        g.SuspendAim();
        assert(!g.Snap(p,.5) && g.freeAim && g.pin==selected && (g.cursor-before).length()==0.);
        assert(g.Snap(p,.016,true) && !g.freeAim && g.pin==markers.pins[0].id);
        g.Aim(.5,0,.01);
        g.cursor=before;
        assert(!g.Snap(p,.08) && g.freeAim);
        const auto release=g.displayed;
        assert(g.Snap(p,.05) && !g.freeAim && g.pin==markers.pins[0].id);
        assert((g.displayed-release).length()<1e-8);
        const double gap=(g.displayed-g.target).length();
        g.Update(.016);
        assert((g.displayed-g.target).length()<gap && (g.displayed-g.target).length()>.5*gap);
        g.Update(1.);
        assert((g.displayed-g.target).length()<.02);
        g.Aim(1,1,.04);
        g.cursor={0,0};
        assert(!g.Snap(p,.2) && g.freeAim);
        p.Driver().stars.fill(3);
        g.ChangeFilter(p,0);
        assert(!g.ChangeFilter(p,7) && g.filter==0);
    }
    double minGap=1.e6,displacement=0;
    for(bool police:{false,true})
    {
        p.ChangeCareer(police);
        g.Open(0,nullptr,police);
        g.filter=0;
        for(double z:{.48,.52,.62,.85,1.,1.25,2.,3.7})
        {
            g.zoom=z;
            for(int id=0;id<IslandGuide::Count;++id)
            {
                if(!g.Matches(p,0,id)) continue;
                g.Focus(id);
                assert((g.target-Plan(IslandGuide::Location(id,police))).length()<.001);
                g.centre=g.target;
                const auto plan=g.Arrange(p,{});
                assert(plan.count==GarageCount+StationCount+EventTotal(police)-1);
                for(int i=0;i<plan.count;++i)
                {
                    const auto& a=plan.pins[i];
                    displacement=std::max(displacement,(a.pos-a.anchor).length());
                    assert(a.pos.length()>a.size+24);
                    for(int j=0;j<i;++j)
                    {
                        const auto& b=plan.pins[j];
                        minGap=std::min(minGap,(a.pos-b.pos).length()-a.size-b.size);
                    }
                }
            }
        }
    }
    std::printf("Map spacing: gap %.2f, max offset %.2f\n",minGap,displacement);
    std::fflush(stdout);
    assert(minGap>2 && displacement<32);
    g.Pan(1.e5,-1.e5); g.Magnify(500);
    assert(g.desired==3.7 && g.target.x==1536 && g.target.y==0);
    g.Magnify(.001);
    assert(g.desired==.48);
    int n=0;
    Guidance route;
    assert(route.Ahead(10).length()==0);
    route.path={{5,0},{5,0},{45,0},{45,90},{5,90}};
    assert((route.Ahead(-7)-Point{5,0}).length()==0);
    assert((route.Ahead(40)-Point{45,0}).length()==0);
    assert((route.Ahead(65)-Point{45,25}).length()<.001);
    assert((route.Ahead(160)-Point{15,90}).length()<.001);
    assert((route.Ahead(200)-Point{5,90}).length()==0);
    for(int id:{1,3,9,17,42,83})
    {
        const auto departure=StartLine(id);
        const auto finish=departure.Ahead(1920.125);
        assert(route.ToFinish(departure,finish) && route.direct && route.goal==-1);
        const auto destination=finish.Centre();
        assert((route.path.back()-destination).length()<.001);
        assert(route.length>50. && route.length<1921.);
        // Take a different arm. Both clients must still reach precisely
        // the same place, including when approaching it in reverse.
        StartLine(id+1).Place(car,1.8);
        route.Update(car,.75);
        assert(route.Active() && (route.path.front()-Point{car.x,car.y}).length()<3.);
        assert((route.path.back()-destination).length()<.001);
        auto returnLane=finish.Ahead(9.);
        returnLane.Reverse();
        returnLane.Place(car,0.);
        route.Update(car,.75);
        assert(route.Active() && route.length<11.);
        assert((route.Ahead(18.)-destination).length()<.001);
    }
    for(bool police:{false,true}) for(int id=0;id<EventCount;++id)
    {
        if(Events[id].kind!=Event::Cruise) continue;
        const auto at=StartLine(id,police);
        assert(!at.Road().bridge() && !at.Road().tunnel() && !ServiceAt(at.Road()));
        assert(Nearest(at.Centre(),at.Road().route).distance>80);
        assert(Precinct(id)>0);
        at.Place(car,2.4);
        assert(NearbyGarage(car,42,police)==id && NearbyGarage(car,42,!police)==-1);
        for(const auto& other:Roadside(!police))
            assert((at.Centre()-other.Centre()).length()>410);
        for(int to=0;to<IslandGuide::Count;++to)
        {
            assert(route.Build(at,to,police) && route.goal==to && route.Active() && !route.direct);
            const auto end=IslandGuide::At(to,police);
            assert((route.path.front()-at.Centre()).length()<.01);
            assert((route.path.back()-IslandGuide::Location(to,police)).length()<.01);
            double total=0;
            for(size_t i=1;i<route.path.size();++i)
            {
                const auto delta=route.path[i]-route.path[i-1];
                total+=delta.length();
                assert(delta.length()<100);
            }
            assert(std::abs(route.length-total)<1);
            for(double look:{42.,79.,130.,178.})
            {
                assert((route.Ahead(look)-at.Centre()).length()<=look+.01);
                assert((route.Ahead(look+1)-route.Ahead(look)).length()<1.001);
            }
            assert((route.Ahead(total+2)-IslandGuide::Location(to,police)).length()<.01);
            if(total>400 && route.path.size()>3 && (route.path[2]-IslandGuide::Location(to,police)).length()>40)
            {
                const auto next=route.path[2];
                car.x=next.x; car.y=next.y;
                route.Update(car,1./60.);
                assert(route.Active() && (route.path.front()-next).length()<.01);
                assert(route.length<total && route.refresh>1);
            }
            end.Place(car,2.4);
            if(to>=EventCount)
            {
                route.Update(car,.1);
                assert(route.Active());
                const auto& service=ServiceBays()[to-EventCount];
                auto shoulder=service.At(0,service.edge-1.25);
                car.x=shoulder.x; car.y=shoulder.y;
                route.Update(car,.1);
                assert(route.Active());
                auto pump=IslandGuide::Location(to,police);
                car.x=pump.x; car.y=pump.y;
            }
            route.Update(car,.1);
            assert(!route.Active());
            ++n;
        }
    }
    assert(n==2*GarageCount*IslandGuide::Count);
    std::printf("Guide PASS: %d routed trips, both careers, filters, drag, zoom, aerial, arrival\n",n);
}
