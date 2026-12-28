#include "../Source/RivWay/StreamAhead.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;

int main()
{
    int bends=0,curved=0,checks=0;
    for(size_t i=0;i<Roads().size();i+=7)
    {
        const auto& s=Roads()[i];
        const auto p=(s.a+s.b)*.5;
        for(double pace:{0.,2.,8.,-14.,18.,-43.,64.,92.,128.})
        {
            Car c{p.x,p.y,s.dir.heading(),pace};
            c.mainRoad=s.main();
            const auto views=Graphics::Predict(c);
            assert(c.x==p.x && c.y==p.y && c.speed==pace && c.mainRoad==s.main());
            assert((views[0].weight>0)==(std::abs(pace)>3.));
            assert((views[1].weight>0)==(std::abs(pace)>=16.));
            if(views[0].weight)
            {
                const auto d=views[0].position-p;
                assert(d.dot(s.dir)*pace>0 && d.length()>4. && d.length()<72.);
            }
            if(views[1].weight)
            {
                const auto& ahead=views[1];
                assert((ahead.position-p).length()<201.);
                assert(ahead.weight<views[0].weight);
                if(DrivingRoad(p,c.mainRoad).segment==&s)
                {
                    ++bends;
                    if(std::abs((ahead.position-p).dot(s.dir.normal()))>1.) ++curved;
                    const auto at=DrivingRoad(ahead.position,ahead.main);
                    assert(at.distance<at.halfWidth+1.);
                }
            }
            ++checks;
        }
        Car slide{p.x,p.y,s.dir.heading(),54.};
        slide.mainRoad=s.main();
        slide.slip=Pi/2;
        const auto line=Graphics::Predict(slide);
        assert((line[1].position-p).dot(s.dir.normal())>61.);
    }
    assert(curved>100 && bends>1000);
    std::printf("PASS: %d streaming predictions including %d curved approaches\n",checks,curved);
}
