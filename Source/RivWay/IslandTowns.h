#pragma once
#include "SceneryKit.h"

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
enum class Kind { City,Port,Town,Peak,Vineyard,Valley,Desert,Fields };
struct Area
{
    Kind kind;
    Point centre;
    double width,depth;
    double proportion;
};

// Centres and radii are expressed in the same plan grid as IslandRoutes.h.
// Reorder overlapping areas to change which frontage takes precedence.
inline constexpr Area Districts[]={
    {Kind::City,{1088,196},76,66,.89},
    {Kind::Port,{1386,735},43,66,.74},
    {Kind::Port,{722,777},47,34,.65},
    {Kind::Port,{171,775},57,47,.71},
    {Kind::Port,{1426,172},43,42,.57},
    {Kind::Town,{770,725},86,39,.91},
    {Kind::Town,{828,656},48,24,.64},
    {Kind::Town,{1101,718},53,29,.84},
    {Kind::Town,{288,729},31,35,.57},
    {Kind::Town,{279,529},24,24,.73},
    {Kind::Town,{1104,421},38,34,.62},
    {Kind::Peak,{324,191},57,37,.57},
    {Kind::Peak,{424,286},57,44,.33},
    {Kind::Peak,{221,270},55,36,.42},
    {Kind::Peak,{320,461},63,34,.28},
    {Kind::Vineyard,{631,672},68,73,.32},
    {Kind::Vineyard,{1340,622},85,96,.45},
    {Kind::Vineyard,{1182,531},69,64,.43},
    {Kind::Valley,{412,693},114,132,.128},
    {Kind::Valley,{119,564},109,131,.171},
    {Kind::Valley,{614,551},136,115,.116},
    {Kind::Desert,{798,243},282,195,.122},
    {Kind::Desert,{1307,252},226,221,.208},
    {Kind::Fields,{1207,665},319,209,.21}
};

inline const Area* Neighbourhood(Point point)
{
    const auto p=Plan(point);
    for(const auto& area:Districts)
    {
        const auto d=p-area.centre;
        if(d.x*d.x/(area.width*area.width)+d.y*d.y/(area.depth*area.depth)<1.) return &area;
    }
    return nullptr;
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
        homes.push_back({model,p,high+.086,angle,{},1.,1.,stories});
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
        const double slope=(top-toe)/length;
        if(std::abs(slope)>.47) return;
        const auto centre=(a+b)*.5;
        const double h=(top+toe)*.5;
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
                const double floor=std::max(Ground(q),toe+(top-toe)*t);
                furnishings.push_back({prop,q,floor,site.heading,{},1.,1.,1.,site.position,site.height});
            }
        }
        // Index the path separately. Use its actual segment, not a bounding
        // circle which would clear a large empty patch around a long walk.
        const double half=width*.5+1.63;
        const Point extent{std::abs(a.x-b.x)*.5+half,std::abs(a.y-b.y)*.5+half};
        const Bin min=Cell(centre-extent),max=Cell(centre+extent);
        for(int j=min.y;j<=max.y;++j) for(int i=min.x;i<=max.x;++i)
            bins[j*Width+i].push_back(-1-int(walks.size()));
        walks.push_back({a,b,half});
    }
public:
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
        Landmark(CityHall,{1098,182},Pi);
        Landmark(WaterTank,{800,738},.11);
        Landmark(TideHotel,{826,712},-.27);
        Landmark(Lookout,{324,365},.81);
        for(int i=0;i<8;++i) Landmark(WindTower,{1150.+11*i,577.+3*i},-1.286);
        for(int i=0;i<6;++i) Landmark(WindTower,{1291.+8*i,668.-6*i},-1.203);
        // The high blocks face a shared orthogonal grid. Leave the flyover
        // and ramps open all the way through the inner district.
        for(int y=-10;y<=10;++y) for(int x=-11;x<=11;++x)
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

template<class Emit> void BuildTowns(Emit& emit)
{
    for(const auto& p:TownPlan::Settlements().Details()) emit(p);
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
