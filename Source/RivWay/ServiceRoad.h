#pragma once
#include "Driveway.h"
#include "RoadMargin.h"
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
    double Extra(Point p) const { return Width*Smooth((Reach-std::abs(Along(p)))/(Reach-Full)); }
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
inline const Margin::Profile& EdgeOf(const Segment& s,int side)
{
    static const auto all=Margin::Survey([](const Segment& piece) {
        return ServiceAt(piece)!=nullptr || DrivewayAt(piece)!=nullptr;
    });
    return all[&s-Roads().data()][side>0];
}

inline Point MarginEdge(const Segment& s,int side,bool end)
{
    return BayEdge(s,side,end)+(end ? s.rightJoin : s.leftJoin)*(side*EdgeOf(s,side).Run(end ? 1. : 0.));
}
// The driving edge is shared with the gravel. Subsequent rows rise
// through the toe, the eroded crest and the outside edge of the fill.
// Coarse terrain, plant placement and collision all use metres.
struct BankStrip
{
    static constexpr int Maximum=9;
    static constexpr double Widths[]={0.,.014,.035,.069,.126,.219,.324,.664,1.021,
                                       1.406,1.774,2.142,2.497,2.83,3.16,3.5};
    static constexpr int Steps=int(std::size(Widths))-1;
    struct Node
    {
        Point p;
        double z;
        // Crossfall above the road gradient, measured on this vertical.
        double rise;
    };
    struct Section
    {
        Node row[Steps+1];
    };
    int count;
    Point a,b,na,nb;
    int side;
    const Segment& road;
    const Margin::Profile& form;
    BankStrip(const Segment& s,int sign)
        :count(1),a(MarginEdge(s,sign,false)),b(MarginEdge(s,sign,true)),
         na(s.leftJoin*sign),nb(s.rightJoin*sign),side(sign),road(s),form(EdgeOf(s,sign))
    {
        if(form.Natural())
            count=std::clamp(int(std::ceil((b-a).length()/2.784)),2,Maximum);
    }
    Section Make(int j) const
    {
        const double t=double(j)/count;
        const auto spot=a+(b-a)*t;
        const auto normal=na+(nb-na)*t;
        const double rise=form.Rise(t);
        // Sample continuous noise at the joins as well as within a span.
        // Only the interior moves. The two borders connect to the gravel
        // and the outer fill without needing skirts or collision offsets.
        const double x=Relief::Noise(spot*(1./4.57));
        const double y=Relief::Noise(spot*(1./9.777)+Point{52.3,-11.7});
        const double z=Relief::Noise(spot*(1./2.16)+Point{-15.9,27.3});
        const double crest=Limit(rise*.392,.39,.794)*(.307*x+.348*y+.145*z);
        const double lip=Limit(.033*x+.009*z,-.009,.04);
        const double z0=Surface(a,road.main()),z1=Surface(b,road.main());
        const double y0=Surface(a+na*3.5,road.main()),y1=Surface(b+nb*3.5,road.main());
        const double laneZ=z0+(z1-z0)*t,fillZ=y0+(y1-y0)*t;
        auto vertex=[&](double distance,double erosion)
        {
            const Point p=spot+normal*distance;
            // A switchback can have two equally near road projections.
            // Continue the edge between the surveyed crossfall endpoints
            // so the bank cannot jump to the grade of the other lane.
            const double height=form.Bed(t,distance)+erosion;
            return Node{p,laneZ+(fillZ-laneZ)*(distance/3.5)+height,height};
        };
        Section out{};
        for(int i=0;i<=Steps;++i)
        {
            const double f=Widths[i]/3.5;
            const double r=std::max(0.,(Widths[i]-.324)/(3.5-.324));
            const double u=r*(1.-r);
            const double relief=4.*f*(1.-f)*lip+16.*u*u*crest;
            out.row[i]=vertex(Widths[i],std::min(1.,rise)*relief);
        }
        return out;
    }
    const Section& Shape(int j) const
    {
        // Sample geometry once. The bot index, landscape and foliage
        // can consume hundreds of thousands of the same sections.
        struct Strips { std::vector<size_t> first; std::vector<Section> rows; };
        static const auto cache=[] {
            Strips baked;
            baked.first.reserve(Roads().size()*2);
            baked.rows.reserve(Roads().size()*9);
            for(const auto& s:Roads()) for(int sign:{-1,1})
            {
                const BankStrip strip(s,sign);
                baked.first.push_back(baked.rows.size());
                for(int k=0;k<=strip.count;++k) baked.rows.push_back(strip.Make(k));
            }
            return baked;
        }();
        return cache.rows[cache.first[2*size_t(&road-Roads().data())+size_t(side>0)]+size_t(j)];
    }
    template<class Emit> void Each(Emit emit) const
    {
        const Section* start=&Shape(0);
        for(int j=1;j<=count;++j)
        {
            const Section& end=Shape(j);
            emit(j-1,*start,end);
            start=&end;
        }
    }
    GroundPatch SurfaceAt(Point p) const
    {
        // The fraction along the verge is measured between the two
        // skewed join vectors. Find the containing interval on a bend.
        int i=0;
        for(;i<count-1;++i)
        {
            const auto& end=Shape(i+1);
            if((end.row[Steps].p-end.row[0].p).normal().dot(p-end.row[0].p)*side>0.) break;
        }
        const auto& start=Shape(i);
        const auto& finish=Shape(i+1);
        int row=0;
        if(form.Raised())
        {
            while(row<Steps-1)
            {
                const auto edge=start.row[row+1].p;
                if((finish.row[row+1].p-edge).normal().dot(p-edge)*side<=0.) break;
                ++row;
            }
        }
        const int next=form.Raised() ? row+1 : Steps;
        const auto lo=start.row[row],hi=finish.row[next];
        const auto diagonal=hi.p-lo.p;
        const bool outside=diagonal.normal().dot(p-lo.p)*side>0;
        const auto corner=outside ? start.row[next] : finish.row[row];
        const auto leg=corner.p-lo.p;
        const double det=diagonal.normal().dot(leg);
        if(std::abs(det)<.000001) return {lo.z,{}};
        const auto grade=(diagonal.normal()*(corner.z-lo.z)-leg.normal()*(hi.z-lo.z))*(1./det);
        return {lo.z+(p-lo.p).dot(grade),grade};
    }
};

inline GroundPatch BankSurface(const Segment& s,int side,Point p)
{
    return BankStrip(s,side).SurfaceAt(p);
}

inline double MarginAt(const RoadHit& hit,Point p)
{
    const auto& s=*hit.segment;
    const int side=(p-hit.centre).dot(s.dir.normal())>0 ? 1 : -1;
    return EdgeOf(s,side).Run(Limit((hit.centre-s.a).dot(s.dir)/s.length,0,1));
}

// Amount of tyre contact with gravel or turf, excluding stations, junction
// tapers and bridge decks. Used by the common player and bot tyre model.
inline double ShoulderLoad(const RoadHit& hit,Point p)
{
    const double offset=hit.distance-hit.halfWidth;
    if(offset<-.73 || MarginAt(hit,p)<.16) return 0.;
    return Smooth((offset+.73)/1.92);
}

inline double Clearance(const RoadHit& road,Point p,Point& outward)
{
    if(road.distance>road.halfWidth-2.5)
    {
        if(const auto* bay=ServiceAt(*road.segment)) return bay->Clearance(p,road,outward);
        if(const auto* entry=DrivewayAt(*road.segment)) return entry->Clearance(p,road,outward);
        const auto& s=*road.segment;
        const int side=(p-road.centre).dot(s.dir.normal())>0 ? 1 : -1;
        const auto& rim=EdgeOf(s,side);
        if(rim.Loose())
        {
            const Point a=s.edge(side,false)+s.leftJoin*(side*rim.start);
            const Point b=s.edge(side,true)+s.rightJoin*(side*rim.end);
            const Point wall=b-a;
            outward=wall.normal()*(side/std::max(.001,wall.length()));
            return (a-p).dot(outward);
        }
    }
    return road.railClearance(p,&outward);
}

// Last resort for a bad spawn or external pose beyond a solid boundary.
// A service apron is wider than a regular lane and must remain valid.
inline bool BeyondBoundary(const RoadHit& road,Point p)
{
    if(road.distance>RecoveryDistance) return true;
    if(road.distance<=road.halfWidth+5.8) return false;
    Point n;
    return Clearance(road,p,n)<-5.8;
}
}
