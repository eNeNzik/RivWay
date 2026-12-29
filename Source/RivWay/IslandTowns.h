#pragma once
#include "SceneryKit.h"
#include "TownZones.h"

namespace RivWay
{
inline double PlotSize(Prefab which)
{
    switch(which)
    {
#define RIV_BUILDING(Mesh, Range, Radius) case Prefab::Mesh: return Radius;
#include "DistrictList.inl"
#undef RIV_BUILDING
    default:return 0;
    }
}

namespace TownPlan
{
inline bool CentralLot(Point p)
{
    const auto d=p-CityHub;
    return BridgeQuarter && d.dot(d)<518.*518. && std::abs(std::remainder(d.x,59.))<.001 &&
        std::abs(std::remainder(d.y,58.))<.001;
}

inline Prefab Building(Kind zone,Scatter& r)
{
    using enum Prefab;
    switch(zone)
    {
    case Kind::City:return r.choose({BrickLoft,TideHotel,Market,BrickLoft,GlassTower,BrickLoft,HarborCafe});
    case Kind::Port:return r.choose({Containers,PackingShed,BrickLoft,HarborCafe,Market,Containers});
    case Kind::Town:return r.choose({Farmhouse,LakeCottage,TimberHouse,HarborCafe,Market,BrickLoft,
                                     RoadMotel,LakeCottage,Farmhouse,BrickLoft,TimberHouse});
    case Kind::Peak:return r.choose({AlpineInn,TimberHouse,LakeCottage,TimberHouse,Lookout});
    case Kind::Vineyard:return r.choose({Farmhouse,RedBarn,GrainSilo,PackingShed,TimberHouse,RedBarn});
    case Kind::Valley:return r.choose({TimberHouse,Lookout,LakeCottage,AlpineInn,TimberHouse});
    case Kind::Desert:return r.choose({DuneHouse,Market,DuneHouse,HarborCafe,RoadMotel,DuneHouse,PackingShed});
    case Kind::Fields:return r.choose({RedBarn,Farmhouse,GrainSilo,PackingShed,RedBarn,WaterTank});
    }
    return Farmhouse;
}

// The mouth lies on the true mitred edge of the road. The house and
// its path need not be square to the segment at a bend. Interpolate
// between the two axes instead of stretching a plank across a joint.
struct Frontage
{
    Prefab model;
    Point lip,axis,toe,across;
    double width,innerWidth,height;
    int link;
    bool Split(Point a,Point b) const
    {
        return std::abs((lip-(a+b)*.5).dot(axis))<.001 &&
               std::abs((a-b).length()-2.*width)<.001;
    }
    Point Left() const { return lip-axis*width; }
    Point Right() const { return lip+axis*width; }
};

// Store a footprint in every 64 m cell it touches. Overlap queries are
// also used by the plant layer, so groves don't grow inside a building.
class Town
{
    static constexpr int Width=300,Height=190;
    static constexpr double Pitch=64.;
    struct Bin
    {
        int x,y;
    };
    std::vector<std::vector<int>> bins=std::vector<std::vector<int>>(Width*Height);
    std::vector<Placement> homes,furnishings;
    struct FrontPath { Point start,end; double radius; };
    std::vector<FrontPath> walks;
    std::vector<Frontage> entries;
    std::vector<int> byEdge=std::vector<int>(Roads().size()*2,-1);
    static int Edge(const Segment& s,int side)
    {
        return 2*int(&s-Roads().data())+int(side>0);
    }

    static Bin Cell(Point p)
    {
        return {int(Limit(std::floor(p.x/Pitch)+147,0,Width-1)),
                int(Limit(std::floor(p.y/Pitch)+137,0,Height-1))};
    }
    bool Try(Prefab model,Point p,double angle)
    {
        const double r=PlotSize(model);
        if(Occupied(p,r+2.6) || WithinSite(p,r+6.3)) return false;
        const auto road=Nearest(p);
        if(road.distance<road.halfWidth+r+(ServiceAt(*road.segment) ? ServiceBay::Width+4.7 : 6.1)) return false;
        if(road.segment->tunnel() || (road.segment->kind==RoadKind::Pass && road.distance<71)) return false;
        if((LakeDistance(p)<LakeRadius+245 && Relief::Shoulder(p)<19+r*1.54) || RiverDistance(p)<116+r) return false;
        const auto coast=Nearest(p,-1,true);
        if((p-coast.centre).dot(coast.dir.normal())>-(r+7.)) return false;
        double low=Ground(p),high=low;
        const double foot=model==Prefab::WindTower ? 6.5 : r;
        for(int i=0;i<8;++i)
        {
            const double a=Pi*.25*i;
            const double z=Ground(p+Point{std::cos(a),std::sin(a)}*foot);
            low=std::min(low,z);
            high=std::max(high,z);
        }
        if(low<SeaLevel+3 || high-low>3.46 || high>1128) return false;
        const Bin min=Cell(p-Point{r,r}),max=Cell(p+Point{r,r});
        for(int j=min.y;j<=max.y;++j) for(int i=min.x;i<=max.x;++i)
            bins[j*Width+i].push_back(int(homes.size()));
        const bool highRise=model==Prefab::NorthSpire || model==Prefab::GlassTower;
        const double stories=highRise ? 1.01+.185*std::sin(p.x*.7463+p.y*1.58) : 1.;
        // The last of the five front steps sits a riser above the paved
        // square. The lower blocks on the ring road follow the bank.
        const double datum=CentralLot(p) ? .165+.683*stories : .086;
        homes.push_back({model,p,high+datum,angle,{},1.,1.,stories});
        return true;
    }
    // Search outwards in a small spiral if new roads or hills occupy a landmark.
    void Landmark(Prefab model,Point grid,double angle)
    {
        const Point p=MapPosition(grid.x,grid.y);
        for(int i=0;i<210;++i)
        {
            const double a=i*2.399963;
            const Point q=p+Point{std::cos(a),std::sin(a)}*(11*std::sqrt(i));
            if(Try(model,q,angle)) return;
        }
    }
    // Each entrance has an authored front setback and last step. Extend a
    // footpath only where the facade actually faces a nearby street.
    void Approach(const Placement& site)
    {
        using enum Prefab;
        double door=0,drop=.715,width=2.;
        switch(site.model)
        {
            case LakeCottage:door=8.33;drop=.529;break;
            case TimberHouse:door=8.10;drop=.529;break;
            case Farmhouse:door=9.22;drop=.529;break;
            case AlpineInn:door=11.33;drop=.529;break;
            case DuneHouse:door=8.68;drop=.529;break;
            case RedBarn:door=12.09;width=4.85;break;
            case Market:door=12.85;break;
            case HarborCafe:door=10.92;break;
            case RoadMotel:door=10.03;width=4.85;break;
            case PackingShed:door=8.05;width=4.85;drop=.564;break;
            case BrickLoft:door=13.89;break;
            case TideHotel:door=15.47;break;
            case CityHall:door=14.75;break;
            case GlassTower:door=16.69;break;
            case NorthSpire:door=17.63;break;
            case LightHouse:door=7.89;drop=.471;break;
            default:return;
        }
        const auto hit=Nearest(site.position);
        const Point along{std::cos(site.heading),std::sin(site.heading)};
        const Point in=along.normal();
        if(in.dot(site.position-hit.centre)<hit.distance*.99 || hit.segment->bridge() ||
           ServiceAt(*hit.segment) || DrivewayAt(*hit.segment)) return;
        const double length=hit.distance-hit.halfWidth-4.22-door;
        if(length<1.47 || length>24) return;
        const Point a=site.position-in*door;
        const Point b=a-in*length;
        if(WithinSite(b,4) || Occupied(b,.65)) return;
        const auto street=Nearest(b);
        if(street.distance-street.halfWidth<3.54 || street.distance-street.halfWidth>5.) return;
        const double top=site.height-drop*site.sz;
        const double toe=std::max(Ground(b)+.031,Surface(b,hit.main())-1.189);
        if(std::abs(top-toe)>.47*length) return;
        const auto& segment=*street.segment;
        if(ServiceAt(segment) || DrivewayAt(segment) || segment.bridge() || segment.tunnel()) return;
        const int sideOfRoad=segment.dir.dot(along)>0 ? 1 : -1;
        const int slot=Edge(segment,sideOfRoad);
        if(byEdge[slot]>=0) return;
        const auto left=segment.edge(sideOfRoad,false);
        const auto right=segment.edge(sideOfRoad,true);
        const auto delta=right-left;
        const double span=delta.length();
        const auto axis=delta*(sideOfRoad/span);
        const double run=delta.dot(along);
        if(std::abs(run)<.91*span) return;
        const double fraction=(b-left).dot(along)/run;
        const bool yard=width>3.;
        const double extentOfGate=yard ? 2.711 : 1.241;
        if(std::min(fraction,1.-fraction)*span<extentOfGate+.61) return;
        const auto gate=left+delta*fraction;
        const Prefab model=site.model==RedBarn ? StockGate : yard ? YardBarrier :
            (site.model==HarborCafe || site.model==AlpineInn || site.model==Market ||
             site.model==BrickLoft || site.model==TideHotel) ? LodgeGate : GardenGate;
        // Meet the roadbed before the fill drops away. A paved street
        // carries its sidewalk under the lip of the gate.
        const bool paved=BuiltUp((segment.a+segment.b)*.5);
        const double threshold=paved ? .245 : -.292;
        const double inside=yard ? 2.435 : .932;
        double apron=toe;
        for(double sign:{-1.,0.,1.})
        {
            const auto base=b+along*(sign*inside);
            apron=std::max({apron,Ground(base)+.045,Surface(base,segment.main())+threshold});
        }
        byEdge[slot]=int(entries.size());
        entries.push_back({model,gate,axis,b,along,extentOfGate,inside,apron,slot});
        const double slope=(top-apron)/length;
        const auto centre=(a+b)*.5;
        const double h=(top+apron)*.5;
        const auto material=width>3. ? YardLane : Walkway;
        furnishings.push_back({material,centre,h,site.heading,in*slope,1.,length*std::hypot(1.,slope)*.25,1.,site.position,site.height});
        if(length>4.72)
        {
            const bool home=site.model>=LakeCottage && site.model<=DuneHouse;
            const Prefab prop=home ? LetterBox : site.model==RedBarn || site.model==PackingShed ? Pallets : Planter;
            for(int side:{-1,1})
            {
                if(side<0 && prop!=Planter) continue;
                const double t=home ? .19 : .75;
                const auto q=b+in*(t*length)+along*(side*(width*.5+(home ? .486 : 1.609)));
                const double floor=std::max(Ground(q),apron+(top-apron)*t);
                furnishings.push_back({prop,q,floor,site.heading,{},1.,1.,1.,site.position,site.height});
            }
        }
        // Index the path separately. Use its actual segment, not a bounding
        // circle which would clear a large empty patch around a long walk.
        const double half=width*.5+1.63;
        const Point extent{std::abs(a.x-gate.x)*.5+half,std::abs(a.y-gate.y)*.5+half};
        const Point middle=(a+gate)*.5;
        const Bin min=Cell(middle-extent),max=Cell(middle+extent);
        for(int j=min.y;j<=max.y;++j) for(int i=min.x;i<=max.x;++i)
            bins[j*Width+i].push_back(-1-int(walks.size()));
        walks.push_back({a,gate,half});
    }
public:
    const std::vector<Frontage>& Entrances() const { return entries; }
    const Frontage* Access(const Segment& s,int side) const
    {
        const int i=byEdge[Edge(s,side)];
        return i<0 ? nullptr : &entries[i];
    }
    const std::vector<Placement>& Details() const { return furnishings; }
    const std::vector<Placement>& Lots() const { return homes; }
    bool Occupied(Point p,double clearance) const
    {
        const Point span{clearance,clearance};
        const Bin min=Cell(p-span),max=Cell(p+span);
        for(int j=min.y;j<=max.y;++j) for(int i=min.x;i<=max.x;++i)
        {
            for(int index:bins[j*Width+i])
            {
                if(index<0)
                {
                    const auto& path=walks[-index-1];
                    const Point v=p-path.start,d=path.end-path.start;
                    const Point delta=v-d*Limit(v.dot(d)/d.dot(d),0.,1.);
                    const double reach=path.radius+clearance;
                    if(delta.dot(delta)<reach*reach) return true;
                    continue;
                }
                const auto& b=homes[index];
                const auto v=p-b.position;
                const double r=PlotSize(b.model)+clearance;
                if(v.dot(v)<r*r) return true;
            }
        }
        return false;
    }
    Town()
    {
        using enum Prefab;
        Landmark(LightHouse,{730,779},Pi+.26);
        Landmark(LightHouse,{1399,766},Pi-.1);
        Landmark(LightHouse,{159,169},Pi+.19);
        Landmark(CityHall,{769,719},Pi);
        if(BridgeQuarter) Landmark(CityHall,{1098,182},Pi);
        Landmark(WaterTank,{800,738},.11);
        Landmark(TideHotel,{826,712},-.27);
        Landmark(Lookout,{324,365},.81);
        for(int i=0;i<8;++i) Landmark(WindTower,{1150.+11*i,577.+3*i},-1.286);
        for(int i=0;i<6;++i) Landmark(WindTower,{1291.+8*i,668.-6*i},-1.203);
        // The high blocks face a shared orthogonal grid. Leave the flyover
        // and ramps open all the way through the inner district.
        if constexpr(BridgeQuarter) for(int y=-10;y<=10;++y) for(int x=-11;x<=11;++x)
        {
            Scatter r(229u,(y+12)*25+x+12);
            const Point p=CityHub+Point{x*59.,y*58.};
            if((p-CityHub).length()>631 || Nearest(p).distance<48 || r.noise()>.823) continue;
            const auto model=r.choose({BrickLoft,GlassTower,NorthSpire,TideHotel,GlassTower,BrickLoft});
            Try(model,p,Pi*.5*int(r.noise()*4));
        }
        unsigned index=0;
        for(const auto& s:Roads())
        {
            ++index;
            if(s.bridge() || s.tunnel()) continue;
            const Point centre=(s.a+s.b)*.5;
            const auto* area=Neighbourhood(centre);
            if(!area) continue;
            const bool dense=area->kind==Kind::Town || area->kind==Kind::City;
            if(index%(dense ? 3 : 4)!=1) continue;
            for(int side:{-1,1})
            {
                if(side>0 && s.route==0) continue;
                Scatter r(1294u,index*2+(side>0));
                if(r.noise()>area->proportion) continue;
                const auto model=Building(area->kind,r);
                const double setback=PlotSize(model)+r.between(7.3,dense ? 10.4 : 17.7);
                const auto p=centre+s.dir.normal()*(side*(s.startWidth+setback));
                const double angle=(s.dir*side).heading();
                if(!Try(model,p,angle)) continue;
                if(model==RedBarn && r.noise()<.74)
                    Try(GrainSilo,p+s.dir*23.9,angle);
                if(dense && r.noise()<.614)
                {
                    const auto next=Building(area->kind,r);
                    Try(next,p+s.dir.normal()*(side*46.),angle);
                }
            }
        }
        for(const auto& home:homes) Approach(home);
    }
};
inline const Town& Settlements()
{
    static const Town island;
    return island;
}
}

// A flight follows the measured fall. Keep a wide rolling strip next
// to a narrow stair on the steeper barn and loading-yard ramps.
template<class Emit,class Height> void ApproachSteps(const Placement& p,Emit& emit,const Height& groundAt)
{
    using enum Prefab;
    const bool yard=p.model==YardLane;
    if(!yard && p.model!=Walkway) return;
    const Point x{std::cos(p.heading),std::sin(p.heading)};
    const auto y=x.normal();
    const double slope=p.grade.dot(y);
    const double length=p.sy*4./std::hypot(1.,slope);
    if(std::abs(slope)<(yard ? .271 : .183))
    {
        // A level path can still bridge a deep dip. Test both verges
        // just outside the coping along the full run, including bends
        // in the underlying ground that the end heights cannot see.
        const double rim=yard ? 2.43 : .9265;
        const int samples=int(std::ceil(length/.5));
        double drop=0.;
        for(int side:{-1,1})
            for(int i=0;i<=samples;++i)
            {
                const double t=(double(i)/samples-.5)*length;
                const auto verge=p.position+x*(side*(rim+.165))+y*t;
                drop=std::max(drop,p.height+t*slope-groundAt(verge));
            }
        if(drop<(yard ? 1.15 : .69)) return;
        // Bolt both rails to the raised stone strips. The leaves of a
        // gate and the last step of the porch must stay unobstructed.
        const double incline=std::hypot(1.,slope);
        const double run=length-.44;
        const int bays=std::max(1,int(std::ceil(run*incline/1.58)));
        const double span=run*incline/bays;
        for(int side:{-1,1})
        {
            const auto origin=p.position+x*(side*rim);
            const double base=p.height+.032*incline;
            for(int j=0;j<=bays;++j)
            {
                const double t=(double(j)/bays-.5)*run;
                emit(Placement{StairPost,origin+y*t,base+t*slope,p.heading,{},1.,1.,1.,p.anchor,p.base});
                if(j==0) continue;
                const double mid=t-.5*run/bays;
                for(double h:{.517,.912})
                    emit(Placement{StairRail,origin+y*mid,base+mid*slope+h,y.heading(),p.grade,
                                   span,1.,1.,p.anchor,p.base});
            }
        }
        return;
    }
    const int count=std::max(2,int(std::ceil(length*std::abs(slope)/.177)));
    const double depth=length/count,rise=std::abs(slope)*depth;
    const double heading=slope>0. ? p.heading : p.heading+Pi;
    const double w=yard ? .597 : 1.;
    auto at=[&](int k) { return p.position+x*(yard ? -1.796 : 0.)+y*((k+.5)*depth-length*.5); };
    auto top=[&](int k) { return p.height+((k+.5)*depth-length*.5)*slope+rise*.5+.027; };
    for(int i=0;i<count;++i)
        emit(Placement{StoneTread,at(i),top(i),heading,{},w,depth/.33,rise/.17,p.anchor,p.base});
    // Place the base of each upright on a tread, then join the sockets.
    const int bays=std::min(count-1,std::max(1,int(std::ceil((length-depth)/1.54))));
    for(int side:{-1,1})
    {
        if(yard && side>0) continue;
        const auto shift=x*((.923*w-.093)*side);
        int prior=0;
        for(int j=0;j<=bays;++j)
        {
            const int i=(j*(count-1)+bays/2)/bays;
            emit(Placement{StairPost,at(i)+shift,top(i),p.heading,{},1.,1.,1.,p.anchor,p.base});
            if(j)
            {
                const auto midpoint=(at(i)+at(prior))*.5+shift;
                const double span=std::hypot(depth,rise)*(i-prior);
                for(double height:{.517,.912})
                    emit(Placement{StairRail,midpoint,(top(i)+top(prior))*.5+height,y.heading(),
                                   p.grade,span,1.,1.,p.anchor,p.base});
            }
            prior=i;
        }
    }
}

template<class Emit,class Height> void BuildTowns(Emit& emit,const Height& groundAt)
{
    for(const auto& p:TownPlan::Settlements().Details())
    {
        emit(p);
        ApproachSteps(p,emit,groundAt);
    }
    for(const auto& p:TownPlan::Settlements().Lots())
    {
        emit(p);
        if(p.model==Prefab::WindTower)
        {
            const Point axis{std::cos(p.heading),std::sin(p.heading)};
            emit(Placement{Prefab::WindBlade,p.position-axis.normal()*4.457,p.height+65.711,p.heading,{},1.,1.,1.,p.position,p.height});
        }
    }
}
}
