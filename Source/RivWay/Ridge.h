#pragma once
#include "LandCover.h"
#include "TunnelGeometry.h"

namespace RivWay::Ridge
{
using Understory::Plot;
using Understory::Peg;
using Understory::Type;

// A bore has its own outer mantle. Its elevation can be more than 100 m
// above Ground(), so it needs the surfacing triangles used by IslandMesh.
// Row 0 and the final row follow the actual reveal of the two portals.
template<class Emit> void Mantles(Emit emit)
{
    const auto& roads=Roads();
    for(int k=0;k<int(roads.size());++k)
    {
        const auto& s=roads[k];
        const auto tunnel=s.tunnel();
        if(!tunnel) continue;
        const bool first=!k || roads[k-1].tunnel()!=tunnel;
        const bool last=k+1==int(roads.size()) || roads[k+1].tunnel()!=tunnel;
        constexpr int n=Bores::Slices;
        Peg start[n+1],end[n+1];
        auto from=[](const Structures::Socket& q)->Peg {
            const double light=.035+.965*Smooth((q.z-Ground(q.p)+.19)/.42);
            return {q.p,q.z,light};
        };
        for(int i=0;i<=n;++i)
        {
            start[i]=from(Bores::SurveyRing(s,false,first,i).outer);
            end[i]=from(Bores::SurveyRing(s,true,last,i).outer);
        }
        const int count=std::clamp(int(std::round((TunnelRadius(s.a)+TunnelRadius(s.b))/14.)),5,n);
        for(int i=0;i<count;++i)
        {
            const int low=i*n/count,high=(i+1)*n/count;
            Plot plot;
            plot.nx=1;
            plot.ny=high-low;
            bool exposed=false;
            for(int v=low;v<=high;++v)
            {
                plot.v[plot.Id(0,v-low)]=start[v];
                plot.v[plot.Id(1,v-low)]=end[v];
                exposed|=start[v].weight>.036 || end[v].weight>.036;
            }
            if(!exposed) continue;
            const auto mid=plot.Root(.5,.5);
            const auto a=plot.Root(.5,0.),b=plot.Root(.5,1.);
            const double hill=std::abs(a.z-b.z)/std::max(.1,(b.p-a.p).length());
            plot.type=Understory::Biome(mid.p,mid.z,hill,10000.,10000.);
            emit(plot,tunnel,first || last);
        }
    }
}

// Recover the plane supporting a particular anchor. Use the exact same
// A-B-D, A-D-C diagonal as the mantle, even on steeply flared portals.
inline Point Grade(const Plot& plot,double u,double v)
{
    const int j=std::clamp(int(v*plot.ny),0,plot.ny-1);
    const auto& a=plot.v[plot.Id(0,j)];
    const auto& d=plot.v[plot.Id(1,j+1)];
    const bool lower=u>=v*plot.ny-j;
    const auto& b=plot.v[lower ? plot.Id(1,j) : plot.Id(0,j+1)];
    const Point x=b.p-a.p,y=d.p-a.p;
    const double det=x.normal().dot(y);
    if(std::abs(det)<.001) return {0.,100.};
    return (x.normal()*(d.z-a.z)-y.normal()*(b.z-a.z))*(1./det);
}

template<class Emit> void Grow(const Plot& plot,bool portal,const LayoutSettings& settings,Emit& emit)
{
    using enum Prefab;
    const auto mid=plot.Root(.5,.5);
    Scatter r(settings.seed+16781u,unsigned(mid.p.x+15000.)*131071u+unsigned(mid.p.y+15000.));
    const auto& habitat=Botany::Zone(mid.p);
    const bool desert=plot.type==Type::Badlands || plot.type==Type::Sand;
    if(r.noise()>=settings.density*(portal ? .42 : desert ? .58 : .704)) return;
    const int number=1+int(r.noise()*2.84);
    for(int j=0;j<number;++j)
    {
        const double u=r.between(.117,.883),v=r.between(.073,.927);
        const auto bed=plot.Root(u,v);
        if(bed.weight<.779 || bed.z<Ground(bed.p)-.08 || Understory::Garden(bed.p,2.6)) continue;
        const auto lane=Nearest(bed.p);
        if(lane.distance<lane.halfWidth+17. && bed.z<Surface(lane.centre,lane.main())+16.) continue;
        const auto slope=Grade(plot,u,v);
        const double tilt=slope.length();
        if(tilt>4.2) continue;
        const double angle=r.noise()*Pi*2.;
        if(tilt>.937 || plot.type==Type::Snow || r.noise()<(desert ? .52 : .269))
        {
            const double size=r.between(.571,portal ? 1.316 : 2.376);
            const auto model=desert ? r.choose({Sandstone,RedRock}) : r.choose(habitat.stones);
            emit(Placement{model,bed.p,bed.z-size*.247,angle,slope*.824,
                           size,size*r.between(.68,1.096),size*r.between(.651,1.04)});
        }
        else if(!j && !portal && tilt<.672 && r.noise()<habitat.canopy*.971)
        {
            const double size=r.between(.416,.828);
            const auto tree=FirStand::Species(bed.p,r.choose(habitat.trees));
            emit(Placement{tree,bed.p,bed.z-.15,angle,{},size,size,size*r.between(.93,1.18)});
        }
        else
        {
            const double size=r.between(.718,1.197);
            Placement p{r.choose(habitat.shrubs),bed.p,bed.z-.075,angle,slope*.67,size,size,size};
            PlantScale(p);
            emit(p);
        }
    }
}
}
