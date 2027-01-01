#include "../Source/RivWay/RoadSession.h"
#include "../Source/RivWay/Pavement.h"
#include <cassert>
#include <cstdio>

using namespace RivWay;

static bool Traverse(Lane approach,Lane departure)
{
    // Enter the turn under power, with a fixed course and no random traffic
    // to rescue a stuck vehicle. Clear at least 47 metres of the actual exit.
    const auto start=approach.Ahead(approach.Road().length-68.);
    RoadPath path;
    Lane scan=start;
    while(scan.edge!=approach.edge && path.chain.size()<30)
    {
        path.chain.push_back(scan);
        scan.Advance(scan.Road().length-scan.offset+.00001);
    }
    if(scan.edge!=approach.edge) return false;
    path.chain.push_back(scan);
    path.chain.push_back(departure);
    path.metres=340.;
    RoadSession s;
    Car player;
    s.Begin(0,player);
    s.bots={};
    for(auto& car:s.bots) car.retired=55.;
    s.route.BuildDirect(path);
    departure.Ahead(270.).Place(player,1.);
    auto& rival=s.bots[CivilCount];
    rival.retired=0;
    rival.active=rival.competitor=true;
    rival.role=Role::Racer;
    rival.model=1;
    rival.health=500.;
    rival.lane=start;
    start.Place(rival.body,1.);
    rival.preferred=rival.goal=rival.lateral=1.;
    rival.body.speed=17.;
    rival.cruise=32.;
    for(int i=0;i<23*30 && rival.progress<115. && rival.active;++i) s.Tick(1./30.,player);
    if(rival.progress<115.)
        std::printf("Stuck %d -> %d, progress %.2f, lane %d\n",approach.edge,departure.edge,rival.progress,rival.lane.edge);
    assert(rival.progress>=115.);
    return true;
}

// Exercise ordinary lane choice too. There is no forced race path here.
// A patrol tracks the player on the far side, other roles choose an exit.
static void AmbientJunctions()
{
    int checked=0;
    for(const auto hub:{MapPosition(69,470),MapPosition(175,552),MapPosition(279,529),
                        MapPosition(532,672),MapPosition(700,450),MapPosition(1353,617),
                        MapPosition(894,675),MapPosition(602,643),MapPosition(978,610)})
    {
        for(int edge=0;edge<int(Roads().size())*2;++edge)
        {
            if((Lane{edge^1}.Centre()-hub).length()>.01) continue;
            Lane arm{edge};
            const auto at=arm.Ahead(arm.Road().length-50.);
            for(int slot:{0,CivilCount,BotCount-1})
            {
                RoadSession s;
                Car driver;
                s.Begin(0,driver);
                s.bots={};
                for(auto& traffic:s.bots) traffic.retired=45.;
                arm.Ahead(arm.Road().length+130.).Place(driver,1.);
                auto& b=s.bots[slot];
                b.retired=0.; b.active=true; b.lane=at;
                b.role=slot==0 ? Role::Civilian : slot==CivilCount ? Role::Racer : Role::Patrol;
                b.model=slot==0 ? CarCount : slot==CivilCount ? 1 : FirstCar(true);
                b.nitro=b.Specs(s.profile).nitro;
                b.health=300.; b.lateral=b.preferred=b.goal=1.8; b.cruise=slot ? 27. : 13.;
                at.Place(b.body,1.8);
                b.body.speed=12.;
                if(b.Cop())
                {
                    s.pursuit=true; b.chasing=true;
                    b.seen={driver.x,driver.y}; b.memory=6.;
                }
                bool entered=false,passed=false;
                for(int j=0;j<20*30 && b.active;++j)
                {
                    s.Tick(1./30.,driver);
                    const double range=(b.Pos()-hub).length();
                    if(range<15.) entered=true;
                    if(entered && range>32. && (b.Pos()-at.Centre()).length()>38.)
                    {
                        passed=true;
                        break;
                    }
                }
                if(!passed) std::printf("Blocked from edge %d, slot %d on %d\n",edge,slot,b.lane.edge);
                assert(passed && b.active);
                ++checked;
            }
        }
    }
    assert(checked>=102);
    std::printf("Ambient junctions PASS: %d civilian, racer and patrol approaches\n",checked);
}

int main()
{
    AmbientJunctions();
    int checked=0,entries=0;
    double worst=0.;
    for(int e=0;e<2*int(Roads().size());++e)
    {
        Lane in{e};
        if(!(e&1))
        {
            for(double d=0.;d<in.Road().length;d+=2.)
            {
                const auto p=in.Centre()+in.Dir()*d;
                const auto z=[&](double u){return Pavement::Height(p+in.Dir()*u,in.Road().main());};
                worst=std::max(worst,std::abs(z(-1.)+z(1.)-2.*z(0.)));
            }
        }
        assert(!in.Options().empty());
        if((Lane{e^1}.Centre()-MapPosition(602,643)).length()<.01)
        {
            ++entries;
            assert(in.Options().size()==3);
        }
        if(in.Options().size()<2) continue;
        for(int n:in.Options())
        {
            const Lane out{n};
            if(in.Dir().dot(out.Dir())<=.66 && Traverse(in,out)) ++checked;
        }
    }
    assert(checked>=380 && entries==4 && worst<.04);
    std::printf("Junctions PASS: %d sharp turns, worst centreline second difference %.4f m\n",checked,worst);
}
