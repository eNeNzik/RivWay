#include "../Source/RivWay/Garage.h"
#include "../Source/RivWay/Scenery.h"
#include "../Source/RivWay/VehicleHull.h"
#include <cassert>
#include <cstdio>
#include <algorithm>
using namespace RivWay;
namespace
{
using namespace Civic;

int Model(Prefab id)
{
    assert(id>=Prefab::CivicHatch && id<=Prefab::CivicSaloon);
    return CarCount+(id==Prefab::CivicHatch ? 1 : id==Prefab::CivicWagon ? 2 : 0);
}

void CheckPlan()
{
    const auto& city=District();
    assert(city.exits[Core]==15 && city.foundations.size()>180 && city.streets.size()>246);
    int nodes=0,ends=0,podiums=0,courts=0,bus=0,posts=0,parked=0;
    for(int i=0;i<Cells;++i) if(city.exits[i])
    {
        ++nodes;
        const auto node=Connector(city.exits[i]);
        int mask=0;
        switch(node.shape)
        {
        case Prefab::CivicCrossing: mask=15;break;
        case Prefab::CivicFork: mask=7;break;
        case Prefab::CivicThrough: mask=5;break;
        case Prefab::CivicCorner: mask=3;break;
        case Prefab::CivicEnd: mask=1;break;
        default: assert(false);
        }
        for(int d=0;d<node.turns;++d) mask=((mask<<1)&15)|(mask>>3);
        assert(mask==city.exits[i]);
        for(int d=0;d<4;++d) if(mask&(1<<d))
        {
            const auto j=i+Advance[d];
            assert(j>=0 && j<Cells && (city.exits[j]&(1<<((d+2)%4))));
            ++ends;
        }
    }
    assert(ends==int(city.streets.size())*2);
    double distance=0,nearest=1.e8;
    for(const auto& link:city.streets)
    {
        const auto v=link.axis;
        const auto road=link.end-link.start;
        assert(std::abs(road.dot(v.normal()))<1.e-6);
        assert(link.Length()>11.89 && link.Length()<41.);
        assert(!link.bays || link.Length()>=38.);
        const double u=link.a==Core ? Radius : Mouth;
        const double w=link.b==Core ? Radius : Mouth;
        assert((link.start-v*u-Junction(link.a)).length()<1.e-6);
        assert((link.end+v*w-Junction(link.b)).length()<1.e-6);
        const auto a=Junction(link.a),b=Junction(link.b);
        const double span=(b-a).dot(v);
        distance+=span;
        for(auto p:city.foundations)
        {
            const double nearestStation=std::clamp((p-a).dot(v),0.,span);
            const auto d=p-a-v*nearestStation;
            nearest=std::min(nearest,d.length()-Sidewalk);
            assert(d.length()>Sidewalk+1.81);
        }
        for(int j=0;j<=120;++j)
        {
            auto centre=a+v*(j*span/120.);
            assert(city.Occupied(centre,.1));
            for(int side:{-1,0,1})
            {
                const auto p=centre+v.normal()*(Sidewalk*side);
                assert(std::abs(Ground(p)-Datum())<.032);
                const auto hit=Nearest(p);
                assert(!WithinSite(p,1.32));
                if(hit.distance<hit.halfWidth+6.)
                    assert(hit.segment->bridge() && Surface(hit.centre,hit.main())>Datum()+9.);
            }
        }
    }
    for(const auto& p:city.parts)
    {
        const auto xy=p.position;
        const auto axis=Point{std::cos(p.heading),std::sin(p.heading)};
        switch(p.model)
        {
        case Prefab::CivicPodium:
            ++podiums;
            assert(TownPlan::CentralLot(xy));
            assert(TownPlan::Settlements().Occupied(xy,.1));
            break;
        case Prefab::CivicCourt: ++courts;break;
        case Prefab::BusShelter: ++bus;break;
        case Prefab::CivicLamp: ++posts;break;
        case Prefab::CivicPath:
            assert(std::abs(p.grade.dot(axis))<1.e-6);
            assert(p.grade.length()<.14);
            break;
        case Prefab::CivicHatch:
        case Prefab::CivicSaloon:
        case Prefab::CivicWagon:
        {
            ++parked;
            bool valid=false;
            const auto& outline=Body::Outline({Model(p.model),false},.136);
            for(const auto& link:city.streets)
            {
                if(!link.bays || axis.dot(link.axis)<.998) continue;
                auto v=xy-link.Centre();
                if(std::abs(v.dot(link.axis))>10.01) continue;
                const auto right=link.axis.normal();
                const double edge=v.dot(right);
                if(edge<4.48 || edge>4.53) continue;
                valid=outline.Ahead({axis.dot(right),axis.normal().dot(right)})+edge<3.46+Widen;
            }
            assert(valid);
            break;
        }
        default:break;
        }
    }
    std::printf("Lower streets: %d nodes, %.1f m, minimum clear distance to pier %.3f m\n",nodes,distance,nearest);
    std::printf("Blocks: %d terraces, %d courts, %d transit stops, %d lamps, %d parked cars\n",
                podiums,courts,bus,posts,parked);
    assert(nodes>160 && parked>92 && podiums>=32 && courts>=3 && bus>=12 && posts>=330);
}

struct BodyPose
{
    Point p,axis;
    int model;
    explicit BodyPose(Placement placement)
        :p(placement.position),axis{std::cos(placement.heading),std::sin(placement.heading)},
         model(Model(placement.model)) {}
    double Reach(Point n) const
    {
        return Body::Outline({model,false},1.71).Ahead({axis.dot(n),axis.normal().dot(n)});
    }
};

double Gap(const BodyPose& a,const BodyPose& b)
{
    const auto d=b.p-a.p;
    if(d.dot(d)>49) return 1.e6;
    double gap=-1.e6;
    for(const auto& car:{a,b}) for(Point normal:Body::Plane)
    {
        const auto n=car.axis*normal.x+car.axis.normal()*normal.y;
        for(const double sign:{-1.,1.})
            gap=std::max(gap,d.dot(n)*sign-a.Reach(n*sign)-b.Reach(n*(-sign)));
    }
    return gap;
}

int NodeAt(double value,double pitch)
{
    const double a=std::abs(value);
    return (a<21.5 ? 0 : a<pitch*.75+21.5 ? 1 : int(a/pitch)+1)*(value<0 ? -1 : 1);
}

bool OnStreet(Point p)
{
    const auto v=p-CityHub;
    const int node=Core+NodeAt(v.x,59.)+Width*NodeAt(v.y,58.);
    assert(node>=0 && node<Cells);
    const auto delta=p-Junction(node);
    const double x=std::abs(delta.x),y=std::abs(delta.y);
    const int mask=District().exits[node];
    const bool a=mask&(delta.x>=0 ? 1 : 4),b=mask&(delta.y>=0 ? 2 : 8);
    if((a && y<3.46) || (b && x<3.46)) return true;
    if(a && b && x<Loop::Tangent && y<Loop::Tangent)
        return std::hypot(x-Loop::Tangent,y-Loop::Tangent)>Loop::Tangent-3.46;
    return std::hypot(x,y)<3.46;
}

void CheckTraffic()
{
    const auto& shifts=LocalTraffic();
    assert(shifts.blocks>=8 && shifts.cars.size()>=34);
    double slow=1.e6,fast=0,clearance=1.e6,turn=0;
    int frames=0,probes=0;
    std::vector<BodyPose> parked;
    for(const auto& p:District().parts)
        if(p.model>=Prefab::CivicHatch && p.model<=Prefab::CivicSaloon) parked.emplace_back(p);
    for(const auto& car:shifts.cars)
    {
        const auto a=car.At(0.),b=car.At(car.path.Seconds());
        assert((b.position-a.position).length()<.0001);
        assert(std::abs(std::sin(a.heading-b.heading))<.00001);
    }
    constexpr double dt=1./24.;
    std::vector<BodyPose> moving;
    for(int frame=0;frame<=24*162;++frame)
    {
        const double t=dt*frame;
        moving.clear();
        for(const auto& car:shifts.cars)
        {
            const BodyPose a(car.At(t)),b(car.At(t+dt));
            const auto change=b.p-a.p;
            const auto velocity=change.length()/dt;
            const double rate=std::abs(a.axis.normal().dot(b.axis))/dt;
            assert(a.axis.dot(change)>.999*change.length());
            fast=std::max(velocity,fast);
            slow=std::min(velocity,slow);
            turn=std::max(turn,rate);
            for(auto corner:Body::Outline({a.model,false},.135).outline) for(double side:{-1.,1.})
            {
                const auto p=a.p+a.axis*corner.x+a.axis.normal()*(corner.y*side);
                if(!OnStreet(p))
                {
                    std::printf("Outside %.3f %.3f, body %.3f %.3f forward %.3f %.3f\n",p.x-CityHub.x,p.y-CityHub.y,
                                a.p.x-CityHub.x,a.p.y-CityHub.y,a.axis.x,a.axis.y);
                    std::fflush(stdout);
                    assert(false);
                }
                ++probes;
            }
            for(const auto& other:moving) clearance=std::min(clearance,Gap(a,other));
            for(const auto& other:parked) clearance=std::min(clearance,Gap(a,other));
            moving.push_back(a);
            ++frames;
        }
    }
    std::printf("Loops: %d blocks, %zu vehicles, %d samples, %d kerb probes, %.2f-%.2f m/s, %.2f rad/s, %.3f m apart\n",
                shifts.blocks,shifts.cars.size(),frames,probes,slow,fast,turn,clearance);
    assert(clearance>.12 && fast<10. && slow>3.3 && turn<1.628);
}
}

int main()
{
    if constexpr(TownPlan::BridgeQuarter)
    {
        CheckPlan();
        CheckTraffic();
    }
    else
    {
        const auto& city=Civic::District();
        assert(city.parts.empty() && city.streets.empty() && city.reserved.empty());
        assert(city.avenueTrees.empty() && Civic::LocalTraffic().cars.empty());
        assert(!TownPlan::BuiltUp(CityHub) && !TownPlan::Neighbourhood(CityHub));
        int mountains=0,regional=0,harbour=0,chalets=0;
        const auto& lots=TownPlan::Settlements().Lots();
        for(const auto& p:lots)
        {
            const auto grid=RivWay::Plan(p.position);
            assert((p.position-CityHub).length()>650.);
            if(grid.x<492 && grid.y<480)
            {
                ++mountains;
                chalets+=p.model==Prefab::AlpineInn;
            }
            if(grid.y>450) ++regional;
            if(p.model==Prefab::CityHall) ++harbour;
        }
        for(const auto& p:TownPlan::Settlements().Details())
            assert((p.position-CityHub).length()>610.);
        assert(mountains>=29 && chalets>=5 && regional>=700 && harbour==1);
        int piers=0,arch=0;
        auto visit=[&](const Placement& p)
        {
            if((p.position-CityHub).length()<618.)
            {
                piers+=p.model==Prefab::PierFoot;
                arch+=p.model==Prefab::SkyArch;
            }
        };
        Structures::Build(visit);
        assert(piers>180 && arch==1);
        std::printf("Open valley, %d piers, %zu remaining buildings (%d mountain, %d southern)\n",
                    piers,lots.size(),mountains,regional);
    }
    std::puts("City PASS");
}
