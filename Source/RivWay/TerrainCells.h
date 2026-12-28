#pragma once
#include "RoadMap.h"

namespace RivWay::Relief
{
// Indices are positions on a 5 by 5 lattice in one 16 m survey square.
// The coarse mesh keeps its original diagonal. On rugged ground, a fan
// connects each ridge centre to exactly the samples shared on every
// edge. A cell of level 2 only borders levels 1 and 2.
struct Face
{
    int a,b,c;
};
inline constexpr Point Offset(int k)
{
    return {double(k%5),double(k/5)};
}

struct Fan
{
    int centre,radius,split;
    static constexpr int Corners[]={-6,4,6,-4};
    static constexpr int Mid[]={-1,5,1,-5};
    Face Part(int side,bool end) const
    {
        const int a=centre+radius*Corners[side],b=centre+radius*Corners[(side+1)&3];
        if(!(split&(1<<side))) return {centre,a,b};
        const int m=centre+radius*Mid[side];
        return end ? Face{centre,m,b} : Face{centre,a,m};
    }
    Face At(Point p) const
    {
        const auto d=p-Offset(centre);
        if(std::abs(d.x)>std::abs(d.y))
            return d.x<0. ? Part(0,d.y>0.) : Part(2,d.y<0.);
        return d.y>0. ? Part(1,d.x>0.) : Part(3,d.x<0.);
    }
};

struct Pattern
{
    int level=0,split=0;
    Fan Wheel(int east,int north) const
    {
        if(level==1) return {12,2,split};
        // The sides shared by the four subcells are always bisected.
        const int inside=(east ? 1 : 4) | (north ? 8 : 2);
        return {6+2*east+10*north,1,inside|split};
    }
    Face Locate(Point p) const
    {
        if(!level) return p.x>p.y ? Face{0,24,4} : Face{0,20,24};
        return Wheel(p.x>2.,p.y>2.).At(p);
    }
    template<class Emit> void Each(Emit emit) const
    {
        if(!level)
        {
            emit(Face{0,20,24});
            emit(Face{0,24,4});
            return;
        }
        for(int y=0;y<level;++y) for(int x=0;x<level;++x)
        {
            const auto f=Wheel(x,y);
            for(int k=0;k<4;++k)
            {
                emit(f.Part(k,false));
                if(f.split&(1<<k)) emit(f.Part(k,true));
            }
        }
    }
};

// A common tangent crosses each survey peg. Limit overshoot against
// the monotone Hermite fit, especially under graded road surfaces.
inline double Section(double a,double b,double c,double d,double t)
{
    auto tangent=[](double x,double y) {
        return x*y<=0. ? 0. : (2.*x*y)/(x+y);
    };
    const double rise=tangent(b-a,c-b),fall=tangent(c-b,d-c);
    const double base=b+(c-b)*t*t*(3.-2.*t);
    const double limited=base+t*(1.-t)*((1.-t)*rise-t*fall);
    const double rolling=base+t*(1.-t)*((1.-t)*(c-a)-t*(d-b))*.5;
    return limited+std::clamp(.962*(rolling-limited),-1.362,.941);
}
}
