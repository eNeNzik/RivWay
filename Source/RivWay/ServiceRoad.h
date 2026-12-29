#pragma once
#include "RoadMargin.h"
#include "ServicePlots.h"

namespace RivWay
{
inline const Margin::Profile& EdgeOf(const Segment& s,int side)
{
    static const auto all=Margin::Survey([](const Segment& piece) {
        return ServiceAt(piece)!=nullptr || DrivewayAt(piece)!=nullptr;
    });
    return all[&s-Roads().data()][side>0];
}

// Keep route type, lane painting, surface and existing barriers unchanged.
// Let the water through under an ordinary local road where its subgrade
// crosses the channel. An apron, cut hillside or tunnel needs solid fill.
inline bool HasBridgeDeck(const Segment& s)
{
    if(s.bridge()) return true;
    if(s.kind!=RoadKind::Local) return false;
    const auto p=(s.a+s.b)*.5;
    if(!NearChannel(p) || RiverDistance(p)>96. || s.tunnel()) return false;
    // The spring ends under a T junction at the tunnel, with no through
    // channel beyond the road. The rock portal needs its original footing.
    if((p-MapPosition(River[0].x,River[0].y)).length()<170.) return false;
    const double flood=RiverLevel(p);
    if(Ground(p)>flood+2.9 || Surface(p,false)<flood+10.) return false;
    if(ServiceAt(s) || DrivewayAt(s)) return false;
    for(int side:{-1,1})
    {
        const auto& edge=EdgeOf(s,side);
        if(edge.Loose() || edge.Raised() || (edge.kind!=Margin::Kind::Steel && edge.kind!=Margin::Kind::Coast)) return false;
    }
    return true;
}

inline Point MarginEdge(const Segment& s,int side,bool end)
{
    return BayEdge(s,side,end)+(end ? s.rightJoin : s.leftJoin)*(side*EdgeOf(s,side).Run(end ? 1. : 0.));
}
// Six bands of pavers join the two gate jambs to the last path tile.
// Elevations along the lip come from the actual roadway vertices. Taper
// out the crown over the sidewalk and align both edges with the path.
struct Threshold
{
    struct Node { Point p; double z; };
    static constexpr int Bands=6;
    Node rows[Bands+1][2];
    Threshold(const TownPlan::Frontage& gate,const Segment& s,int side)
    {
        const bool paved=EdgeOf(s,side).kind==Margin::Kind::Walk;
        const auto a=MarginEdge(s,side,false),b=MarginEdge(s,side,true);
        const auto v=b-a;
        const double za=Surface(a,s.main()),zb=Surface(b,s.main());
        for(int k=0;k<2;++k)
        {
            const double sign=k ? 1. : -1.;
            const auto lip=gate.lip+gate.axis*((gate.width-.126)*sign);
            const auto toe=gate.toe+gate.across*(gate.innerWidth*sign);
            const double fraction=(lip-a).dot(v)/v.dot(v);
            const double head=za+(zb-za)*fraction+(paved ? .227 : .026);
            for(int j=0;j<=Bands;++j)
            {
                const double t=double(j)/Bands;
                const auto q=lip+(toe-lip)*t;
                const double blend=.754*t+.246*Smooth(t);
                const double z=head+(gate.height+.009-head)*blend;
                const double bed=Surface(q,s.main())+(paved ? .224 : -.045-.535*t);
                rows[j][k]={q,j==0 || j==Bands ? z : std::max(z,bed)};
            }
        }
    }
};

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

// The closest centreline can end before the mitred edge of a hairpin.
// Locate the point on the actual verge, including its continuation when
// the two nearest centreline pieces share the same endpoint.
inline double VergeClearance(const Segment& road,int side,Point p,Point& outward)
{
    const auto a=MarginEdge(road,side,false),b=MarginEdge(road,side,true);
    auto wall=b-a;
    auto origin=a;
    const double along=(p-a).dot(wall);
    if(along<0. || along>wall.dot(wall))
    {
        const int step=along<0. ? -1 : 1;
        const auto& roads=Roads();
        const int next=int(&road-roads.data())+step;
        if(next>=0 && next<int(roads.size()) && road.route==roads[next].route)
        {
            const Point u=MarginEdge(roads[next],side,false),v=MarginEdge(roads[next],side,true);
            if((p-u).dot(v-u)>=0. && (p-v).dot(v-u)<=0.)
            {
                origin=u;
                wall=v-u;
            }
        }
    }
    outward=wall.normal()*(side/std::max(.001,wall.length()));
    return (origin-p).dot(outward);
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
        if(rim.Loose()) return VergeClearance(s,side,p,outward);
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
