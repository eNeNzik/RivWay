#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace RivWay::Horizon
{
// The original terrain uses a 16 m survey with up to 4 m spacing inside
// a square. At the HLOD switch a 1.15 m vertical difference is subpixel
// at 1080p. Preserve the exact perimeter, shoreline and all original
// attributes on each retained vertex, including drainage and slope.
constexpr int Cells=64;
constexpr int Pitch=4*Cells+1;
constexpr double Deviation=1.15;
constexpr bool Economical(int count,int source,int proxy)
{
    return count>1 && proxy<source*3/4;
}

struct Span
{
    int begin=0,end=0;
    bool keep=false;
};

template<class Heights,class Emit>
int Reduce(const int* grid,const Span* spans,const int* triangles,Heights height,Emit emit)
{
    int reduced=0;
    // Only remove an edge sample when both fans use the planar bound.
    // Cells bordering water or a precise fan keep every shared vertex.
    // Size marks the origin. Every planar member carries the same
    // extent so either neighbour can compute the identical edge spacing.
    struct Patch { unsigned char size=0,flex=0; };
    std::array<Patch,Cells*Cells> plans{};
    const auto sample=[&](int x,int y) { return grid[x+y*Pitch]; };
    const auto block=[&](int i,int j,int n)
    {
        int source=0;
        for(int y=j;y<j+n;++y) for(int x=i;x<i+n;++x)
        {
            const auto& cell=spans[y*Cells+x];
            if(cell.keep || cell.end<=cell.begin) return false;
            source+=(cell.end-cell.begin)/3;
        }
        // No gain on an isolated pair of triangles or a single four-spoke fan.
        if(source<=4) return false;
        const int x=i*4,y=j*4,d=n*4;
        const int centre=sample(x+d/2,y+d/2);
        if(centre<0) return false;
        // Level 2 inside a single 16 m patch is four 8 m fans. Test
        // against the large fan directly. The new spokes cross the old
        // triangulation at its vertices and at most eight additional
        // points. These are all extrema of the piecewise-linear error.
        auto compatible=[&]()
        {
            if(n!=1 || source<24) return false;
            const double z=height(centre);
            const auto side=[&](int ax,int ay,int bx,int by)
            {
                // A is a corner, B is the adjacent edge midpoint and
                // C the patch centre. E=AC/2 is an old sub-fan centre.
                const double A=height(sample(x+ax,y+ay)),B=height(sample(x+bx,y+by));
                const double E=height(sample(x+ax/2+1,y+ay/2+1));
                const double F=height(sample(x+bx/2+1,y+by/2+1));
                if(std::abs(E-(A+z)*.5)>Deviation || std::abs(F-(B+z)*.5)>Deviation) return false;
                const int mid=sample(x+(ax+bx)/2,y+(ay+by)/2);
                // Where D=AB/2 exists, DC crosses EB one third of the
                // way along both segments. Without D there is no crossing.
                return mid<0 || std::abs((2.*height(mid)+z)-(2.*E+B))<=3.*Deviation;
            };
            for(int r:{0,4}) for(int s:{0,4})
                if(!side(r,s,r,2) || !side(r,s,2,s)) return false;
            return true;
        };
        auto planar=[&]()
        {
            const double SW=height(sample(x,y)),SE=height(sample(x+d,y));
            const double NW=height(sample(x,y+d)),NE=height(sample(x+d,y+d));
            const double dx=((SE-SW)+(NE-NW))/(2*d),dy=((NW-SW)+(NE-SE))/(2*d);
            // Every triangle is an affine interpolation of its three vertices.
            // When the residual interval around this plane is narrow enough,
            // the old and new surfaces are bounded everywhere in the block.
            double low=0.,high=0.;
            for(int b=0;b<=d;++b) for(int a=0;a<=d;++a)
            {
                const int k=sample(x+a,y+b);
                if(k<0) continue;
                const double z=height(k)-SW-dx*a-dy*b;
                low=std::min(low,z);
                high=std::max(high,z);
                if(high-low>Deviation) return false;
            }
            return true;
        };
        const bool loose=planar();
        if(!loose && !compatible()) return false;
        plans[i+j*Cells].size=static_cast<unsigned char>(n);
        if(loose) for(int b=j;b<j+n;++b) for(int a=i;a<i+n;++a)
            plans[a+b*Cells].flex=static_cast<unsigned char>(n);
        reduced+=source;
        return true;
    };
    const auto visit=[&](const auto& self,int i,int j,int n)->void
    {
        if(block(i,j,n)) return;
        if(n>1)
        {
            for(int v=0;v<n;v+=n/2) for(int u=0;u<n;u+=n/2) self(self,i+u,j+v,n/2);
            return;
        }
    };
    for(int j=0;j<Cells;j+=8) for(int i=0;i<Cells;i+=8) visit(visit,i,j,8);
    const auto flexible=[&](int i,int j)
    {
        return i>=0 && j>=0 && i<Cells && j<Cells ? int(plans[i+j*Cells].flex) : 0;
    };
    const auto publish=[&](const auto& self,int i,int j,int n)->void
    {
        const auto& plan=plans[i+j*Cells];
        if(plan.size!=n)
        {
            if(n>1)
                for(int v=0;v<n;v+=n/2) for(int u=0;u<n;u+=n/2) self(self,i+u,j+v,n/2);
            else
            {
                const auto& s=spans[j*Cells+i];
                for(int k=s.begin;k<s.end;k+=3) emit(triangles[k],triangles[k+1],triangles[k+2]);
            }
            return;
        }
        const int x=i*4,y=j*4,d=n*4;
        const int centre=sample(x+d/2,y+d/2);
        std::array<int,8*4*4> edge;
        int count=0;
        auto push=[&](int a,int b,int acrossX,int acrossY)
        {
            // A pair of large planar blocks can share a 32 m step.
            // Otherwise keep at least the original survey interval or,
            // on the tile border and protected faces, every 4 m knot.
            const int span=std::min(int(plan.flex),flexible(acrossX,acrossY));
            if(span && (a+b)%(span>=2 ? 8 : 4)!=0) return;
            const int k=sample(x+a,y+b);
            if(k>=0) edge[count++]=k;
        };
        for(int a=0;a<d;++a) push(0,a,i-1,j+a/4);
        for(int a=0;a<d;++a) push(a,d,i+a/4,j+n);
        for(int a=d;a>0;--a) push(d,a,i+n,j+a/4);
        for(int a=d;a>0;--a) push(a,0,i+a/4,j-1);
        if(plan.flex && n<=2 && count==4)
        {
            // Two triangles suffice if all four edges are straight.
            // Prefer the diagonal closest to the original centre height.
            const double z=2.*height(centre);
            const int k=std::abs(height(edge[1])+height(edge[3])-z) <
                        std::abs(height(edge[0])+height(edge[2])-z) ? 1 : 0;
            emit(edge[k],edge[k+1],edge[k+2]);
            emit(edge[k+2],edge[(k+3)%4],edge[k]);
            reduced-=2;
            return;
        }
        for(int a=0;a<count;++a) emit(centre,edge[a],edge[(a+1)%count]);
        reduced-=count;
    };
    for(int j=0;j<Cells;j+=8) for(int i=0;i<Cells;i+=8) publish(publish,i,j,8);
    return reduced;
}
}
