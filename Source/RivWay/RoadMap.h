#pragma once
#include <cmath>
#include <algorithm>
#include <vector>
#include <initializer_list>
#include "IslandRoutes.h"

namespace RivWay
{
constexpr double Pi = 3.14159265358979323846;
constexpr double RoadHalf = 7.5;
constexpr double Scale=11.5, HighwayHalf=11.5;
constexpr double RecoveryDistance=RoadHalf+22, FallDepth=12;
constexpr double SeaLevel=-41;
inline double Limit(double v, double lo, double hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}
struct Point
{
    double x=0,y=0;
    Point operator+(Point b) const { return {x+b.x,y+b.y}; }
    Point operator-(Point b) const { return {x-b.x,y-b.y}; }
    Point operator*(double s) const { return {x*s,y*s}; }
    double dot(Point b) const { return x*b.x+y*b.y; }
    double length() const { return std::sqrt(dot(*this)); }
    Point normal() const { return {-y,x}; }
    double heading() const { return std::atan2(y,x); }
};

constexpr Point MapPosition(double x,double y) { return {(x-770)*Scale,(y-725)*Scale}; }
inline Point Plan(Point p) { return {770+p.x/Scale,725+p.y/Scale}; }

inline double Smooth(double x)
{
    const double t=Limit(x,0,1);
    return t*t*(3-2*t);
}
constexpr Point Lake=MapPosition(421,151);
constexpr Point PassSummit=MapPosition(340,334);
constexpr Point CityHub=MapPosition(1088,196);
constexpr Point SouthCoastMerge=MapPosition(311,847);
constexpr double DeckOffset=CarriagewayOffset*Scale;
constexpr double DeckHalf=8.75;
constexpr double SharedDeckHalf=DeckOffset+DeckHalf;
constexpr double LakeLevel=660, LakeRadius=92*Scale, LakeAspect=1.45;
inline double LakeDistance(Point p)
{
    const Point d=p-Lake;
    return Point{d.x,d.y*LakeAspect}.length();
}

// Elevation in metres. The pass traverses a sloping face with two rock spurs.
inline double NaturalElevation(Point p)
{
    const auto [x,y]=Plan(p);
    auto hill=[&](double cx,double cy,double rx,double ry) {
        const double u=(x-cx)/rx,v=(y-cy)/ry;
        return std::exp(-u*u-v*v);
    };
    const double alpine=728*hill(250,235,326,301)+212*hill(395,250,188,241);
    const double plateau=285*hill(826,213,285,230)+154*hill(1250,212,221,200);
    const double rolling=14*std::sin(p.x/420+p.y/470)+9*std::sin(p.y/245-p.x/574)
        +4*std::sin(p.x/183-p.y/165);
    const double uplands=Smooth((700-y)/260);
    const double pass=hill(373,357,123,148)*(31*std::sin((x-300)/54+(y-390)/110)-42);
    const double westernSlope=Smooth((630-x)/80)*Smooth((y-310)/64)*Smooth((660-y)/65);
    double z=alpine+plateau+pass+rolling*(.62+.44*uplands-.51*westernSlope)+uplands*74
        +73*hill(1085,527,210,117)+98*hill(545,535,145,98)+32*hill(562,392,88,89)-19*Smooth((y-733)/103);
    z+=47*hill(1342,635,106,91)+64*hill(834,479,122,100)
        +87*hill(246,584,188,154)+41*hill(346,681,145,74)+49*hill(1156,327,122,62);
    // Level the water crossing and ease into the climbing lakeside roads.
    const double bank=.87*std::max(0.,LakeDistance(p)-LakeRadius-60);
    const double change=.146*bank*bank/(bank+220);
    const double delta=z-(LakeLevel+18);
    const double blend=std::pow(std::pow(std::abs(delta),6)+std::pow(change,6)+1,1./6);
    z=LakeLevel+18+delta*change/blend;
    // Round the summit and smoothly join its flanks to the existing grade.
    // Blending heights by a smooth maximum keeps the slope bounded by
    // the steeper of the two surfaces, even at the tightest hairpins.
    const Point spur=p-PassSummit;
    const double flank=978-.22*(std::sqrt(spur.dot(spur)+68*68)-68);
    const double join=Limit(flank-z+45,0,90);
    z+=join*join/180+std::max(0.,flank-z-45);
    // Preserve the level spawn in the suburb, then rise toward the foothills.
    z-=10.61*hill(770,725,150,58);
    return z;
}

inline double Elevation(Point p)
{
    const Point d=p-CityHub;
    const double z=NaturalElevation(p);
    if(d.dot(d)>=1050*1050) return z;
    static const double plaza=NaturalElevation(CityHub);
    return plaza+Smooth((d.length()-575)/475)*(z-plaza);
}

inline double LowerRise(Point p)
{
    const Point d=p-CityHub;
    return d.dot(d)<440*440 ? 23*Smooth((440-d.length())/223) : 0.;
}

constexpr Point Overpasses[]={MapPosition(230,532),MapPosition(592,664),
    MapPosition(942,667),MapPosition(984,282)};
inline double DeckRise(Point p)
{
    // Height above the lower carriageways. Follow the angle around each
    // loop to descend from the upper viaduct onto the north-south deck.
    const Point offset=p-CityHub;
    if(offset.dot(offset)<600*600)
    {
        const double u=std::abs(offset.x),v=std::abs(offset.y);
        const double turn=Smooth((std::atan2(u,v)-.26)/1.05);
        const double weight=turn+(1-turn)*Smooth((100-v)/55);
        // The four outside ramps still share asphalt with the upper
        // carriageways for about 65 m. Start climbing only after the split.
        // Match both the elevation and the gradient of the circular
        // distributor at 350 m so its original banking is undisturbed.
        const double radius=offset.length();
        constexpr double blend=(596.-350.)/510.;
        const double t=Limit((535.-radius)/185.,0.,1.);
        const double upper=radius<350. ? 58*Smooth((596.-radius)/510.) :
            58*(Smooth(blend)*Smooth(t)-6*blend*(1-blend)*(185./510.)*t*t*(1.-t));
        return (upper-LowerRise(p))*weight;
    }
    for(const auto centre:Overpasses)
    {
        const Point d=p-centre;
        if(std::abs(d.x)<435 && std::abs(d.y)<435)
            return 17*Smooth((430-d.length())/285);
    }
    return 0;
}
struct Segment
{
    Point a,b,dir,leftJoin,rightJoin; // Offset vectors at the start and end.
    double length;
    int route;
    RoadKind kind;
    bool main() const { return kind==RoadKind::Main || kind==RoadKind::RiverBridge ||
        kind==RoadKind::Ramp || kind==RoadKind::Flyover; }
    bool carriageway() const { return kind==RoadKind::Flyover || kind==RoadKind::LowerDeck; }
    double startWidth=RoadHalf,endWidth=RoadHalf;
    bool insideEdge(int side) const
    {
        return kind==RoadKind::Flyover && (a.y-CityHub.y)*side<0;
    }
    bool sharedDeck() const
    {
        return kind==RoadKind::Flyover && std::abs((a.x+b.x)*.5-CityHub.x)<SharedSpan*Scale;
    }
    // Extend only the median side. Preserve the outer walls and ramp mouths.
    Point edge(int side,bool end) const
    {
        const Point p=end?b:a;
        double width=end?endWidth:startWidth;
        // Cut back only the buried half of each approach. Otherwise the
        // unpainted pavement sits on top of the other arm's white line.
        if(end && b.x==SouthCoastMerge.x && b.y==SouthCoastMerge.y && (side>0)==main())
            width=RoadHalf;
        if(insideEdge(side))
        {
            const double x=std::abs(p.x-CityHub.x)/Scale;
            width+=(DeckOffset-DeckHalf)*Smooth((SplitStart-x)/(SplitStart-SharedSpan));
        }
        return p+(end?rightJoin:leftJoin)*(width*side);
    }
    bool bridge() const
    {
        return kind==RoadKind::LakeBridge || kind==RoadKind::RiverBridge ||
            LowerRise(a)+(main() ? DeckRise(a) : 0.)>1;
    }
    // Each bore follows the curve and slope of its road.
    int tunnel() const
    {
        const auto [x,y]=Plan((a+b)*.5);
        if(kind==RoadKind::Local && x>562 && x<588 && y>388 && y<409) return 1;
        if(kind==RoadKind::Main && x>942 && x<978 && y>416 && y<442) return 2;
        if(kind==RoadKind::Main && x>1180 && x<1220 && y>841 && y<875) return 3;
        if(kind==RoadKind::Pass && x>468 && x<487 && y>242 && y<258) return 4;
        if(kind==RoadKind::Main && x>479 && x<500 && y>272 && y<293) return 5;
        if(kind==RoadKind::Local && x>97 && x<112 && y>482 && y<494) return 6;
        return 0;
    }
    Point project(Point p) const { return a+dir*Limit((p-a).dot(dir),0,length); }
};

inline const std::vector<Segment>& Roads()
{
    // East is +X, south is +Y. Reuse junction coordinates across routes.
    static const auto roads=[] {
        std::vector<Segment> result;
        int route=0;
        auto path=[&](RoadKind kind,bool loop,std::initializer_list<Point> nodes) {
            std::vector<Point> pts;
            const int n=int(nodes.size());
            std::vector<Point> k;
            for(auto p:nodes) k.push_back(MapPosition(p.x,p.y));
            for(int i=0;i<(loop?n:n-1);++i)
            {
                const Point a=k[i],b=k[(i+1)%n];
                const Point before=i ? k[i-1] : (loop?k[n-1]:a*2-b);
                const Point after=i+2<n ? k[i+2] : (loop?k[(i+2)%n]:b*2-a);
                // Cubic Hermite pieces passing exactly through each junction.
                const double span=(b-a).length();
                auto tangent=[&](Point first,Point second) {
                    const Point sum=first*(1/first.length())+second*(1/second.length());
                    return sum*(span/std::max(.4,sum.length()));
                };
                const Point u=tangent(a-before,b-a);
                // Approach the eastern roundabout from outside its rim. The
                // extrapolated tangent used to cross it 105 m before the exit.
                const bool eastEntry=kind==RoadKind::Local && (b-MapPosition(978,610)).length()<.01 &&
                    (a-MapPosition(972,645)).length()<.01;
                const Point v=eastEntry ? Point{-.32,-.84}*span : tangent(b-a,after-b);
                const int count=int(std::ceil((b-a).length()/11));
                for(int j=0;j<count;j++)
                {
                    const double t=double(j)/count;
                    Point p=a+(b-a)*(t*t*(3-2*t))+u*(t*(1-t)*(1-t))-v*(t*t*(1-t));
                    pts.push_back(p);
                }
            }
            // Weld the two local roads north of the viaduct without adding
            // segments. Saved lanes and routes keep the same edge indices.
            if(kind==RoadKind::Local)
            {
                constexpr Point junction=MapPosition(602,643);
                for(int i=5;i+5<int(pts.size());++i)
                {
                    const auto move=junction-pts[i];
                    if(move.dot(move)>25.) continue;
                    for(int j=-4;j<=4;++j) pts[i+j]=pts[i+j]+move*Smooth(1.-std::abs(j)*.2);
                    pts[i]=junction;
                    break;
                }
            }
            if(!loop) pts.push_back(k[n-1]);
            const int size=int(pts.size());
            auto dir=[&](int i) {
                const Point d=pts[(i+1)%size]-pts[i];
                return d*(1/d.length());
            };
            auto join=[&](int i) {
                if(!loop && i==0) return dir(0).normal();
                if(!loop && i==size-1) return dir(i-1).normal();
                const Point p=dir((i+size-1)%size),q=dir(i);
                return (p+q).normal()*(1/(1+p.dot(q)));
            };
            const double half=kind==RoadKind::Main || kind==RoadKind::RiverBridge ? HighwayHalf :
                (kind==RoadKind::Circle ? 10. :
                (kind==RoadKind::Flyover || kind==RoadKind::LowerDeck ? DeckHalf : RoadHalf));
            auto width=[&](int i) {
                if(!loop && (i==0 || i==size-1)) return half;
                const int prev=(i+size-1)%size;
                const double curvature=(dir(i)-dir(prev)).length()/
                    (.5*((pts[i]-pts[prev]).length()+(pts[(i+1)%size]-pts[i]).length()));
                const double t=Limit((curvature-.0023)/.0024,0,1);
                double base=half;
                if(route==0)
                {
                    const auto [x,y]=Plan(pts[i]);
                    if(x>500 && x<550)
                        base+=(HighwayHalf-RoadHalf)*Smooth((y-92)/8)*Smooth((134-y)/7);
                    if(y>465 && y<482)
                        base+=(HighwayHalf-RoadHalf)*Smooth((x-29)/3)*Smooth((78-x)/9);
                }
                const double width=base+2.4*t*t*(3-2*t);
                if(route!=0) return width;
                // Carry the entire highway mouth inside the coastal strip.
                // Otherwise its two exposed corners need short transverse
                // rails, including one that cuts across the sea wall.
                const double distance=(pts[i]-SouthCoastMerge).length();
                return width+(HighwayHalf-width)*Smooth((80.-distance)/60.);
            };
            for(int i=0;i<(loop?size:size-1);i++)
            {
                const int j=(i+1)%size;
                const auto [x,y]=Plan((pts[i]+pts[j])*.5);
                const bool isthmus=route==0 && x>510 && x<544 && y>100 && y<127;
                const bool headland=route==0 && x>32 && x<69 && y>465 && y<482;
                result.push_back({pts[i],pts[j],dir(i),join(i),join(j),(pts[j]-pts[i]).length(),
                    route,(isthmus || headland) ? RoadKind::Main : kind,width(i),width(j)});
            }
            ++route;
        };
        TraceIsland<Point>(path);
        // Give the highway and coast a single miter across the junction.
        // The asphalt and the inset fog lines now share the same vertices.
        const auto coast=std::find_if(result.begin(),result.end(),[](const Segment& s) {
            return s.route==0 && (s.a-SouthCoastMerge).length()<.001;
        });
        const auto highway=std::find_if(result.begin(),result.end(),[](const Segment& s) {
            return s.main() && (s.b-SouthCoastMerge).length()<.001;
        });
        if(coast!=result.end() && coast!=result.begin() && highway!=result.end())
        {
            const Point p=highway->dir,q=coast->dir;
            const auto miter=(p+q).normal()*(1./(1.+p.dot(q)));
            highway->rightJoin=coast->leftJoin=(coast-1)->rightJoin=miter;
        }
        return result;
    }();
    return roads;
}

struct RoadHit
{
    Point centre,dir;
    double distance,halfWidth=RoadHalf;
    const Segment* segment=nullptr;
    bool main() const { return segment && segment->main(); }
    // At the end of the shared span the closest obstacle can be the nose
    // of the splitter straight ahead, rather than a side rail.
    double railClearance(Point p,Point* outward=nullptr) const
    {
        const double gap=halfWidth-distance;
        if(segment->sharedDeck())
        {
            const double sign=p.x<CityHub.x?-1.:1.;
            const Point toNose=CityHub+Point{sign*SharedSpan*Scale,0}-p;
            const double range=toNose.length();
            if(range<gap)
            {
                if(outward) *outward=range>1e-6 ? toNose*(1/range) : Point{sign,0};
                return range;
            }
        }
        if(outward) *outward=distance>0 ? (p-centre)*(1/distance) : Point{};
        return gap;
    }
    double facing(double yaw) const
    {
        return std::remainder(dir.heading()+(std::cos(yaw-dir.heading())<0 ? Pi : 0),2*Pi);
    }
};
// Bounding boxes over contiguous stretches keep both driving and terrain
// sampling local without losing the exact closest segment far from the road.
class RoadIndex
{
    struct Node
    {
        Point lo,hi;
        int first,last,left=-1,right=-1,route=-1;
        double distance2(Point p) const
        {
            const Point d=p-Point{Limit(p.x,lo.x,hi.x),Limit(p.y,lo.y,hi.y)};
            return d.dot(d);
        }
    };
    const std::vector<Segment>& roads=Roads();
    std::vector<Node> nodes;
    int build(int first,int last)
    {
        const int index=int(nodes.size());
        Node n{roads[first].a,roads[first].a,first,last};
        nodes.push_back(n);
        if(roads[first].route==roads[last-1].route) n.route=roads[first].route;
        for(int i=first;i<last;i++)
        {
            for(Point p:{roads[i].a,roads[i].b})
            {
                n.lo.x=std::min(n.lo.x,p.x); n.lo.y=std::min(n.lo.y,p.y);
                n.hi.x=std::max(n.hi.x,p.x); n.hi.y=std::max(n.hi.y,p.y);
            }
        }
        if(last-first>8)
        {
            n.left=build(first,(first+last)/2);
            n.right=build((first+last)/2,last);
        }
        nodes[index]=n;
        return index;
    }
    void query(int index, Point p,int skip,bool ring,int layer,RoadHit& hit,double& best) const
    {
        const auto& n=nodes[index];
        if((skip>=0 && n.route==skip) || (ring && n.route>0) || n.distance2(p)>=best) return;
        if(n.left>=0)
        {
            const bool left=nodes[n.left].distance2(p)<nodes[n.right].distance2(p);
            query(left?n.left:n.right,p,skip,ring,layer,hit,best);
            query(left?n.right:n.left,p,skip,ring,layer,hit,best);
            return;
        }
        for(int i=n.first;i<n.last;i++)
        {
            const Segment& s=roads[i];
            if(s.route==skip || (ring && s.route!=0) || (layer>=0 && int(s.main())!=layer)) continue;
            const Point c=s.project(p),d=p-c;
            const double r=d.dot(d);
            if(r<best) { best=r; hit.segment=&s; hit.centre=c; hit.dir=s.dir;
                hit.halfWidth=s.startWidth+(s.endWidth-s.startWidth)*Limit((c-s.a).dot(s.dir)/s.length,0,1); }
        }
    }
public:
    RoadIndex() { build(0,int(roads.size())); }
    RoadHit nearest(Point p,int skip,bool ring,int layer) const
    {
        double best=1e60;
        RoadHit hit{};
        query(0,p,skip,ring,layer,hit,best);
        hit.distance=std::sqrt(best);
        return hit;
    }
};
inline RoadHit Nearest(Point p,int skipRoute=-1,bool ringOnly=false,int layer=-1)
{
    static const RoadIndex index;
    return index.nearest(p,skipRoute,ringOnly,layer);
}
inline RoadHit DrivingRoad(Point p,bool main)
{
    auto hit=Nearest(p,-1,false,DeckRise(p)>4 ? int(main) : -1);
    const auto& s=*hit.segment;
    if(s.sharedDeck())
    {
        // Treat the two guide paths as a single drivable surface, including
        // the centre stripe. There is no collision plane between the lanes.
        hit.centre.y=CityHub.y;
        hit.distance=(p-hit.centre).length();
        hit.halfWidth=SharedDeckHalf;
    }
    else if(s.kind==RoadKind::Flyover && std::abs(hit.centre.x-CityHub.x)<SplitStart*Scale &&
            std::abs(p.y-CityHub.y)<DeckOffset)
    {
        // Match the straight edges of the taper triangles on the approaches.
        const int side=s.a.y>CityHub.y?-1:1;
        const double t=Limit((hit.centre.x-s.a.x)/s.length,0,1);
        const double edgeY=s.edge(side,false).y*(1-t)+s.edge(side,true).y*t;
        hit.halfWidth=std::abs(edgeY-hit.centre.y);
    }
    return hit;
}
inline double RoadProfile(Point p,bool main)
{
    return Elevation(p)+LowerRise(p)+(main ? DeckRise(p) : 0.);
}
inline double Surface(Point p,bool main)
{
    const double base=RoadProfile(p,main);
    const auto [x,y]=Plan(p);
    if(main ? (p-CityHub).length()>355 : (x<232 || x>460 || y<232 || y>496)) return base;
    // Follow the centreline on a mountain shelf or descending flyover.
    // Ease the crossfall back to the shared surface at each merge.
    const auto hit=Nearest(p,-1,false,main?1:-1);
    if(hit.segment->kind!=(main?RoadKind::Ramp:RoadKind::Pass) || hit.distance>26) return base;
    const double clear=Smooth((Nearest(hit.centre,hit.segment->route).distance-18)/45);
    const double weight=.88*clear*(main?1.:Smooth((460-x)/8))*Smooth((26-hit.distance)/13);
    return base+weight*(RoadProfile(hit.centre,main)-base);
}
inline Point Gradient(Point p,bool main=false)
{
    return {(Surface({p.x+1,p.y},main)-Surface({p.x-1,p.y},main))*.5,
            (Surface({p.x,p.y+1},main)-Surface({p.x,p.y-1},main))*.5};
}
inline bool FarFromRoad(const RoadHit& hit,double z)
{
    return hit.distance>RecoveryDistance || z<Surface(hit.centre,hit.main())-FallDepth;
}
}
