#include "../Source/RivWay/VehicleContact.h"
#include "../Source/RivWay/PadLayout.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;
using namespace RoadsideContact;

static void ShapesAndSweep()
{
    int checks=0;
    const Solid wall{{.132,0},{0,1},8,.132,.833,false,PartKind::Rail};
    for(int id=0;id<CarCount+3;++id)
    for(bool police:{false,true})
    for(double height:{.234,.671,.836,1.32})
    {
        const Chassis shape{id,police};
        const auto& car=Body::Outline(shape,height);
        assert(car.reach[0]>.01*HalfLengthCm[id]-.075 && car.reach[0]<.01*HalfLengthCm[id]+.126);
        assert(car.reach[8]>.01*HalfLengthCm[id]-.075 && car.reach[8]<.01*HalfLengthCm[id]+.126);
        assert(car.reach[4]>.01*HalfWidthCm[id]-.061 && car.reach[4]<.01*HalfWidthCm[id]+.256);
        const auto& measures=Body::Shapes[id];
        const auto& dimensions=height<.373 ? measures.sill : height*1000<measures.mirror ? measures.doors : measures.full;
        for(int i=0;i<=8;++i)
        {
            const auto expect=.001*(police ? std::max(dimensions[i],measures.bar[i]) : dimensions[i]);
            assert(std::abs(car.Ahead(Body::Plane[i])-expect)<.00001);
        }
        // Include reverse and rotated strikes. An end pose alone would
        // miss the 26 cm wall entirely on a large position correction.
        for(int i=0;i<72;++i)
        {
            const double a=i*Pi/36.;
            const Point axis{std::cos(a),std::sin(a)};
            const double extent=car.Ahead({axis.x,-axis.y});
            assert(!Against(wall,car,{-extent-.001,0},{2,0},axis));
            const auto tap=Against(wall,car,{-extent+.001,0},{2,0},axis);
            assert(tap && tap.normal.x>.9999 && std::abs(tap.depth-.001)<1.e-6);
            const auto through=Against(wall,car,{6.,.47},{12.,1.},axis);
            assert(through && through.time>0 && through.time<.5 && through.normal.x>.9999);
            assert(std::abs(6.-through.depth+extent)<.00001);
            ++checks;
        }
        // Free space past a real end. It is legal to drive parallel
        // to a wall beyond its cap, with either side of the car facing it.
        assert(!Against(wall,car,{6.,8.+car.reach[4]+.02},{12.,0.},{1,0}));
    }
    std::printf("Contours PASS: %d swept headings, %zu different body rigs\n",checks,std::size(Body::Shapes));
}

static void SpansAndJunctions()
{
    const auto& map=World();
    int endpoints=0,checks=0;
    double maximum=0.;
    size_t serial=0;
    for(const auto& s:map.blocks)
    {
        assert(std::isfinite(s.middle.x+s.middle.y+s.width+s.height+s.length));
        assert(std::abs(s.axis.length()-1.)<1.e-6 && s.length>.0001 && s.width>.01 && s.height>.1);
        // The spatial index must include the correct material even at the
        // edge of a hash cell, on both layers of the interchange.
        const bool right=serial%2==0;
        const auto n=s.axis.normal()*(right ? 1. : -1.);
        const int id=int(serial++%(CarCount+3));
        const Chassis shape{id,serial%3==0};
        const auto& car=Body::Outline(shape,s.height);
        const auto start=s.middle-n*(s.width+car.reach[0]+.242);
        const auto end=start+n*.417;
        const auto found=Find(start,end,n,shape,s.upper);
        assert(found && found.surface && found.depth>0.);
        bool near=false;
        map.Visit(start,end,[&](const Solid& other){ near|=&other==&s; });
        assert(near);
        ++checks;
        if(s.kind!=PartKind::Rail && s.kind!=PartKind::Wall && s.kind!=PartKind::Bank &&
            s.kind!=PartKind::Island && s.kind!=PartKind::Curb) continue;
        for(const auto tip:{s.First(),s.Last()})
        {
            double distance=1.e6;
            map.Visit(tip,tip,[&](const Solid& other){
                if(&other==&s || other.kind==PartKind::End || (s.upper!=other.upper && DeckRise(tip)>3.1)) return;
                // The metre-wide pump island runs beside the divider.
                // Test its actual rim, including both ends of the short
                // face. A centreline probe here omits half a metre of stone.
                auto probe=[&](Point point) {
                    const auto d=point-other.middle;
                    const double x=std::max(0.,std::abs(d.dot(other.axis))-other.length);
                    const double y=std::max(0.,std::abs(d.dot(other.axis.normal()))-other.width);
                    distance=std::min(distance,std::hypot(x,y));
                };
                probe(tip);
                if(s.kind==PartKind::Island)
                    for(int side:{-1,1}) probe(tip+s.axis.normal()*(s.width*side));
            });
            assert(distance<.36);
            maximum=std::max(maximum,distance);
            ++endpoints;
        }
    }
    // A short branch is wider than the main arm. Its semicircular
    // distance field used to remove a 10.7 m section of the sea wall.
    const auto& coast=Roads()[0];
    const auto p=MarginEdge(coast,1,false);
    const auto out=coast.dir.normal();
    for(int id=0;id<CarCount;++id)
    {
        const auto a=p-out*5.42;
        Car driver{a.x,a.y,out.heading(),111.};
        driver.Update(.1,0,0,false,BuildPerformance(id,{}).tune,false,1.,{id});
        assert(driver.contact && driver.railSpeed>90. && (p-Point{driver.x,driver.y}).dot(out)>2.);
    }
    std::printf("Edges PASS: %d physical spans, %d ends, max %.3f m from adjacent solid, %zu junction faces\n",
        checks,endpoints,maximum,Intersection::Layout().links.size());
}

static void CoastMerge()
{
    // The highway used to leave transverse guard rails on both sides of
    // the coastal bend. Check the through path and the remaining barriers.
    const auto hub=SouthCoastMerge;
    const auto along=Nearest(hub,-1,true).dir;
    for(const auto& joint:Intersection::Layout().links) assert((joint.hub-hub).length()>.01);
    for(const auto& s:World().blocks)
        if((s.middle-hub).length()<16.) assert(s.kind!=PartKind::End);
    for(int side:{-1,1})
    {
        const auto out=along.normal()*side;
        const auto track=hub+out*(HighwayHalf-2.3);
        for(int direction:{-1,1})
        {
            const auto facing=along*direction;
            for(int id=0;id<CarCount;++id)
                assert(!Find(track-facing*12.,track+facing*12.,facing,{id},false));
        }
        const auto hit=Find(hub,hub+out*(HighwayHalf+1.),out,{0},false);
        assert(hit && hit.surface->kind==(side<0 ? PartKind::Rail : PartKind::Wall));
    }
    std::puts("South coast merge PASS: both shoulders and both directions");
}

static void Stations()
{
    int bays=0,aprons=0;
    for(const auto& site:ServiceBays())
    {
        const auto f=site.forward,n=f.normal(),q=site.Pump();
        const bool deck=Nearest(site.origin).main();
        // The median used to pass through the back of the fuel dispensers.
        // Check the inclined footprint of each solid against its nearest
        // divider post even where the bay is on a compound gradient.
        Forecourt(site,[&](const Solid& s){
            if(s.kind==PartKind::Barrel || s.kind==PartKind::Divider) return;
            const double gap=(s.middle-site.Fence(0)).dot(n)-s.Radius(n)-.255;
            assert(gap>.05);
        });
        for(int side:{-1,1})
        for(int id=0;id<CarCount+3;++id)
        {
            const Chassis spec{id,(id%2)==0};
            // All models fit between the columns. The outside lane is
            // separate from both the divider and the traffic lanes.
            const auto first=q-f*(side*18.),last=q+f*(side*18.);
            assert(!Find(first,last,f*side,spec,deck));
            const auto into=n*side;
            const auto hit=Find(q,q+into*6.,into,spec,deck);
            assert(hit && hit.surface->kind==PartKind::Island);
            const auto length=Body::Outline(spec,.31).reach[0];
            // Project the two actual curb corners onto the cross axis.
            const auto g=Gradient(q,deck);
            const double vertical=1./std::sqrt(1.+g.dot(g));
            const double right=std::hypot(1.,g.dot(f))*vertical;
            const double z=g.dot(into)>0 ? .31 : -.058;
            const double face=ServiceBay::IslandFace*right-z*g.dot(into)*vertical;
            assert(std::abs((6.-hit.depth)+length-face)<.001);
            Point outward;
            const auto edge=q+into*face;
            assert(std::abs(Clearance(DrivingRoad(edge,deck),edge,outward))<.001);
            assert(outward.dot(into)>.999);
            const auto bed=site.PumpFrame(deck).Map(0,side*ServiceBay::PlinthAxis,.126);
            assert(Clearance(DrivingRoad(bed,deck),bed,outward)<-.49);
            const auto at=site.Fence((ServiceBay::Divider+4.2)*side);
            const auto drums=Find(at,at-f*(side*6.),f*(-side),spec,deck);
            assert(drums && drums.surface->kind==PartKind::Barrel);
            ++bays;
        }
    }
    for(bool police:{false,true})
    for(const auto& place:police ? PolicePosts : Hideouts)
    {
        auto road=Nearest(MapPosition(place.x,place.y));
        const auto* drive=DrivewayAt(*road.segment);
        assert(drive);
        const auto f=drive->forward,n=f.normal();
        const auto kerb=drive->origin+n*(road.halfWidth+drive->depth);
        for(int id=0;id<CarCount;++id)
        {
            Chassis spec{id,police};
            const auto start=kerb-n*4.;
            const auto end=kerb+n*2.;
            const auto stop=Find(start,end,n,spec,road.main());
            assert(stop && stop.surface->kind==PartKind::Curb);
            const double expect=Body::Outline(spec,.234).reach[0]+.135;
            assert(std::abs(stop.depth-2.-expect)<.115);
            assert(!Find(start,start+n*1.,n,spec,road.main()));
            ++aprons;
        }
    }
    std::printf("Entrances PASS: %d drive-through checks and %d garage approaches\n",bays,aprons);
}
int main()
{
    std::setvbuf(stdout,nullptr,_IONBF,0);
    ShapesAndSweep();
    SpansAndJunctions();
    CoastMerge();
    Stations();
}
