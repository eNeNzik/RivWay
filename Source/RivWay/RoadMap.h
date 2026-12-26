#pragma once
#include <cmath>
#include <vector>
#include <initializer_list>

namespace RivWay
{
constexpr double Pi = 3.14159265358979323846;
constexpr double RoadHalf = 7.5;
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

struct Segment
{
    Point a,b,dir,leftJoin,rightJoin; // Offset vectors at the start and end.
    double length;
    int route;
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
            const auto* k=nodes.begin();
            for(int i=0;i<(loop?n:n-1);++i)
            {
                const Point a=k[i],b=k[(i+1)%n];
                const Point before=i ? k[i-1] : (loop?k[n-1]:a*2-b);
                const Point after=i+2<n ? k[i+2] : (loop?k[(i+2)%n]:b*2-a);
                // Cubic Hermite pieces passing exactly through each junction.
                const Point u=(b-before)*.5, v=(after-a)*.5;
                const int count=int(std::ceil((b-a).length()/9));
                for(int j=0;j<count;j++)
                {
                    const double t=double(j)/count;
                    pts.push_back(a+(b-a)*(t*t*(3-2*t))+u*(t*(1-t)*(1-t))-v*(t*t*(1-t)));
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
            for(int i=0;i<(loop?size:size-1);i++)
            {
                const int j=(i+1)%size;
                result.push_back({pts[i],pts[j],dir(i),join(i),join(j),(pts[j]-pts[i]).length(),route});
            }
            ++route;
        };
        // Coast, eastern farmland, desert, northern ridge, western cliffs.
        path({{-210,-30},{-105,0},{-60,0},{60,0},{110,0},{205,-48},{330,-28},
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
    double distance;
    double facing(double yaw) const
    {
        return std::remainder(dir.heading()+(std::cos(yaw-dir.heading())<0 ? Pi : 0),2*Pi);
    }
};
inline RoadHit Nearest(Point p,int skipRoute=-1)
{
    RoadHit hit{{},{},1e30};
    double best=1e60;
    for(const auto& s:Roads())
    {
        if(s.route==skipRoute) continue;
        const Point c=s.project(p),d=p-c;
        const double r=d.dot(d);
        if(r<best) { best=r; hit.centre=c; hit.dir=s.dir; }
    }
    hit.distance=std::sqrt(best);
    return hit;
}
}
