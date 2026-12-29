#pragma once
#include "ServiceRoad.h"

namespace RivWay
{
// Beyond the planted strip the fill rolls gently over a crown, then
// disappears into the actual terrain. In lake and river basins the
// road profile can be tens of metres above the terrain, even on land.
struct OuterSlope
{
    struct Vertex
    {
        Point p;
        double z;
    };
    // Distance fractions keep extra sections where the fill leaves the
    // road and where the valley floor first becomes visible below it.
    static constexpr double Ring[]={0.,.084,.194,.334,.51,.668,.792,.894,1.};
    static constexpr int Rows=int(std::size(Ring));
    struct Edge
    {
        Vertex v[Rows];
        Edge(const Segment& s,int side,bool end)
        {
            const auto& bank=EdgeOf(s,side);
            const Point n=(end ? s.rightJoin : s.leftJoin)*side;
            const Point a=MarginEdge(s,side,end);
            const double width=end ? s.endWidth : s.startWidth;
            const Point p=a+n*3.5;
            const double t=end ? 1. : 0.;
            const double head=Surface(p,s.main())+bank.Bed(t,3.5);
            const auto centre=end ? s.b : s.a;
            const double face=s.kind==RoadKind::Pass ? PassFace(centre) : 0.;
            const double flank=face>0 ? face*Smooth((HillsideGradient(centre).dot(n)+.045)/.16) : 0.;
            const double folds=std::sin(centre.x/39.+centre.y/54.)+.45*std::cos(centre.y/18.-centre.x/10.);
            const double lift=flank*(29.+7.*folds);
            const double projection=std::max(8.,23.-width);
            const Point toe=a+n*(projection+(69.-width-bank.Run(t)-projection)*flank);
            const double bed=std::min(Ground(toe)-3.71,Elevation(toe)-6.71);
            const double reach=(toe-p).length();
            v[0]={p,head};
            // Interpolate into the actual ground before burying the skirt.
            // On the outside of a switchback a second, higher rock shoulder
            // grows from the same lip and blends back into that ground.
            for(int i=1;i<Rows-1;++i)
            {
                const double f=Ring[i];
                const auto q=p+(toe-p)*f;
                const double soil=Ground(q);
                const double crossfall=head-.144*f*reach;
                const double blend=Smooth(f/.788);
                const double shelf=crossfall+(std::min(crossfall,soil)-crossfall)*blend;
                const double clear=flank>0 ? Smooth((Nearest(q).distance-14.)/13.) : 0.;
                const double taper=Smooth((.894-f)/.438);
                const double ridge=lift*clear*Smooth(f/.437)*taper;
                const double bury=Smooth((f-.787)/.213)*std::max(3.71,soil-bed);
                v[i]={q,shelf+ridge-bury};
            }
            v[Rows-1]={toe,bed};
        }
    };
    Edge left,right;
    OuterSlope(const Segment& s,int side) : left(s,side,false),right(s,side,true) {}
    static bool Drawn(const Segment& s)
    {
        return !HasBridgeDeck(s);
    }
    // Close the exposed cross section where an earthwork reaches a
    // bridge or an open end at a side road. Start on the last shoulder,
    // the last ring is fully beneath the surveyed terrain. Each fan
    // faces the crossing, leaving the wheel surfaces unchanged.
    template<class Emit> static void EndCap(const Segment& s,int side,bool end,Emit emit)
    {
        const int next=int(&s-Roads().data())+(end ? 1 : -1);
        if(!Drawn(s)) return;
        const bool continuous=next>=0 && next<int(Roads().size()) && Roads()[next].route==s.route;
        if(continuous && !HasBridgeDeck(Roads()[next])) return;
        if(!continuous)
        {
            // Do not create a second face at the seam of a closed loop.
            int opposite=next+(end ? -1 : 1);
            const int step=end ? -1 : 1;
            while(opposite+step>=0 && opposite+step<int(Roads().size()) &&
                Roads()[opposite+step].route==s.route) opposite+=step;
            const auto& other=Roads()[opposite];
            if((end ? s.b-other.a : s.a-other.b).length()<.01) return;
        }
        const Point rim=MarginEdge(s,side,end);
        const auto outward=(continuous ? Roads()[next].dir : s.dir)*(end ? 1. : -1.);
        const auto edge=Edge(s,side,end);
        const Point axis=end ? s.b : s.a;
        constexpr double lip=-.045;
        std::array<Vertex,Rows+2> top;
        top[0]={axis,Surface(axis,s.main())-.131};
        top[1]={rim,Surface(rim,s.main())+lip};
        for(int k=0;k<Rows;++k) top[k+2]=edge.v[k];
        auto toe=[&](Vertex v,double amount) {
            const auto p=v.p+outward*amount;
            return Vertex{p,std::min(Ground(p)-3.12,v.z-2.6)};
        };
        auto joint=[&](Vertex a,Vertex b) {
            const auto p=(a.p+b.p)*.5;
            // Keep the bridge abutment short. On a fork let the fan
            // roll gently off the wider bank, then bury it below the
            // narrower ramp. Never lift the fill into the traffic deck.
            const double z=continuous ? .577*a.z+.423*b.z :
                a.z-std::max(.18,.16*(p-a.p).length());
            return Vertex{p,std::min(z,Surface(p,s.main())-.682)};
        };
        auto reach=[&](int j) {
            return 1.53+3.984*j/(Rows+1)+(continuous ? 0. : 6.15*Smooth(j/3.));
        };
        for(int j=0;j<Rows+1;++j)
        {
            const auto a=top[j],b=top[j+1];
            const auto c=toe(a,reach(j)),d=toe(b,reach(j+1));
            const auto leftCorner=joint(a,c),rightCorner=joint(b,d);
            emit(a,b,rightCorner,leftCorner,outward);
            emit(leftCorner,rightCorner,d,c,outward);
        }
    }

    // Map two fractions onto the identical diagonal split drawn by Ribbon.
    // Each side uses a different join length in a bend.
    GroundPatch Sample(double t,double outward,Point& p) const
    {
        const int row=std::clamp(int(outward),0,Rows-2);
        const double f=outward-row;
        const Vertex a=left.v[row],b=right.v[row+1];
        const Vertex c=f>=t ? left.v[row+1] : right.v[row];
        const Point u=b.p-a.p,v=c.p-a.p;
        p=a.p+u*std::min(t,f)+v*std::abs(f-t);
        const double det=u.normal().dot(v);
        if(std::abs(det)<.000001) return {a.z,{}};
        const Point grade=(u.normal()*(c.z-a.z)-v.normal()*(b.z-a.z))*(1./det);
        return {a.z+(p-a.p).dot(grade),grade};
    }
};
}
