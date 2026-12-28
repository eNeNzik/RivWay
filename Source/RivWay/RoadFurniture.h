#pragma once
#include "IslandTowns.h"
#include "PadLayout.h"
#include "Pavement.h"
#include <unordered_map>

namespace RivWay::Street
{
// All offsets follow Unreal axes X, Y and Z for travel, right shoulder
// and height in metres. A second approach is another Lane, not a mirror
// of the sign. Text stays readable from both directions of travel.
inline int Shoulder(const Lane& lane) { return (lane.edge&1) ? -1 : 1; }
inline Lane Facing(const Segment& s,int side)
{
    return {int(&s-Roads().data())*2+(side<0),s.length*.5};
}

struct District
{
    Prefab name;
    Point centre;
    double width,depth;
    bool Contains(Point xy) const
    {
        const auto d=Plan(xy)-centre;
        return d.x*d.x/(width*width)+d.y*d.y/(depth*depth)<1.;
    }
};

inline constexpr District Signs[]={
    {Prefab::GuideLake,{421,151},117,89},
    {Prefab::GuideCape,{84,500},59,53},
    {Prefab::GuidePass,{373,351},124,108},
    {Prefab::GuideHighway,{960,552},40,97},
    {Prefab::GuideHarbour,{755,690},120,68},
    {Prefab::GuideValley,{851,404},87,80},
    {Prefab::GuideForest,{519,639},101,89},
    {Prefab::GuideCanyon,{647,250},110,95},
    {Prefab::GuideTown,{1088,196},101,78}
};
inline Point PoleSocket(const Placement& pole,int wire)
{
    return pole.position+Point{-std::sin(pole.heading),std::cos(pole.heading)}*(wire*1.68);
}

struct Survey
{
    // Separate passes give junctions and directions first choice of space,
    // before poles, lamps, street furniture and small verge reflectors.
    std::vector<Placement> items;
    struct Space { Point p; double radius,z; };
    std::unordered_map<int,std::vector<Space>> reserved;
    static int Cell(double v) { return int(std::floor(v/28.)); }

    bool Clear(Point p,double z,double r) const
    {
        const int x=Cell(p.x),y=Cell(p.y);
        for(int i=y-1;i<=y+1;++i) for(int j=x-1;j<=x+1;++j)
        {
            const auto bin=reserved.find(i*4096+j);
            if(bin==reserved.end()) continue;
            for(const auto& area:bin->second)
            {
                if(std::abs(area.z-z)>7.) continue;
                const auto d=area.p-p;
                if(d.dot(d)<(r+area.radius)*(r+area.radius)) return false;
            }
        }
        return true;
    }
    void Add(const Placement& p,double clearance)
    {
        items.push_back(p);
        reserved[Cell(p.position.y)*4096+Cell(p.position.x)].push_back({p.position,clearance,p.height});
    }

    bool Foot(const Lane& lane,Prefab type,double offset,double room,Placement& result) const
    {
        const auto& s=lane.Road();
        const int side=Shoulder(lane);
        const bool deck=s.bridge();
        const bool board=type>=Prefab::BoardFuel && type<=Prefab::BoardPolice;
        if(s.tunnel() || s.carriageway() || (deck && !board)) return false;
        // Some service entries are immediately beyond a flyover. Bolt the
        // approach sign to the concrete parapet instead of hanging in air.
        if(deck) offset=0.;
        if(const auto* bay=ServiceAt(s); bay && bay->side==side) return false;
        if(const auto* drive=DrivewayAt(s); drive && drive->side==side) return false;
        const double t=side==1 ? lane.offset/s.length : 1-lane.offset/s.length;
        const auto& edge=EdgeOf(s,side);
        if(edge.kind==Margin::Kind::Cliff && (type==Prefab::LinePole || type==Prefab::ConeCluster)) return false;
        if(edge.kind==Margin::Kind::Walk && type==Prefab::ReflectorPost) return false;
        // Tourist boards straddle twin posts 2.40 m apart. On a steep
        // slope move the site along the road before burying the uphill foot.
        const bool guide=type>=Prefab::GuideLake && type<=Prefab::GuideTown;
        if(edge.Natural() && guide && edge.Rise(t)>1.4) return false;
        if(edge.Natural() && !deck) offset=std::min(offset,guide ? 2.78 : type==Prefab::LinePole ? 2.6 : 1.27);
        const double shoulder=edge.Run(t);
        const Point p=lane.At(s.startWidth+(s.endWidth-s.startWidth)*t+shoulder+offset);
        const auto road=Nearest(p);
        const auto other=Nearest(p,s.route);
        if(road.segment->route!=s.route || road.distance<road.halfWidth+offset+shoulder-.23 ||
           other.distance<other.halfWidth+room+1. || WithinSite(p,room) ||
           TownPlan::Settlements().Occupied(p,std::min(room,2.4))) return false;
        const double z=edge.Natural() ? BankSurface(s,side,p).height :
            Surface(p,s.main())+(deck ? .43 : edge.Height(t,offset));
        if(!Clear(p,z,room)) return false;
        // Plant upright signposts on cambers. Furniture with a wide base
        // follows the running gradient so the stairs and cones stay seated.
        Point tilt{};
        if(type==Prefab::BusShelter || type==Prefab::ConeCluster || type==Prefab::CrashDrum)
            tilt=Gradient(p,s.main());
        result={type,p,z,type==Prefab::WindCone ? .314159 : lane.Dir().heading(),tilt};
        return true;
    }
    bool Stand(const Lane& lane,Prefab type,double offset=1.44,double room=3.6)
    {
        Placement p{};
        if(!Foot(lane,type,offset,room,p)) return false;
        Add(p,room);
        return true;
    }
    bool Approach(Lane destination,Prefab type,double distance,double offset,double room)
    {
        for(double shift:{0.,11.,-11.,26.,44.,72.,99.,128.})
        {
            Lane lane=destination.Ahead(-distance-shift);
            if(lane.Road().route!=destination.Road().route) continue;
            if(Stand(lane,type,offset,room)) return true;
        }
        return false;
    }

    void Arrows()
    {
        using enum Prefab;
        for(int side:{-1,1})
        {
            const Point p=CityHub+Point{46.,SharedDeckHalf+.335}*side;
            Add({side<0 ? GantryWest : GantryEast,p,Surface(p,true),side<0 ? Pi : 0.},5.9);
        }
        for(bool patrol:{false,true}) for(const auto& site:Roadside(patrol))
        {
            if(patrol && site.bay) continue;
            const auto kind=site.bay ? BoardFuel : patrol ? BoardPolice : BoardDepot;
            Lane arrival=site.lane;
            for(int i=0;i<2;++i)
            {
                Approach(arrival,kind,site.bay ? 158. : 93.,1.61,6.8);
                arrival.Reverse();
            }
        }
        for(const auto& s:Roads()) for(int side:{-1,1})
        {
            const Lane lane=Facing(s,side);
            const Point start=side<0 ? s.b : s.a,end=side<0 ? s.a : s.b;
            if(!s.tunnel() && lane.Ahead(s.length*.54).Road().tunnel())
            {
                // Some portals are less than 60 m past a roundabout.
                // Keep the warning on the actual exit, ahead of the bore.
                for(double lead:{107.,82.,63.,51.,38.,28.,20.,15.})
                {
                    const Lane prior=lane.Ahead(-lead);
                    if(prior.Road().route==s.route && Stand(prior,CautionTunnel,1.46,3.7)) break;
                }
            }
            if(!s.bridge() && lane.Ahead(s.length*.54).Road().bridge())
                Approach(lane,CautionNarrow,108.,1.46,4.9);
            if(lane.Options().size()>=2)
            {
                bool through=false,priority=false;
                for(int branch:lane.Options())
                {
                    const auto& other=Lane{branch}.Road();
                    through|=other.route==s.route;
                    priority|=other.main() || other.kind==RoadKind::Circle;
                }
                if(!s.main() && s.kind!=RoadKind::Circle && (!through || priority))
                    Approach(lane,priority ? SignYield : SignStop,19.,1.32,3.46);
                else if(s.kind==RoadKind::Ramp || s.carriageway())
                    Approach(lane,CautionMerge,74.,1.42,5.1);
                else
                    Approach(lane,CautionCrossing,79.,1.44,5.1);
            }
            if(s.kind==RoadKind::Ramp || s.kind==RoadKind::Circle || s.carriageway()) continue;
            for(const auto& zone:Signs)
            {
                if(zone.Contains(start) || !zone.Contains(end)) continue;
                Approach(lane,zone.name,48.,3.014,7.1);
            }
        }
    }

    void Illumination()
    {
        int i=0;
        for(const auto& s:Roads())
        {
            ++i;
            const Point centre=(s.a+s.b)*.5;
            const bool raised=s.bridge() && (centre-CityHub).length()<650;
            if(raised && i%3==0)
            {
                const int layer=DeckRise(centre)>4 ? int(s.main()) : -1;
                if(Nearest(centre,s.route,false,layer).distance<26) continue;
                for(int side:{-1,1})
                {
                    JunctionEdges(s,side,[&](Point a,Point b) {
                        if((a-b).length()<7.) return;
                        const Point p=(a+b)*.5;
                        const double z=Surface(p,s.main());
                        if(Clear(p,z,2.9))
                            Add({Prefab::HighLamp,p,z,(s.dir*side).heading()},2.9);
                    });
                }
                continue;
            }
            if(s.bridge() || s.tunnel()) continue;
            const auto* area=TownPlan::Neighbourhood(centre);
            const bool mainStreet=TownPlan::BuiltUp(centre);
            if(mainStreet || (area && area->kind==TownPlan::Kind::Peak))
            {
                if(i%3==0) Stand(Facing(s,i%2 ? -1 : 1),mainStreet ? Prefab::StreetLamp : Prefab::FootLamp,1.43,2.72);
                if(!mainStreet) continue;
                if(i%13==0) Stand(Facing(s,i%2 ? 1 : -1),Prefab::Hydrant,1.038,1.53);
                if(i%36==1) Stand(Facing(s,s.route!=0 && i%5<3 ? 1 : -1),Prefab::BusShelter,2.23,5.73);
                if(i%11==0 && area->kind==TownPlan::Kind::Port)
                    Stand(Facing(s,1),Prefab::FootLamp,1.85,2.59);
            }
            else if(s.main() && i%4==1)
            {
                const auto near=Nearest(centre,s.route).distance;
                if(near>25 && near<136) Stand(Facing(s,i%8<4 ? -1 : 1),Prefab::StreetLamp,1.57,3.3);
            }
        }
    }

    bool Connect(const Placement& first,const Placement& last,int route)
    {
        const Point step=last.position-first.position;
        const double d=step.length(),dz=last.height-first.height;
        if(d>82. || d<31. || std::abs(dz)>.212*d || std::cos(first.heading-last.heading)<.953) return false;
        // A span may follow a graded bend but never cut a building, a
        // junction, the pavement of a hairpin, or a high terrain crest.
        for(int i=1;i<10;++i)
        {
            const double t=i*.1;
            const auto p=first.position+step*t;
            const auto under=Nearest(p);
            if(under.segment->route!=route || under.distance<under.halfWidth+MarginAt(under,p)+.51 ||
               WithinSite(p,2.15) || TownPlan::Settlements().Occupied(p,1.97)) return false;
            const double low=first.height+10.4+dz*t-4.8*t*(1-t)*d/60.;
            const auto& edge=EdgeOf(*under.segment,(p-under.centre).dot(under.dir.normal())>0 ? 1 : -1);
            if(edge.kind==Margin::Kind::Cliff ||
               low<std::max(Ground(p),Surface(p,under.main()))+6.14) return false;
        }
        for(int i=-1;i<=1;++i)
        {
            const auto a=PoleSocket(first,i),b=PoleSocket(last,i);
            const auto dir=b-a;
            const double length=dir.length();
            // Local -30 and +30 are the two ferrules on SM_WireRun.
            // Stretch along the 3D chord, preserve the wire's true diameter.
            items.push_back({Prefab::WireRun,(a+b)*.5,first.height+10.4+dz*.5,dir.heading(),
                dir*(dz/dir.dot(dir)),std::hypot(length,dz)/60.,1.,length/60.,first.position,first.height});
        }
        return true;
    }

    void Lines()
    {
        int route=-1;
        double run=0.;
        bool candidate=false,installed=false;
        Placement last{};
        for(const auto& s:Roads())
        {
            if(route!=s.route) { route=s.route; candidate=false; run=0.; }
            const auto p=(s.a+s.b)*.5;
            const auto* area=TownPlan::Neighbourhood(p);
            if(s.bridge() || s.tunnel() || s.kind==RoadKind::Ramp || s.kind==RoadKind::Circle ||
               s.kind==RoadKind::Pass || s.carriageway() || TownPlan::BuiltUp(p) ||
               (!area && s.route!=0 && std::sin(p.x*.0017+p.y*.004)<.07))
            {
                candidate=false;
                continue;
            }
            run+=s.length;
            if(run<54.) continue;
            const int side=(route%2) ? 1 : -1;
            Placement pole{};
            if(!Foot(Facing(s,side),Prefab::LinePole,2.823,5.316,pole))
            {
                if(run>79.) candidate=false;
                continue;
            }
            run=0.;
            if(candidate && Connect(last,pole,route))
            {
                if(!installed) Add(last,5.316);
                Add(pole,5.316);
                installed=true;
            }
            else installed=false;
            last=pole;
            candidate=true;
        }
    }

    void Warning()
    {
        using enum Prefab;
        int i=0;
        double since[2]={};
        for(const auto& s:Roads())
        {
            ++i;
            const Point p=(s.a+s.b)*.5;
            const bool town=TownPlan::BuiltUp(p);
            const bool pass=s.kind==RoadKind::Pass;
            const bool coast=s.route==0;
            if(s.bridge() || s.tunnel() || s.carriageway()) continue;
            if(s.kind==RoadKind::Ramp || s.kind==RoadKind::Circle)
            {
                if(i%11==0) Stand(Facing(s,i%2 ? -1 : 1),CautionMerge,1.53,5.6);
                continue;
            }
            for(int side:{-1,1})
            {
                const Lane here=Facing(s,side);
                const double bend=(s.rightJoin-s.leftJoin).dot(s.dir)*side;
                if(i%3==0 && bend>.021 && Nearest(p,s.route).distance>24)
                    Stand(here,BendPanel,1.148,2.791);
                if(i%62==(side>0 ? 5 : 36) || (town && i%22==(side>0 ? 8 : 19)))
                    Stand(here,town ? Limit50 : s.main() && !pass ? Limit110 : Limit80,1.592,5.687);
                double& prev=since[side>0];
                prev+=s.length;
                if(prev<154. || i%2!=0) continue;
                const auto far=here.Ahead(127.);
                if(far.Road().route!=s.route) continue;
                const auto turn=here.Dir().normal().dot(far.Dir());
                const double drop=Surface(p,s.main())-Surface(far.Centre(),s.main());
                Prefab message=Count;
                if(std::abs(turn)>.408 && std::abs(here.Dir().normal().dot(here.Ahead(238).Dir()))<.26)
                    message=CautionCurves;
                else if(std::abs(turn)>.394) message=turn>.0 ? CautionRight : CautionLeft;
                else if(drop>12.7) message=CautionDrop;
                else if(pass && prev>371.) message=CautionRockfall;
                else if(coast && prev>529.) message=CautionSlippery;
                else if(!town && !s.main() && prev>811.) message=CautionAnimals;
                if(message!=Count && Stand(here,message,1.58,5.13)) prev=0.;
            }
        }
    }

    void Details()
    {
        using enum Prefab;
        int i=0;
        for(const auto& s:Roads())
        {
            ++i;
            const Point p=(s.a+s.b)*.5;
            const int layer=DeckRise(p)>4 ? int(s.main()) : -1;
            if(Nearest(p,s.route,false,layer).distance<21.15) continue;
            if(i%2==1 && !s.carriageway() && s.kind!=RoadKind::Circle && s.kind!=RoadKind::Ramp)
            {
                const Point q=p+s.dir*(s.length*.384);
                items.push_back({RoadStud,q,Pavement::Height(q,s.main())+.002,s.dir.heading(),
                                 Pavement::Grade(q,s.main()),.95,.95,.49});
            }
            if(s.bridge() || s.tunnel()) continue;
            if(i%103==0) Stand(Facing(s,i%2 ? -1 : 1),Hotline,1.58,3.91);
            if(i%49==0 && s.route==0) Stand(Facing(s,1),WindCone,1.92,5.73);
            if(i%127==0 && s.route!=0) Stand(Facing(s,i%2 ? -1 : 1),ConeCluster,1.39,3.32);
            if(i%4==0 && !TownPlan::BuiltUp(p)) for(int side:{-1,1})
                Stand(Facing(s,side),ReflectorPost,.857,1.53);
        }
        for(const auto& bay:ServiceBays()) for(int side:{-1,1})
        {
            const auto p=bay.Fence((ServiceBay::Divider-ServiceBay::DrumOffset)*side);
            const bool upper=Nearest(bay.origin).main();
            // Keep the vertical axes of the barrels over their individual
            // footprints. Their rubber feet extend into the cambered slab.
            items.push_back({CrashDrum,p,Pavement::Height(p,upper),
                             (bay.forward*(-side)).heading()});
        }
    }

    Survey()
    {
        items.reserve(27000);
        Arrows();
        Illumination();
        Lines();
        Warning();
        Details();
    }
};
inline const std::vector<Placement>& Components()
{
    // The temporary reservation grid is released after the survey.
    static const std::vector<Placement> plan=Survey().items;
    return plan;
}

// Small planting exclusions are independent of the larger sight lines
// reserved for other signs. Index these by the same road pieces as Bank.
inline bool CanPlant(const Segment& s,Point point,double size)
{
    struct Footprint { Point p; double radius; };
    static const auto footprints=[] {
        std::vector<std::vector<Footprint>> bins(Roads().size());
        for(const auto& p:Components())
        {
            using enum Prefab;
            if(p.model==WireRun || p.model==RoadStud || p.model==HighLamp || p.model==CrashDrum) continue;
            const auto* road=Nearest(p.position).segment;
            const auto slot=road-Roads().data();
            double radius=p.model==BusShelter ? 3.66 : p.model==ConeCluster ? 2.51 :
                          p.model>=GuideLake ? 1.72 : p.model==Hotline ? .66 :
                          p.model==ReflectorPost ? .251 : .436;
            for(int i=std::max(0,int(slot)-1);i<=std::min(int(slot)+1,int(bins.size())-1);++i)
                bins[i].push_back({p.position,radius});
        }
        return bins;
    }();
    for(const auto& lot:footprints[&s-Roads().data()])
    {
        const auto d=point-lot.p;
        if(d.dot(d)<(size+lot.radius)*(size+lot.radius)) return false;
    }
    return true;
}
}
