#pragma once
#include "IslandTowns.h"
#include "BridgeKit.h"

// The civic quarter is below the two motorway decks. Its small streets
// carry local traffic only. All game routes, GPS and road contacts remain
// on the actual drivable network in RoadMap.
namespace RivWay::Civic
{
inline constexpr int Extent=9,Width=2*Extent+1,Cells=Width*Width,Core=Cells/2;
inline constexpr double Mouth=9.25,Radius=21.6,Sidewalk=5.5,Widen=2.33,
                        Pavement=.039,Kerb=.136,SideHeight=Pavement+Kerb;
inline constexpr Point Axes[]={{1.,0.},{0.,1.},{-1.,0.},{0.,-1.}};
inline constexpr int Advance[]={1,Width,-1,-Width};

inline double Datum()
{
    static const double floor=Ground(CityHub);
    return floor;
}

inline double Ordinates(int cell,double pitch)
{
    if(!cell) return 0.;
    if(cell==1 || cell==-1) return cell*43.;
    return (cell+(cell>0 ? -.5 : .5))*pitch;
}

inline Point Junction(int i)
{
    return CityHub+Point{Ordinates(i%Width-Extent,59),Ordinates(i/Width-Extent,58)};
}

struct Footprint
{
    Point centre,half;
    bool Contains(Point p,double extra) const
    {
        const auto d=p-centre;
        return std::abs(d.x)<half.x+extra && std::abs(d.y)<half.y+extra;
    }
};

struct Link
{
    int a,b;
    Point start,end,axis;
    bool bays=false;
    double Length() const { return (end-start).dot(axis); }
    Point Centre() const { return (start+end)*.5; }
    double Reach(int side) const { return Sidewalk+(bays && side>0 ? Widen : 0.); }
};

struct Crossing
{
    Prefab shape;
    int turns;
};

inline Crossing Connector(int directions)
{
    using enum Prefab;
    for(int i=0;i<4;++i)
    {
        switch(directions)
        {
        case 1:return {CivicEnd,i};
        case 3:return {CivicCorner,i};
        case 5:return {CivicThrough,i};
        case 7:return {CivicFork,i};
        case 15:return {CivicCrossing,i};
        }
        directions=(directions>>1)|((directions&1)<<3);
    }
    return {Count,0};
}

class Plan
{
public:
    std::array<int,Cells> exits{};
    std::vector<Placement> parts;
    std::vector<Point> foundations;
    std::vector<Link> streets;
    std::vector<Footprint> reserved;
    std::vector<Point> avenueTrees;

    bool Occupied(Point p,double extra=0) const
    {
        const auto d=p-CityHub;
        if(d.dot(d)>(570.+extra)*(570.+extra)) return false;
        for(const auto& f:reserved) if(f.Contains(p,extra)) return true;
        return false;
    }

    bool Clear(Point p,double clearance) const
    {
        if(std::abs(Ground(p)-Datum())>.014 || WithinSite(p,clearance+4.) ||
           TownPlan::Settlements().Occupied(p,clearance)) return false;
        const auto road=Nearest(p);
        if(road.distance<road.halfWidth+clearance+11. &&
           (!road.segment->bridge() || Surface(road.centre,road.main())<Datum()+11.5)) return false;
        const double radius=clearance+1.831;
        for(const auto& foot:foundations)
        {
            const auto d=foot-p;
            if(d.dot(d)<radius*radius) return false;
        }
        return true;
    }

    Plan()
    {
        if constexpr(!TownPlan::BridgeQuarter) return;
        auto pier=[&](const Placement& p)
        {
            if(p.model==Prefab::PierFoot && (p.position-CityHub).length()<618.)
                foundations.push_back(p.position);
        };
        Structures::Build(pier);
        Assemble();
        Streets();
        Podiums();
        Commons();
        Promenade();
    }

private:
    static Footprint Plot(Point centre,Point along,double half,double width)
    {
        return {centre,std::abs(along.x)>.5 ? Point{half,width} : Point{width,half}};
    }

    void Assemble()
    {
        // Keep a continuous capsule clear of piers and existing front doors.
        // The 5.98 m radius accounts for the curved fillets at each corner.
        for(int i=0;i<Cells;++i) for(int dir:{0,1})
        {
            if((dir==0 && i%Width==Width-1) || (dir==1 && i>=Cells-Width)) continue;
            const auto j=i+Advance[dir];
            const auto a=Junction(i),v=Junction(j)-a;
            if(std::max((a-CityHub).length(),(a+v-CityHub).length())>526.) continue;
            bool ok=true;
            for(int step=0;ok && step<=32;++step) ok=Clear(a+v*(step/32.),5.98);
            if(!ok) continue;
            exits[i]|=1<<dir;
            exits[j]|=4<<dir;
        }
        // Small disconnected patches on the far side of ramp walls must
        // not produce free-standing crosswalks or cars on isolated stubs.
        std::array<bool,Cells> connected{};
        std::vector<int> queue{Core};
        connected[Core]=true;
        for(size_t k=0;k<queue.size();++k)
        {
            const int i=queue[k];
            for(int d=0;d<4;++d) if(exits[i]&(1<<d))
            {
                const int next=i+Advance[d];
                if(connected[next]) continue;
                connected[next]=true;
                queue.push_back(next);
            }
        }
        for(int i=0;i<Cells;++i) if(!connected[i]) exits[i]=0;
    }

    bool Roundabout(int i) const { return i==Core && exits[i]==15; }
    double Setback(int i) const { return Roundabout(i) ? Radius : Mouth; }

    void Node(int i,double z)
    {
        const auto p=Junction(i);
        using enum Prefab;
        if(Roundabout(i))
        {
            parts.push_back({CivicCircle,p,z,0.});
            parts.push_back({CivicSpiral,p,z+1.93,0.,{},1.,1.,1.,p,z});
            reserved.push_back({p,{Radius,Radius}});
            return;
        }
        const auto joint=Connector(exits[i]);
        parts.push_back({joint.shape,p,z,joint.turns*Pi*.5});
        reserved.push_back({p,{6.08,6.08}});
        for(int d=0;d<4;++d) if(exits[i]&(1<<d))
        {
            const auto axis=Axes[d],right=axis.normal();
            reserved.push_back(Plot(p+axis*(.5*Mouth),axis,.5*Mouth,Sidewalk));
            if(exits[i]==15 && i%3==1)
            {
                const auto pole=p+axis*5.199-right*5.559;
                parts.push_back({CivicLight,pole,z+Kerb,d*Pi*.5,{},1.,1.,1.,p,z});
            }
        }
    }

    void Connect(int i,int dir,double z)
    {
        using enum Prefab;
        const int j=i+Advance[dir];
        const auto along=Axes[dir];
        Link road{i,j,Junction(i)+along*Setback(i),Junction(j)-along*Setback(j),along};
        const auto mid=road.Centre(),side=along.normal();
        const double length=road.Length(),yaw=along.heading();
        Scatter rng(4954u,i*4+dir);
        road.bays=length>=38. && rng.noise()>.537;
        for(int k=-11;road.bays && k<=11;++k)
            road.bays=Clear(mid+side*6.685+along*(length*k/24.),1.628);
        streets.push_back(road);
        const auto material=road.bays ? CivicParking : CivicAvenue;
        parts.push_back({material,mid,z,yaw,{},length*.025,1.,1.});
        reserved.push_back(Plot(mid+side*(road.bays ? Widen*.5 : 0.),along,
                                length*.5,Sidewalk+(road.bays ? Widen*.5 : 0.)));
        if(road.bays)
        {
            for(int k=0;k<4;++k)
            {
                if(rng.noise()>.646) continue;
                const auto body=rng.choose({CivicHatch,CivicWagon,CivicSaloon});
                const auto spot=mid+along*((k-1.5)*5.985*.025*length+rng.between(-.176,.167))
                                  +side*rng.between(4.483,4.522);
                parts.push_back({body,spot,z+.005,yaw+rng.between(-.029,.029),{},1.,1.,1.,mid,z});
            }
        }
        for(int flank:{-1,1})
        {
            if(length<21 && flank<0) continue;
            const double extra=road.bays && flank>0 ? Widen : 0.;
            const auto base=mid+side*((4.15+extra)*flank)+along*(flank*length*.256);
            const auto angle=yaw+(flank<0 ? Pi : 0.);
            parts.push_back({CivicLamp,base,z+Kerb,angle,{},1.,1.,1.,mid,z});
            // Transit stops occupy a separate strip behind the walk.
            if(length<=23 || rng.noise()>.094) continue;
            const auto shelter=mid+along*(-length*.178*flank)+side*((road.Reach(flank)+1.511)*flank);
            if(!Clear(shelter,3.82)) continue;
            parts.push_back({BusShelter,shelter,z+Kerb-.0445,angle,{},1.,1.,1.,mid,z});
            reserved.push_back(Plot(shelter+side*(.25*flank),along,3.062,1.771));
        }
    }

    void Streets()
    {
        const double z=Datum()+Pavement;
        for(int i=0;i<Cells;++i)
        {
            if(!exits[i]) continue;
            Node(i,z);
            for(int dir=0;dir<2;++dir) if(exits[i]&(1<<dir)) Connect(i,dir,z);
        }
    }

    bool Plaza(Point p,Point along,double length,double width) const
    {
        // Test the whole site on a 2 m grid, including the corners.
        const int a=int(std::ceil(length*.5)),b=int(std::ceil(width*.5));
        for(int x=-a;x<=a;++x) for(int y=-b;y<=b;++y)
        {
            const auto q=p+along*(length*x/a)+along.normal()*(width*y/b);
            if(Occupied(q,.77) || !Clear(q,1.56)) return false;
        }
        return true;
    }

    void Walk(Point centre,Point out,double near,double rise)
    {
        const auto start=centre+out*near;
        for(const auto& road:streets)
        {
            if(std::abs(road.axis.dot(out))>.02) continue;
            const auto delta=road.Centre()-start;
            const double x=std::abs(road.axis.dot(delta));
            if(x>road.Length()*.5-2.3) continue;
            const auto far=delta.dot(out)-road.Reach(out.dot(road.axis.normal())<0 ? 1 : -1);
            if(far<.35 || far>19.8) continue;
            const auto mid=start+out*(far*.5);
            const double dz=Datum()+SideHeight-rise;
            bool ok=true;
            for(double d=.67;d<far-.5 && ok;d+=.62)
            {
                const auto p=start+out*d;
                ok=!Occupied(p,.44);
                for(const auto& post:foundations) if((post-p).length()<3.86) ok=false;
            }
            if(!ok) continue;
            parts.push_back({Prefab::CivicPath,mid,rise+.5*dz,out.heading()-.5*Pi,
                             out*(dz/far),1.,std::hypot(far,dz)*.25,1.,centre,rise});
            reserved.push_back(Plot(mid,out,far*.5,2.));
            return;
        }
    }

    void Podiums()
    {
        for(const auto& home:TownPlan::Settlements().Lots())
        {
            const auto c=home.position;
            if(!TownPlan::CentralLot(c) || std::abs(Ground(c)-Datum())>.021) continue;
            // Square granite terraces, stepped about the building. A
            // clear four metre path reaches the nearest matching sidewalk.
            const double top=Datum()+SideHeight;
            bool ok=true;
            for(const auto& post:foundations)
                if(Plot(c,{1.,0.},19.5,19.5).Contains(post,1.832)) ok=false;
            for(int x:{-1,0,1}) for(int y:{-1,0,1})
                if(std::abs(Ground(c+Point{x*19.5,y*19.5})-Datum())>.063) ok=false;
            if(!ok) continue;
            parts.push_back({Prefab::CivicPodium,c,top,home.heading,{},1.,1.,1.,c,home.height});
            reserved.push_back({c,{19.5,19.5}});
            const Point front{std::sin(home.heading),-std::cos(home.heading)};
            Walk(c,front,19.5,top);
            Walk(c,front.normal(),19.5,top);
        }
    }

    void Commons()
    {
        for(int i=0;i<Cells-Width;++i)
        {
            if(i%Width==Width-1) continue;
            const auto p=(Junction(i)+Junction(i+Width+1))*.5;
            if((p-CityHub).length()>398 || !(exits[i]|exits[i+1]|exits[i+Width])) continue;
            Scatter rng(4413,i);
            if(rng.noise()<.58) continue;
            const int rotation=int(rng.noise()*4);
            const bool play=rng.noise()>.747;
            for(int j=0;j<4;++j)
            {
                const auto axis=Axes[(rotation+j)%4];
                const bool full=play && j<2;
                const double w=full ? 15.74 : 7.24,d=full ? 9.29 : 4.51;
                if(!(play || j<2) || !Plaza(p,axis,w,d)) continue;
                const auto place=full ? Prefab::CivicCourt : Prefab::CivicShelter;
                parts.push_back({place,p,Datum()+.021,axis.heading()});
                reserved.push_back(Plot(p,axis,w,d));
                const double z=Datum()+(full ? .041 : .0365);
                Walk(p,axis.normal()*-1.,d,z);
                Walk(p,axis.normal(),d,z);
                break;
            }
        }
    }

    void Promenade()
    {
        for(const auto& road:streets) for(int side:{-1,1})
        {
            const double run=road.Length();
            const int pitches=std::max(1,int(std::round(run/10.)));
            for(int i=0;i<pitches;++i)
            {
                const auto spot=road.start+road.axis*((i+.5)*run/pitches)+
                     road.axis.normal()*(side*(road.Reach(side)+2.416));
                if(!Clear(spot,5.976) || Occupied(spot,1.713)) continue;
                bool clear=true;
                for(const auto& tree:avenueTrees)
                    if((spot-tree).length()<6.72) { clear=false; break; }
                if(clear) avenueTrees.push_back(spot);
            }
        }
    }
};

inline const Plan& District()
{
    static const Plan city;
    return city;
}
}
