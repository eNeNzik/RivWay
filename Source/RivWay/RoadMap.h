#pragma once
#include <cmath>
#include <algorithm>
#include <vector>
#include <initializer_list>

namespace RivWay
{
constexpr double Pi = 3.14159265358979323846;
constexpr double RoadHalf = 7.5;
constexpr double ScaleEast=10.3, ScaleSouth=17.5;
constexpr double RecoveryDistance=RoadHalf+22, FallDepth=12;
constexpr double SeaLevel=-19;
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

inline Point MapPosition(double x,double y) { return {x*ScaleEast,y*ScaleSouth}; }

// A shared height field keeps every branch at the same level at junctions.
inline double Elevation(Point p)
{
    const double x=p.x, y=p.y;
    auto hill=[&](double cx,double cy,double rx,double ry) {
        const double u=(x-cx)/rx,v=(y-cy)/ry;
        return std::exp(-u*u-v*v);
    };
    const double ridge=570*hill(-4800,-11600,4150,4760)+210*hill(2300,-12300,3700,4400);
    const double rolls=12*std::sin(x/370+y/480)+8*std::sin(y/267-x/552)
        +4*std::sin(x/156+y/315)+4*std::sin(y/180);
    const double inland=Limit((-y+600)/4800,0,1);
    return 52*hill(-5376,-14594,900,1000)+36*hill(-3650,-10100,1900,1700)-24*hill(-5800,-10400,1700,1900)
        +32*hill(4300,-4700,2000,1600)-16*hill(1100,-4200,1300,1600)+ridge+inland*inland*(3-2*inland)*67 + rolls*(.65+inland*.35)
        +22*hill(1950,-1200,1050,1500)-2.3;
}
inline Point Gradient(Point p)
{
    return {(Elevation({p.x+1,p.y})-Elevation({p.x-1,p.y}))*.5,
            (Elevation({p.x,p.y+1})-Elevation({p.x,p.y-1}))*.5};
}

struct Segment
{
    Point a,b,dir,leftJoin,rightJoin; // Offset vectors at the start and end.
    double length;
    int route;
    double startWidth=RoadHalf,endWidth=RoadHalf;
    Point project(Point p) const { return a+dir*Limit((p-a).dot(dir),0,length); }
};

inline const std::vector<Segment>& Roads()
{
    // East is +X, south is +Y. Reuse junction coordinates across routes.
    static const auto roads=[] {
        std::vector<Segment> result;
        int route=0;
        auto path=[&](std::initializer_list<Point> nodes,bool loop=false) {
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
                const Point u=(b-before)*.5, v=(after-a)*.5;
                const int count=int(std::ceil((b-a).length()/11));
                for(int j=0;j<count;j++)
                {
                    const double t=double(j)/count;
                    Point p=a+(b-a)*(t*t*(3-2*t))+u*(t*(1-t)*(1-t))-v*(t*t*(1-t));
                    // Secondary bends on long runs fade out with zero slope at both ends.
                    const double span=(b-a).length();
                    if(span>920 && !(route==0 && i<=3))
                    {
                        const double w=std::sin(Pi*t);
                        p=p+(b-a).normal()*(.024*w*w*std::sin(3*Pi*t+i));
                    }
                    pts.push_back(p);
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
            auto width=[&](int i) {
                if(!loop && (i==0 || i==size-1)) return RoadHalf;
                const int prev=(i+size-1)%size;
                const double curvature=(dir(i)-dir(prev)).length()/
                    (.5*((pts[i]-pts[prev]).length()+(pts[(i+1)%size]-pts[i]).length()));
                const double t=Limit((curvature-.0023)/.0024,0,1);
                return RoadHalf+2.4*t*t*(3-2*t);
            };
            for(int i=0;i<(loop?size:size-1);i++)
            {
                const int j=(i+1)%size;
                result.push_back({pts[i],pts[j],dir(i),join(i),join(j),(pts[j]-pts[i]).length(),route,width(i),width(j)});
            }
            ++route;
        };
        // Coast, eastern farmland, desert, northern ridge, western cliffs.
        path({{-210,-30},{-105,0},{-22,0},{12,0},{31,0},{55,-6},{78,-5},{110,0},{205,-48},{330,-28},
            {470,-70},{615,-52},{690,-160},{760,-255},{725,-355},{785,-470},
            {730,-585},{750,-720},{660,-820},{535,-875},{415,-840},{275,-890},
            {130,-853},{-20,-916},{-200,-865},{-340,-900},{-480,-848},{-610,-800},
            {-690,-695},{-755,-620},{-715,-528},{-790,-440},{-720,-340},
            {-735,-242},{-630,-175},{-550,-75},{-425,-90},{-340,-14}},true);
        // Cross-island highway.
        path({{-790,-440},{-628,-424},{-475,-377},{-300,-403},{-150,-460},
            {5,-435},{198,-495},{365,-453},{550,-490},{730,-585}});
        // Forest and the switchback climb to the lake.
        path({{-425,-90},{-450,-200},{-382,-290},{-475,-377},{-417,-443},
            {-540,-490},{-560,-535},{-390,-552},{-352,-603},{-500,-635},
            {-492,-692},{-336,-727},{-340,-900}});
        path({{-690,-695},{-594,-737},{-492,-692}});
        // Canyon and desert.
        path({{-336,-727},{-195,-765},{-43,-702},{115,-754},{270,-695},
            {440,-737},{595,-684},{730,-585}});
        path({{-150,-460},{-112,-593},{-43,-702},{-20,-916}});
        path({{198,-495},{250,-594},{270,-695},{415,-840}});
        // South loop with a village and farm links.
        path({{-630,-175},{-450,-200},{-274,-164},{-133,-228},{12,-198},
            {160,-260},{308,-223},{476,-303},{625,-268},{760,-255}});
        path({{110,0},{99,-120},{160,-260},{125,-378},{198,-495}});
        path({{470,-70},{407,-172},{476,-303},{550,-490}});
        path({{-133,-228},{-96,-326},{5,-435}});
        path({{-274,-164},{-210,-30}});
        return result;
    }();
    return roads;
}

struct RoadHit
{
    Point centre,dir;
    double distance,halfWidth=RoadHalf;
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
    void query(int index, Point p,int skip,bool ring,RoadHit& hit,double& best) const
    {
        const auto& n=nodes[index];
        if((skip>=0 && n.route==skip) || (ring && n.route>0) || n.distance2(p)>=best) return;
        if(n.left>=0)
        {
            const bool left=nodes[n.left].distance2(p)<nodes[n.right].distance2(p);
            query(left?n.left:n.right,p,skip,ring,hit,best);
            query(left?n.right:n.left,p,skip,ring,hit,best);
            return;
        }
        for(int i=n.first;i<n.last;i++)
        {
            const Segment& s=roads[i];
            if(s.route==skip || (ring && s.route!=0)) continue;
            const Point c=s.project(p),d=p-c;
            const double r=d.dot(d);
            if(r<best) { best=r; hit.centre=c; hit.dir=s.dir;
                hit.halfWidth=s.startWidth+(s.endWidth-s.startWidth)*Limit((c-s.a).dot(s.dir)/s.length,0,1); }
        }
    }
public:
    RoadIndex() { build(0,int(roads.size())); }
    RoadHit nearest(Point p,int skip,bool ring) const
    {
        double best=1e60;
        RoadHit hit{};
        query(0,p,skip,ring,hit,best);
        hit.distance=std::sqrt(best);
        return hit;
    }
};
inline RoadHit Nearest(Point p,int skipRoute=-1,bool ringOnly=false)
{
    static const RoadIndex index;
    return index.nearest(p,skipRoute,ringOnly);
}
inline bool FarFromRoad(const RoadHit& hit,double z)
{
    return hit.distance>RecoveryDistance || z<Elevation(hit.centre)-FallDepth;
}
}
