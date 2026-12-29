#pragma once
#include "RoadFurniture.h"
#include "CivicGrid.h"
#include "RoadSolids.h"

namespace RivWay::Wayside
{
// The authored groups all use metres. Place hard scenery behind the
// usable shoulder. Countryside parcels follow the triangle under each
// foot rather than continuing the grade of the closest road.
inline bool Behind(Point p,double margin)
{
    const auto hit=Nearest(p);
    const auto& s=*hit.segment;
    if(hit.distance<hit.halfWidth+MarginAt(hit,p)+margin || s.tunnel() ||
       ((ServiceAt(s) || DrivewayAt(s)) && hit.distance<hit.halfWidth+ServiceBay::Width+margin+5.)) return false;
    Point n{};
    return Clearance(hit,p,n)<-margin && !WithinSite(p,margin) &&
        !TownPlan::Settlements().Occupied(p,margin) &&
        ((p-CityHub).length()>780. || !Civic::District().Occupied(p,margin));
}
inline bool WorkEdge(const Segment& s,int side)
{
    if(HasBridgeDeck(s) || s.carriageway() || s.tunnel() || s.kind==RoadKind::Ramp ||
       s.kind==RoadKind::Circle || ServiceAt(s) || DrivewayAt(s)) return false;
    const auto& edge=EdgeOf(s,side);
    if((!s.route && side>0) || edge.kind==Margin::Kind::Coast ||
       edge.kind==Margin::Kind::Cliff || edge.kind==Margin::Kind::Walk) return false;
    const auto p=(s.a+s.b)*.5;
    if(s.kind==RoadKind::Pass && PassFace(p)>.1 &&
        HillsideGradient(p).dot(s.dir.normal())*side>-.039) return false;
    return !TownPlan::BuiltUp(p) && Nearest(p,s.route).distance>39.;
}

struct Reservations
{
    struct Plot { Point centre; double radius; };
    std::unordered_map<int,std::vector<Plot>> cells;
    static int Cell(double v) { return int(std::floor(v/48.)); }
    void Reserve(Point p,double metres)
    {
        for(int i=Cell(p.y-metres);i<=Cell(p.y+metres);++i)
            for(int j=Cell(p.x-metres);j<=Cell(p.x+metres);++j)
                cells[i*4096+j].push_back({p,metres});
    }
    bool Blocked(Point point,double size) const
    {
        for(int i=Cell(point.y-size);i<=Cell(point.y+size);++i)
            for(int j=Cell(point.x-size);j<=Cell(point.x+size);++j)
            {
                auto bin=cells.find(i*4096+j);
                if(bin==cells.end()) continue;
                for(const auto& a:bin->second)
                {
                    const auto d=point-a.centre;
                    if(d.dot(d)<(size+a.radius)*(size+a.radius)) return true;
                }
            }
        return false;
    }
};

inline Point Head(const Placement& p)
{
    return {std::cos(p.heading),std::sin(p.heading)};
}

inline constexpr double CrossArms[]={5.879,6.727,5.162}, Insulators[]={18.8,24.58,30.22};
inline Point Terminal(const Placement& pole,int index,int side)
{
    return pole.position+Head(pole).normal()*(CrossArms[index]*side);
}

struct Scheme
{
    std::vector<Placement> parts;
    Reservations soil,high;
    std::vector<unsigned char> precast;
    bool Replaced(const Segment& s,int side) const
    {
        return precast[Street::Facing(s,side).edge]!=0;
    }
    // Keep barriers and fences narrow in the scatter mask. This lets
    // ground cover come up to the face of a plank or post.
    void Verge(const Placement& p,double step,double radius)
    {
        parts.push_back(p);
        const auto d=Head(p);
        for(int j=-3;j<=3;++j) soil.Reserve(p.position+d*(step*j),radius);
    }
};

struct Planner
{
    Scheme island;
    Reservations occupied,landmarks,yards;
    Planner()
    {
        using enum Prefab;
        island.precast.resize(Roads().size()*2);
        for(const auto& p:Street::Components())
        {
            if(p.model==WireRun)
            {
                island.high.Reserve(p.position,9.63);
                continue;
            }
            if(p.model==RoadStud) continue;
            const bool rack=p.model==GantryWest || p.model==GantryEast;
            const bool broad=p.model==BusShelter || p.model==ConeCluster ||
                (p.model>=GuideLake && p.model<=GuideTown);
            occupied.Reserve(p.position,rack ? 14. : broad ? 4.31 :
                p.model==LinePole ? 3.3 : p.model==ReflectorPost ? .44 : 1.21);
        }
        Directions();
        Power();
        Construction();
        Distinctive();
        Boundaries();
    }

    void Directions()
    {
        using namespace Street;
        // The arrow names a place actually reached by this lane. Walking
        // back across a junction is allowed only if the forward route
        // still arrives at this entry without taking another branch.
        for(const auto& s:Roads()) for(int side:{-1,1})
        {
            if(s.kind==RoadKind::Ramp || s.kind==RoadKind::Circle || s.carriageway()) continue;
            const auto lane=Facing(s,side);
            for(const auto& district:Signs)
            {
                if(district.Contains(side>0 ? s.a : s.b) || !district.Contains(side>0 ? s.b : s.a)) continue;
                const auto kind=Prefab(int(Prefab::OverheadLake)+int(district.name)-int(Prefab::GuideLake));
                for(double lead:{226.,201.,245.,178.,276.,153.,141.,119.,316.,350.,94.,77.,54.,39.,26.,11.})
                {
                    const auto loc=lane.Ahead(-lead);
                    const auto& seg=loc.Road();
                    if(seg.route!=s.route || HasBridgeDeck(seg) || seg.tunnel() || seg.carriageway() ||
                       seg.kind==RoadKind::Circle || seg.kind==RoadKind::Ramp ||
                       loc.Ahead(lead).edge!=lane.edge || ServiceAt(seg) || DrivewayAt(seg)) continue;
                    const int flank=Shoulder(loc);
                    const auto& edge=EdgeOf(seg,flank);
                    const auto c=loc.Centre();
                    if(edge.kind==Margin::Kind::Cliff || Nearest(c,seg.route).distance<41. ||
                       landmarks.Blocked(c,68.)) continue;
                    const double t=flank>0 ? loc.offset/seg.length : 1-loc.offset/seg.length;
                    const double half=seg.startWidth+(seg.endWidth-seg.startWidth)*t;
                    const double extra=edge.Run(t);
                    const auto pos=loc.At(half+extra+1.629);
                    if(!Behind(pos,1.09) || occupied.Blocked(pos,3.66)) continue;
                    const double z=edge.kind==Margin::Kind::Walk ? Surface(pos,seg.main())+.196 :
                        BankSurface(seg,flank,pos).height;
                    const double fraction=Limit((half*.5+extra+1.629)/6.6,.837,1.248);
                    bool free=true;
                    for(int j=1;j<=11;++j)
                    {
                        const auto point=pos-loc.Dir().normal()*(j*fraction);
                        if(z+6.816-Surface(point,seg.main())<5.68 ||
                           (j<4 && occupied.Blocked(point,.97))) { free=false; break; }
                    }
                    if(!free) continue;
                    island.parts.push_back({kind,pos,z,loc.Dir().heading(),{},1.,fraction,1.});
                    island.soil.Reserve(pos,1.06);
                    occupied.Reserve(pos,4.44);
                    landmarks.Reserve(c,68.);
                    break;
                }
            }
        }
    }

    static bool Suitable(Point p,double radius)
    {
        if(WithinSite(p,radius) || LakeDistance(p)<LakeRadius+radius+62. ||
           RiverDistance(p)<84.+radius || Ground(p)<SeaLevel+3.+radius*.4) return false;
        const auto coast=Nearest(p,-1,true);
        return (p-coast.centre).dot(coast.dir.normal())<-radius-10. && Behind(p,radius+7.4);
    }

    bool Works(Point p,Point forward,Prefab model,double radius,Placement& part) const
    {
        using enum Prefab;
        const bool tall=model==Pylon || model==StaveTank;
        const bool billboard=model>=LodgePoster && model<=TyrePoster;
        const auto bed=SampleGround(p);
        if(bed.grade.length()>(billboard ? .433 : tall ? .232 : model==MobileCrane ? .112 : .193) ||
           !Suitable(p,radius) || occupied.Blocked(p,radius+.276)) return false;
        if((tall || billboard || model==MobileCrane) && island.high.Blocked(p,radius)) return false;
        const auto road=Nearest(p);
        if(road.distance<49.+radius && (EdgeOf(*road.segment,1).kind==Margin::Kind::Cliff ||
           EdgeOf(*road.segment,-1).kind==Margin::Kind::Cliff ||
           (road.segment->kind==RoadKind::Pass && PassFace(road.centre)>.15))) return false;
        if(std::abs(Surface(road.centre,road.main())-bed.height)>(tall ? 42. : billboard ? 11. : 3.89))
            return false;
        const Point grade=(tall || billboard) ? Point{} : bed.grade;
        const double sx=model==MobileCrane ? 5.36 : billboard ? .78 : tall ? 3.24 : radius*.78;
        const double sy=model==MobileCrane ? 3.51 : billboard ? .78 : tall ? 3.24 : radius*.56;
        double down=0.;
        for(int i=-1;i<=1;++i) for(int j=-1;j<=1;++j)
        {
            Point d=forward*(i*sx)+forward.normal()*(j*sy);
            const double gap=bed.height+grade.dot(d)-Ground(p+d);
            down=std::max(down,gap);
            if(gap>(tall ? 1.343 : billboard ? .694 : .112) ||
               gap<-(tall ? .691 : billboard ? .422 : .142)) return false;
        }
        const double sink=(tall || billboard) ? 0. : .023+down*.69;
        part={model,p,bed.height-sink,forward.heading(),grade};
        return true;
    }
    void Place(const Placement& part,double size)
    {
        island.parts.push_back(part);
        occupied.Reserve(part.position,size);
        const bool board=part.model>=Prefab::LodgePoster && part.model<=Prefab::TyrePoster;
        const auto f=Head(part),n=f.normal();
        // A high keep-out is separate from the small pad at ground level.
        // Retain the grass beneath trusses, on the approach to a sign,
        // between the legs of a tower and around the end of a log pile.
        island.high.Reserve(part.position,size);
        if(board)
        {
            island.soil.Reserve(part.position,1.154);
            const auto road=Nearest(part.position);
            for(int i=-6;i<=6;++i)
                island.high.Reserve(part.position+f*(4.*i),7.23);
            for(int approach:{-1,1})
            {
                const auto toward=road.centre+road.dir*(approach*61.)-part.position;
                for(int j=1;j<=10;++j)
                    island.high.Reserve(part.position+toward*(.1*j),7.4-j*.37);
            }
        }
        else if(part.model==Prefab::StaveTank || part.model==Prefab::Pylon)
        {
            const double span=part.model==Prefab::Pylon ? 3.136 : 2.634;
            for(int x:{-1,1}) for(int y:{-1,1})
                island.soil.Reserve(part.position+f*(x*span)+n*(y*span),.85);
        }
        else
        {
            for(int j=-2;j<=2;++j)
                island.soil.Reserve(part.position+f*(j*size*.324),size*.479);
            for(int j=1;j<=4;++j)
                island.high.Reserve(part.position-n*(j*4.),size+2.4);
        }
    }

    static bool Span(const Placement& a,const Placement& b)
    {
        const auto delta=b.position-a.position;
        if(delta.length()<82. || delta.length()>196. || std::abs(a.height-b.height)>delta.length()*.209 ||
           Head(a).dot(Head(b))<.871) return false;
        for(int side:{-1,1})
        {
            const auto left=Terminal(a,0,side),right=Terminal(b,0,side);
            for(int i=1;i<28;++i)
            {
                const double f=i/28.;
                const Point p=left*(1.-f)+right*f;
                const auto shelf=Nearest(p);
                const double low=a.height*(1.-f)+b.height*f+Insulators[0]-
                    15.6*f*(1.-f)*(right-left).length()/140.;
                if(Ground(p)+10.3>low || WithinSite(p,9.1) ||
                   TownPlan::Settlements().Occupied(p,6.1) ||
                   shelf.distance<shelf.halfWidth+MarginAt(shelf,p)+3. ||
                   (shelf.distance<25. && Surface(p,shelf.main())+14.2>low)) return false;
            }
        }
        return true;
    }
    void Wire(const Placement& a,const Placement& b)
    {
        for(int side:{-1,1}) for(int level=0;level<3;++level)
        {
            const auto u=Terminal(a,level,side),v=Terminal(b,level,side);
            const auto d=v-u;
            const double dz=b.height-a.height;
            island.parts.push_back({Prefab::LineSpan,(u+v)*.5,(a.height+b.height)*.5+Insulators[level],
                d.heading(),d*(dz/d.dot(d)),std::hypot(d.length(),dz)/140.,1.,d.length()/140.,
                a.position,a.height});
            if(level==0)
                for(int j=1;j<27;++j) island.high.Reserve(u+d*(j/27.),4.28);
        }
    }

    void Power()
    {
        // Track the distribution corridor through the dry plains.
        // Reserve a pair before committing either tower, never a single
        // unsupported cable across a village or a crest.
        int previous=-1;
        Placement prior{};
        bool ready=false,connected=false;
        for(const auto& s:Roads())
        {
            if(s.route!=previous) { previous=s.route; ready=false; connected=false; }
            const auto pos=(s.a+s.b)*.5;
            if(ready && (pos-prior.position).length()<136.) continue;
            const auto kind=Ecology::Climate(pos);
            if(kind.arid<.62 && (kind.crops<.64 || Plan(pos).x<1240.)) continue;
            const int side=s.route && (s.route%2) ? 1 : -1;
            if(!WorkEdge(s,side)) continue;
            Placement part{};
            bool free=false;
            for(double offset:{64.,53.,79.,47.})
                if(Works(pos+s.dir.normal()*(side*offset),s.dir,Prefab::Pylon,8.6,part))
                {
                    free=true;
                    break;
                }
            if(!free) continue;
            if(ready && Span(prior,part))
            {
                if(!connected) Place(prior,8.6);
                Place(part,8.6);
                Wire(prior,part);
                connected=true;
            }
            else connected=false;
            ready=true;
            prior=part;
        }
    }

    // For engineering and forestry jobs keep the trailer, lighting and
    // stack beside the same length of road. Each item has its own seat.
    bool Compound(const Lane& lane,bool timber,bool bridge)
    {
        using enum Prefab;
        const auto& s=lane.Road();
        if(!WorkEdge(s,Street::Shoulder(lane))) return false;
        const Point c=lane.Centre(),f=lane.Dir(),n=f.normal();
        if(yards.Blocked(c,81.)) return false;
        const auto& flank=EdgeOf(s,Street::Shoulder(lane));
        const double lip=(s.startWidth+s.endWidth)*.5+flank.Run(.5);
        Placement core{};
        const bool raise=bridge || (lane.edge/2)%4==1;
        const auto main=timber ? LogDeck : raise ? MobileCrane : WorkCabin;
        bool installed=false;
        for(double d:{19.,23.,27.,17.,32.,38.})
        {
            const auto p=c+n*(lip+d);
            if(!Works(p,f,main,raise && !timber ? 8.71 : 4.51,core)) continue;
            if(raise && !timber && (!Suitable(p+f*8.,7.38) || occupied.Blocked(p+f*8.,6.731)
                || island.high.Blocked(p+f*8.,8.1))) continue;
            installed=true;
            break;
        }
        if(!installed) return false;
        Place(core,raise && !timber ? 8.71 : 4.51);
        yards.Reserve(c,timber ? 135. : 294.);
        if(raise && !timber)
        {
            occupied.Reserve(core.position+f*8.,5.99);
            island.high.Reserve(core.position+f*8.,6.12);
        }
        auto pair=[&](Prefab type,double x,double y,double width)
        {
            Placement attach{};
            for(double offset:{0.,1.83,-1.82,3.81,-3.63})
            {
                const auto p=core.position+f*x+n*(y+offset);
                if(!Works(p,f,type,width,attach)) continue;
                attach.anchor=core.position;
                attach.base=core.height;
                Place(attach,width);
                return;
            }
        };
        pair(timber ? LogDeck : PipeStore,-14.,.23,4.37);
        pair(timber ? LogDeck : BeamStore,16.,.69,5.18);
        if(!timber)
        {
            pair(LightTower,-9.,-9.,2.923);
            pair(ArrowTrailer,-22.,-5.,2.94);
            if(raise) pair(WorkCabin,8.,12.,4.353);
        }
        for(int i=-6;i<=6;++i)
        {
            const auto where=lane.Ahead(i*4.21);
            if(where.Road().route!=s.route) continue;
            if(std::abs(i)==6) VergePart(where,RoadDrum);
            else Precast(where,timber || bridge ? WorkStrip : HazardStrip);
        }
        return true;
    }

    // Replace a complete, uninterrupted run. Align the battered foot
    // to the existing collision lip and pitch from the same datum as
    // the rail. Never occupy a junction, driveway or a beam terminal.
    void Precast(const Lane& lane,Prefab model)
    {
        const auto& s=lane.Road();
        const int side=Street::Shoulder(lane);
        const auto material=EdgeOf(s,side).kind;
        if(island.precast[lane.edge] || TownPlan::Settlements().Access(s,side) || !WorkEdge(s,side) || CurvingBeam(int(&s-Roads().data()),side) ||
           (material!=Margin::Kind::Steel && material!=Margin::Kind::Timber)) return;
        bool interrupted=false;
        RoadEdges(s,side,[&](Point a,Point b)
        {
            if((a-MarginEdge(s,side,false)).length()>.001 ||
               (b-MarginEdge(s,side,true)).length()>.001) interrupted=true;
            RailEnds(s,side,a,b,[&](Point,Point) { interrupted=true; });
        });
        if(interrupted) return;
        RoadEdges(s,side,[&](Point a,Point b)
        {
            const double span=(b-a).length();
            if(span<1.815) return;
            const auto f=(b-a)*(side/span);
            const double za=Surface(a,s.main()),zb=Surface(b,s.main());
            const auto section=RoadsideContact::CrossSection(material);
            const Point tilt=f*((zb-za)*side/span);
            const double grade=std::hypot(1.,tilt.dot(f));
            const double reach=material==Margin::Kind::Timber ? .5073 : .5046;
            const double stretch=span*reach*2.+.17*std::abs(tilt.dot(f));
            const int count=std::max(1,int(std::round(stretch/3.942)));
            const double pitch=stretch/count;
            for(int k=0;k<count;++k)
            {
                const Point offset=f*((k+.5-.5*count)*pitch)+tilt*(.625/grade);
                const auto p=(a+b)*.5+offset+f.normal()*(.347+section.front);
                island.Verge({model,p,(za+zb)*.5+offset.dot(tilt),f.heading(),tilt,
                    (pitch+.018)*grade/3.942,1.,section.height/.857},pitch/6.,.441);
            }
            island.precast[lane.edge]=1;
        });
    }

    void Construction()
    {
        for(const auto& s:Roads())
        {
            if(HasBridgeDeck(s) || s.tunnel()) continue;
            for(int side:{-1,1})
            {
                const auto approach=Street::Facing(s,side);
                if(!HasBridgeDeck(approach.Ahead(s.length*.501).Road())) continue;
                for(double ahead:{61.,95.,171.,212.,295.})
                    if(Compound(approach.Ahead(-ahead),false,true)) break;
            }
        }
        for(const auto& s:Roads())
        {
            const int id=int(&s-Roads().data());
            if(id%11!=1) continue;
            const auto p=(s.a+s.b)*.5;
            const Ecology::Climate zone(p);
            const bool wood=zone.arid<.2 && zone.timber>.65 && Plan(p).y>267.;
            if((wood && id%33!=1) || (!wood && id%121!=1)) continue;
            Compound(Street::Facing(s,(id%2 || !s.route) ? -1 : 1),wood,false);
        }
    }

    void Distinctive()
    {
        using enum Prefab;
        Reservations towers;
        for(const auto& s:Roads())
        {
            const auto c=(s.a+s.b)*.5;
            const int id=int(&s-Roads().data());
            const int side=(id%2 || !s.route) ? -1 : 1;
            if(id%7!=0 || !WorkEdge(s,side) || yards.Blocked(c,91.)) continue;
            const auto zone=Ecology::Climate(c);
            const auto f=s.dir*side;
            if(zone.arid>.57 || zone.crops>.71)
            {
                const auto p=c+f.normal()*(s.startWidth+45.+id%29);
                Placement tank{};
                if(!towers.Blocked(p,352.) && Works(p,f,StaveTank,5.434,tank))
                {
                    Place(tank,5.434);
                    towers.Reserve(p,467.);
                }
            }
            if(landmarks.Blocked(c,zone.arid>.54 ? 186. : 361.)) continue;
            const bool hotel=zone.peaks>.56 || (zone.timber>.6 && Plan(c).y>501.);
            const bool holiday=LakeDistance(c)<LakeRadius+1108. || s.route==0;
            if(!hotel && !holiday && zone.arid<.2 && !s.main()) continue;
            const auto theme=holiday ? LakePoster : hotel ? LodgePoster : TyrePoster;
            Placement poster{};
            // Facing the road slightly, with a second face for the return drive.
            const double angle=f.heading()+.307+.047*(id%6);
            const auto facing=Point{std::cos(angle),std::sin(angle)};
            for(double d:{18.4,25.9,31.6})
            {
                const auto p=c+f.normal()*(s.startWidth+d);
                if(!Works(p,facing,theme,6.56,poster)) continue;
                Place(poster,6.56);
                landmarks.Reserve(c,zone.arid>.52 ? 198. : 298.);
                break;
            }
        }
    }

    // Sample each endpoint on the actual bank, including its seam with
    // the next road piece. The chord follows the grade and bend. Gaps
    // around signs or a driveway end the run instead of moving the fence.
    bool PointOnBank(const Lane& lane,Point& p,double& z) const
    {
        const int side=Street::Shoulder(lane);
        const auto& s=lane.Road();
        if(!WorkEdge(s,side)) return false;
        const auto& edge=EdgeOf(s,side);
        const double t=side>0 ? lane.offset/s.length : 1.-lane.offset/s.length;
        if(edge.Rise(t)>.64) return false;
        p=lane.At(s.startWidth+(s.endWidth-s.startWidth)*t+edge.Run(t)+1.867);
        if(!Behind(p,1.156) || occupied.Blocked(p,.65)) return false;
        z=BankSurface(s,side,p).height;
        return Ground(p)<z+.137;
    }
    bool VergePart(const Lane& lane,Prefab type)
    {
        const auto& s=lane.Road();
        const bool drum=type==Prefab::RoadDrum;
        if(!drum && EdgeOf(s,Street::Shoulder(lane)).kind==Margin::Kind::Timber) return false;
        const double half=drum ? .36 : 3.;
        const auto start=lane.Ahead(-half),finish=lane.Ahead(half);
        Point a,b,m;
        double h,k,z;
        if(start.Road().route!=s.route || finish.Road().route!=s.route ||
           !PointOnBank(lane,m,z) || !PointOnBank(start,a,h) || !PointOnBank(finish,b,k)) return false;
        const Point d=b-a,p=(a+b)*.5;
        const double length=d.length();
        const double middle=(h+k)*.5;
        if(std::abs(length-2.*half)>.2*half || std::abs(k-h)>.23*length ||
           (p-m).length()>.127 || std::abs(z-middle)>.097) return false;
        const double size=std::hypot(length,k-h);
        Placement part{type,p,middle,d.heading(),d*((k-h)/d.dot(d)),size/(half*2.),1.,1.};
        island.Verge(part,length/6.,drum ? .413 : .539);
        return true;
    }
    void Boundaries()
    {
        using enum Prefab;
        Reservations runs;
        for(const auto& s:Roads())
        {
            const int id=int(&s-Roads().data());
            if(id%5!=3) continue;
            const auto c=(s.a+s.b)*.5;
            const int flank=(id%2 ? 1 : -1);
            if(!WorkEdge(s,flank) || yards.Blocked(c,95.)) continue;
            const Ecology::Climate zone(c);
            const bool snow=zone.peaks>.5 || s.kind==RoadKind::Pass;
            const bool farmer=!snow && zone.arid<.28 && (zone.crops>.4 || Plan(c).y>571.);
            if(!snow && !farmer && zone.arid<.612) continue;
            const auto produce=farmer && id%6 ? PaddockFence : snow ? SnowMesh : RangeWire;
            const int total=snow ? 9+id%8 : 17+id%15;
            if(runs.Blocked(c,3.*total+12.)) continue;
            const auto start=Street::Facing(s,flank);
            const size_t before=island.parts.size();
            for(int k=0;k<total;++k)
            {
                const auto q=start.Ahead((k-total/2)*6.);
                if(q.Road().route==s.route)
                    VergePart(q,produce==PaddockFence && k==total/2 ? OrchardGate : produce);
            }
            if(island.parts.size()>before) runs.Reserve(c,3.*total+39.);
        }
    }
};

inline const Scheme& Layout()
{
    static const auto island=[] { Planner plan; return std::move(plan.island); }();
    return island;
}
inline bool Occupied(Point p,double r)
{
    const auto& layout=Layout();
    return layout.soil.Blocked(p,r);
}
}
