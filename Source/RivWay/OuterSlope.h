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
    static constexpr int Rows=3;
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
            const Point toe=a+n*std::max(8.,23.-width);
            const double head=Surface(p,s.main())+bank.Bed(end ? 1. : 0.,3.5);
            const double bed=std::min(Ground(toe)-3.71,Elevation(toe)-6.71);
            const double reach=(toe-p).length();
            const double d=std::min(3.19,.34*reach);
            const Point fold=p+(toe-p)*(d/std::max(.001,reach));
            // A shallow berm carries low grasses before the steeper
            // grade. Bound it by the road height near a neighbouring lane.
            const double drop=Limit((head-bed)*d/std::max(.1,reach),.2,1.62);
            const double line=Surface(fold,s.main())-.31+.42*bank.Rise(end ? 1. : 0.);
            const double hold=std::min(head-.479*drop,line);
            v[0]={p,head};
            v[1]={fold,hold};
            v[2]={toe,bed};
        }
    };
    Edge left,right;
    OuterSlope(const Segment& s,int side) : left(s,side,false),right(s,side,true) {}
    static bool Drawn(const Segment& s)
    {
        return !s.bridge() && !(s.kind==RoadKind::Pass && !s.tunnel() && (PassFace(s.a)>0 || PassFace(s.b)>0));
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
        if(continuous && !Roads()[next].bridge()) return;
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
        const Vertex top[]={ {axis,Surface(axis,s.main())-.131},
              {rim,Surface(rim,s.main())+lip},edge.v[0],edge.v[1],edge.v[2] };
        auto toe=[&](Vertex v,double amount) {
            const auto p=v.p+outward*amount;
            return Vertex{p,std::min(Ground(p)-3.12,v.z-2.6)};
        };
        auto joint=[&](Vertex a,Vertex b) {
            const auto p=(a.p+b.p)*.5;
            return Vertex{p,std::min(.577*a.z+.423*b.z,Surface(p,s.main())-.682)};
        };
        for(int j=0;j<4;++j)
        {
            const auto a=top[j],b=top[j+1];
            const auto c=toe(a,1.53+.996*j),d=toe(b,1.53+.996*(j+1));
            const auto leftCorner=joint(a,c),rightCorner=joint(b,d);
            emit(a,b,rightCorner,leftCorner,outward);
            emit(leftCorner,rightCorner,d,c,outward);
        }
    }

    // Map two fractions onto the identical diagonal split drawn by Ribbon.
    // Each side uses a different join length in a bend.
    GroundPatch Sample(double t,double outward,Point& p) const
    {
        const int row=outward>=1. ? 1 : 0;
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
