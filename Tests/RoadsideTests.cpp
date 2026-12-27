#include "../Source/RivWay/RoadSession.h"
#include <cassert>
#include <cstdio>

using namespace RivWay;
int main()
{
    Car c;
    int garages=0,service=0;
    for(const auto& stop:Roadside())
    {
        const auto l=stop.lane;
        const auto p=stop.Centre();
        const auto dir=l.Dir();
        const auto right=dir.normal();
        const auto q=Plan(p);
        double dist=1e9;
        for(const auto& other:Roadside())
            if(&other!=&stop) dist=std::min(dist,(p-other.Centre()).length());
        std::printf("Stop %2d at %4.0f %4.0f  nearest %.0f m  tunnel=%d\n",stop.garage,q.x,q.y,dist,int(l.Road().tunnel()));
        l.Place(c,2.5);
        if(stop.garage>=0)
        {
            assert(NearbyGarage(c)==stop.garage);
            ++garages;
        }
        else
        {
            assert(dist>=410 && !l.Road().tunnel() && NearbyGarage(c)==-1);
            RoadSession s;
            l.Ahead(-18).Place(c,0);
            s.Begin(0,c,true);
            s.health=40; s.ammo={0,0}; s.nitro=0; s.disabled=3;
            l.Ahead(-13).Place(c,0);
            c.speed=61;
            s.Tick(1./60,c);
            assert(s.health==s.profile.Specs().armour && s.nitro==s.profile.Specs().nitro);
            assert(s.ammo[0]>0 && !s.disabled && s.notice==Notice::Repaired);
            s.health=100; s.ammo[0]=0;
            l.Ahead(-5).Place(c,0);
            s.Tick(1./60,c);
            assert(s.health<=100 && !s.ammo[0] && s.ServiceWait()>11);
            ++service;
        }
        for(double side:{-15.,-13.9,0.,13.9,15.})
        {
            const auto from=p+right*side-dir*19, to=p+right*side+dir*19;
            c.x=to.x; c.y=to.y;
            assert(PassedPoint(from,c,l,14)==(std::abs(side)<=14));
        }
        c.x=p.x; c.y=p.y;
        assert(!PassedPoint(p,c,l,14) && !PassedPoint(p+dir*55,c,l,14));
    }
    assert(garages==GarageCount && service==StationCount);
    int starts=0;
    for(int i=0;i<EventCount;++i)
    {
        const auto& e=Events[i];
        if(e.kind==Event::Cruise) continue;
        const auto& line=StartLine(i);
        RoadSession s;
        s.profile.police=e.Police();
        for(int direction:{-1,1})
        {
            auto approach=line.Ahead(18*direction);
            if(direction==1) approach.Reverse();
            approach.Place(c,2.1);
            assert(s.NearbyEvent(c,80)==i && NearbyGarage(c)<0);
        }
        s.Begin(i,c);
        assert(s.phase==Phase::Intro && s.event==i);
        if(e.kind==Event::Race)
        {
            int patrols=0;
            for(const auto& b:s.bots) patrols+=b.active && b.Cop();
            assert(!s.pursuit && patrols==1);
        }
        if(e.kind==Event::Pursuit) assert(s.pursuit && s.ActivePolice()>=2);
        if(i>=40)
        {
            assert(!line.Road().tunnel() && !line.Road().bridge());
            assert(line.Dir().dot(line.Ahead(35).Dir())>.97);
        }
        ++starts;
    }
    assert(starts==EventTotal(true)+EventTotal(false));
    const auto deck=Lane::From(Nearest(CityHub,-1,false,1),0);
    deck.Place(c,0);
    assert(DeckRise(deck.Centre())>4);
    c.mainRoad=!c.mainRoad;
    assert(!PassedPoint(deck.Centre()-deck.Dir()*2,c,deck,14));
    std::printf("Roadside PASS: %d garages, %d fixed stations, %d starts in both directions, swept radius, bridge, cooldown\n",garages,service,starts);
}
