#pragma once
#include "Driveway.h"
#include <array>

namespace RivWay
{
// A bay is oriented so the service road is always on its right. The two
// mouths stay open to either direction of travel. Dimensions are in metres.
struct ServiceBay
{
    Point origin,forward;
    int side;
    double edge;
    static constexpr double Reach=110,Full=43,Width=11,Divider=23;
    static constexpr double PumpHalf=8.38,Drums=1.65,DrumOffset=.839;
    // Dimensions shared with the two dispenser islands of SM_Fuel.
    static constexpr double IslandOffset=4.52,PlinthRadius=.51,PlinthLength=8.30;
    static constexpr double IslandFace=IslandOffset-.4295,PlinthAxis=IslandFace+PlinthRadius;
    static constexpr double FenceOffset=.491;
    Point At(double along,double across) const { return origin+forward*along+forward.normal()*across; }
    Point Pump() const { return At(0,edge+6); }
    double Along(Point p) const { return (p-origin).dot(forward); }
    double Extra(Point p) const
    {
        // Weld the taper to the road before its two edges become closer
        // than the precision of the cooked collision mesh. Both adjacent
        // sections, the shoulder and the physical rails use this endpoint.
        const double width=Width*Smooth((Reach-std::abs(Along(p)))/(Reach-Full));
        return width<.005 ? 0. : width;
    }
    Point Fence(double x) const { return At(x,edge+FenceOffset); }
    template<class Panel,class Join> void Panels(Panel panel,Join join) const
    {
        const double step=Divider/5.;
        for(int i=-5;i<5;++i)
        {
            // Only the middle is closed. Each open end terminates at a
            // bank of three impact drums, clear of the through lanes.
            panel(Fence(i*step+(i==-5 ? Drums : 0.)),Fence((i+1)*step-(i==4 ? Drums : 0.)));
            if(i!=-5) join(Fence(i*step));
        }
    }
    struct DeckFrame
    {
        Point origin,forward,across,up;
        double scale;
        Point Map(double x,double y,double z) const
        {
            return origin+forward*(x*scale)+across*y+up*z;
        }
    };
    DeckFrame PumpFrame(bool upper) const
    {
        const Point originOnDeck=Pump(),grade=Gradient(originOnDeck,upper);
        const double pitch=grade.dot(forward),along=1./std::hypot(1.,pitch);
        const double vertical=1./std::sqrt(1.+grade.dot(grade));
        return {originOnDeck,forward,(forward.normal()+grade.normal()*pitch)*(along*vertical),
                grade*(-vertical),along};
    }
    double Clearance(Point p,const RoadHit& road,Point& normal) const
    {
        // Follow the flared shoulder, then resolve against the nearest
        // point of the rounded divider, including its two exposed ends.
        const Point right=forward.normal();
        double x=Along(road.centre);
        double across=(p-road.centre).dot(right);
        if(across<0) return road.railClearance(p,&normal);
        const double t=Limit((Reach-std::abs(x))/(Reach-Full),0.,1.);
        const double slope=(x<0 ? 1. : -1.)*Width*6*t*(1-t)/(Reach-Full);
        const double scale=1/std::sqrt(1+slope*slope);
        const double outer=(road.halfWidth+Width*Smooth(t)-road.distance)*scale;
        normal=(road.dir.normal()*side-forward*slope)*scale;
        const Point to=Fence(Limit(Along(p),-Divider,Divider))-p;
        const double distance=to.length();
        double gap=outer;
        if(distance-.24<gap)
        {
            normal=distance>.0001 ? to*(1/distance) : right;
            gap=distance-.24;
        }
        // Inside the slip road, the back of a pump island is a separate
        // boundary. Use the same sloped bed as the contact solver even
        // on the sheltered side between the divider and the plinth.
        if(std::abs(Along(p))<PumpHalf+3.)
        {
            const auto frame=PumpFrame(road.main());
            const double half=PlinthLength*frame.scale+std::abs(frame.across.dot(forward))*PlinthRadius+
                              std::abs(frame.up.dot(forward))*.184;
            const double width=PlinthRadius*frame.across.dot(right)+std::abs(frame.up.dot(right))*.184;
            for(int sign:{-1,1})
            {
                const auto v=frame.Map(0,PlinthAxis*sign,.126)-p;
                const auto a=v.dot(forward),b=v.dot(right);
                const auto u=std::abs(a)-half,w=std::abs(b)-width;
                const auto reach=forward*(a-Limit(a,-half,half))+right*(b-Limit(b,-width,width));
                const double outside=reach.length();
                const double contact=outside+std::min(0.,std::max(u,w));
                if(contact>=gap) continue;
                normal=outside>1.e-7 ? reach*(1./outside) :
                    u>w ? forward*(a<0 ? -1. : 1.) : right*(b<0 ? -1. : 1.);
                gap=contact;
            }
        }
        return gap;
    }
};

// Surveyed on open road sections, away from junctions and elevated decks.
// Indices match the original stations so saved destinations remain valid.
constexpr int StationCount=44;
inline const std::array<ServiceBay,StationCount>& ServiceBays()
{
    static const auto bays=[] {
        constexpr struct { double x,y; int side; } sites[]={
            {442.46711,832.78473,-1}, {766.43883,788.86238,-1}, {1084.47463,849.23495,-1},
            {1375.98855,774.95155,-1}, {1479.41942,532.07750,-1}, {1482.72475,253.44867,-1},
            {1236.89989,40.73001,-1}, {908.16697,96.06007,-1}, {599.31741,114.32073,-1},
            {280.16345,107.40141,-1}, {119.54714,206.17316,-1}, {949.53835,646.23604,1},
            {182.60257,534.59982,1}, {531.31890,164.15264,-1}, {582.59439,357.36221,-1},
            {1435.19594,376.34998,-1}, {1068.76553,629.12399,1}, {1011.90948,394.39044,-1},
            {1322.21636,704.97695,-1}, {516.22390,679.54502,1}, {153.37547,781.94544,-1},
            {1240.83769,451.73256,-1}, {780.26502,335.08932,-1}, {1051.32527,288.74901,-1},
            {311.77470,278.28190,-1}, {754.18459,578.17468,-1}, {63.27169,380.89962,-1},
            {325.22194,754.20056,1}, {1375.36307,87.56775,-1}, {766.35868,145.76255,1},
            {931.98851,823.84072,-1}, {427.78149,44.33288,-1}, {412.46737,476.77443,-1},
            {250.06005,257.17070,1}, {905.45562,238.99634,-1}, {1209.90539,891.83512,-1},
            {622.64546,564.26474,-1}, {621.07429,784.25437,-1}, {1041.87602,91.77221,-1},
            {507.84992,343.52943,1}, {849.70856,449.63340,1}, {74.46143,567.79618,-1},
            {1361.95798,505.75776,1}, {1186.10850,695.65853,1},
        };
        static_assert(sizeof(sites)/sizeof(sites[0])==StationCount);
        std::array<ServiceBay,StationCount> out{};
        int n=0;
        for(const auto& site:sites)
        {
            const auto road=Nearest(MapPosition(site.x,site.y));
            out[n++]={road.centre,road.dir*site.side,site.side,road.halfWidth};
        }
        return out;
    }();
    return bays;
}

inline const ServiceBay* ServiceAt(const Segment& s)
{
    // Indexed by the same segment as DrivingRoad. This runs at every contact
    // sample, so no spatial scan should be needed during a drive.
    static const auto index=[] {
        std::vector<const ServiceBay*> result(Roads().size(),nullptr);
        for(const auto& bay:ServiceBays())
        {
            const int route=Nearest(bay.origin).segment->route;
            for(const auto& road:Roads())
            {
                if(road.route!=route) continue;
                const Point d=(road.a+road.b)*.5-bay.origin;
                if(d.dot(d)<126*126) result[&road-Roads().data()]=&bay;
            }
        }
        return result;
    }();
    return index[&s-Roads().data()];
}
inline Point BayEdge(const Segment& s,int side,bool end)
{
    const auto* bay=ServiceAt(s);
    Point p=s.edge(side,end);
    if(!bay || bay->side!=side) return p;
    return p+(end ? s.rightJoin : s.leftJoin)*(side*bay->Extra(end ? s.b : s.a));
}
}
