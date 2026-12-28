#pragma once
#include "CivicGrid.h"

namespace RivWay::Civic
{
// Moving scenery below the flyover. Through traffic in the player's
// lanes is simulated separately in Traffic.cpp.
struct Pose { Point p,forward; };

struct Sweep
{
    static constexpr int Steps=96;
    std::array<double,Steps+1> arc{};
    // Quintic Bezier with three collinear control points at each end.
    // Position, steering angle and curvature match the adjoining streets.
    static constexpr double First=.326,Second=.507;
    static double U(double t)
    {
        const double b=1.-t;
        return t*(5.*First*b*b*b*b+t*(10.*Second*b*b*b+t*(10.*b*b+t*(5.*b+t))));
    }
    static double Rate(double t)
    {
        const double b=1.-t;
        return 5.*b*b*(First*b*b+4.*(Second-First)*b*t+6.*(1.-Second)*t*t);
    }
    static Point Curve(double t) { return {U(t),1.-U(1.-t)}; }

    Sweep()
    {
        for(int i=1;i<=Steps;++i)
            arc[i]=arc[i-1]+(Curve(i/double(Steps))-Curve((i-1)/double(Steps))).length();
    }

    Pose At(double length) const
    {
        const int k=std::clamp(int(std::lower_bound(arc.begin(),arc.end(),length)-arc.begin()),1,Steps);
        const double t=(k-1+Limit((length-arc[k-1])/(arc[k]-arc[k-1]),0.,1.))/Steps;
        const Point v{Rate(t),Rate(1.-t)};
        return {Curve(t),v*(1./v.length())};
    }
};

inline const Sweep& CornerCurve()
{
    static const Sweep curve;
    return curve;
}

struct Loop
{
    Point low,high;
    bool reverse;
    double speed;
    static constexpr double Tangent=6.737,Approach=.676;
    double Lane() const { return reverse ? -1.704 : 1.704; }
    double Fillet() const { return Tangent-Lane(); }
    double Turn() const { return CornerCurve().arc.back()*Fillet()/Approach; }
    double Metric() const { return 2.*(high.x-low.x+high.y-low.y-4.*Tangent)+4.*Turn(); }
    double Seconds() const { return Metric()/speed; }
    Pose Sample(double seconds) const
    {
        const double size=Metric();
        double s=std::fmod((reverse ? -speed : speed)*seconds,size);
        if(s<0.) s+=size;
        const Point corners[]={low,{high.x,low.y},high,{low.x,high.y}};
        const double turn=Turn();
        const double sign=reverse ? -1. : 1.;
        for(int d=0;d<4;++d)
        {
            const auto axis=Axes[d],right=axis.normal();
            const auto from=corners[d]+axis*Tangent+right*Lane();
            const auto run=axis.dot(corners[(d+1)%4]-corners[d])-Tangent*2.;
            if(s<run)
            {
                const double q=s/run;
                const double advance=s*Approach+run*(1.-Approach)*q*q*(3.-2.*q);
                return {from+axis*advance,axis*sign};
            }
            s-=run;
            if(s<=turn || d==3)
            {
                const auto corner=CornerCurve().At(s*Approach/Fillet());
                const auto delta=axis*corner.p.x+right*corner.p.y;
                const auto heading=axis*corner.forward.x+right*corner.forward.y;
                return {from+axis*run+delta*Fillet(),heading*sign};
            }
            s-=turn;
        }
        return {};
    }
};

struct Vehicle
{
    Loop path;
    double phase;
    Prefab model;
    Placement At(double seconds) const
    {
        const auto pose=path.Sample(seconds+phase);
        return {model,pose.p,Datum()+Pavement+.004,pose.forward.heading()};
    }
};

struct Commuters
{
    std::vector<Vehicle> cars;
    std::array<bool,Cells> occupied{};
    int blocks=0;

    bool CrossingInUse(Point p) const
    {
        for(int i=0;i<Cells;++i) if(occupied[i] && (Junction(i)-p).length()<.01) return true;
        return false;
    }

    bool Open(int start,int x,int y,const Plan& plan) const
    {
        int i=start;
        for(int d=0;d<4;++d)
        {
            for(int k=0;k<(d%2 ? y : x);++k)
            {
                if(i==Core || !(plan.exits[i]&(1<<d)) || occupied[i]) return false;
                i+=Advance[d];
            }
        }
        return true;
    }

    void Fill(int start,int x,int y)
    {
        int i=start;
        for(int d=0;d<4;++d) for(int k=0;k<(d%2 ? y : x);++k)
        {
            occupied[i]=true;
            i+=Advance[d];
        }
        const Point a=Junction(start),b=Junction(start+x+y*Width);
        Scatter rng(28723,start);
        using enum Prefab;
        for(bool reverse:{false,true})
        {
            const Loop path{a,b,reverse,rng.between(6.611,8.218)};
            const auto duration=path.Seconds();
            const int count=x+y>3 ? 3 : x+y==3 ? 2 : 1;
            const double phase=rng.noise();
            for(int j=0;j<count;++j)
            {
                const auto model=rng.choose({CivicHatch,CivicSaloon,CivicWagon});
                cars.push_back({path,(phase+(j+rng.between(-.18,.18))/count)*duration,model});
            }
        }
        ++blocks;
    }

    Commuters()
    {
        // Reserve each crossing for a single two-way circuit. There are
        // no teleports, crossing conflicts, or vehicles leaving the mesh.
        if constexpr(!TownPlan::BridgeQuarter) return;
        const auto& plan=District();
        for(int k:{4,3,2})
        {
            for(int t=0;t<Cells && blocks<12;++t)
            {
                const int i=(t*53+103)%Cells;
                const int x=k==2 ? 1 : 1+((i+1)%(k-1)),y=k-x;
                if(i%Width+x>=Width || i/Width+y>=Width || !Open(i,x,y,plan)) continue;
                Fill(i,x,y);
            }
        }
    }
};

inline const Commuters& LocalTraffic()
{
    static const Commuters services;
    return services;
}
}
