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

// The terrain sampler sees the road underneath the tunnel. Invert the
// actual mantle triangles for the *whole* footprint of a rigid clump.
// Returning a low value off the panel makes Botany::Fit shorten or skip
// plants at a seam without ever substituting the ground below the bore.
inline double ShellZ(const Plot& plot,Point p)
{
    double top=-1.e6;
    for(int j=0;j<plot.ny;++j)
    {
        const auto& a=plot.v[plot.Id(0,j)];
        const auto& d=plot.v[plot.Id(1,j+1)];
        const Point diagonal=d.p-a.p,offset=p-a.p;
        for(auto b:{&plot.v[plot.Id(1,j)],&plot.v[plot.Id(0,j+1)]})
        {
            const Point side=b->p-a.p;
            const double det=diagonal.normal().dot(side);
            if(std::abs(det)<1.e-7) continue;
            const double u=offset.normal().dot(side)/det,v=diagonal.normal().dot(offset)/det;
            if(u<-.000001 || v<-.000001 || u+v>1.000001) continue;
            top=std::max(top,a.z+u*(d.z-a.z)+v*(b->z-a.z));
        }
    }
    return top;
}

template<class Emit> void Grow(const Plot& plot,bool portal,const LayoutSettings& settings,Emit& emit)
{
    using enum Prefab;
    if(settings.density<=0.) return;
    const auto mid=plot.Root(.5,.5);
    const unsigned key=unsigned(mid.p.x+15000.)*131071u+unsigned(mid.p.y+15000.);
    const bool desert=plot.type==Type::Badlands || plot.type==Type::Sand;
    const bool snow=plot.type==Type::Snow;
    // Subdivide by horizontal span. A broad saddle can support several
    // stems. The same number on a steeply folded portal would intersect.
    const double span=(plot.Root(1.,.5).p-plot.Root(0.,.5).p).length();
    const double width=(plot.Root(.5,1.).p-plot.Root(.5,0.).p).length();
    const double spacing=5.07/std::sqrt(settings.density);
    const int rows=std::max(1,int(std::round(span/spacing)));
    const int bands=std::max(1,int(std::round(width/spacing)));
    auto soil=[&](Point p){ return ShellZ(plot,p); };
    for(int row=0;row<rows;++row) for(int band=0;band<bands;++band)
    {
        Scatter r(settings.seed+16781u,key+unsigned(row*101+band)*503u);
        if(r.noise()>std::min(1.,span*width/(rows*bands*spacing*spacing))*(portal ? .59 : 1.)) continue;
        const double u=(row+r.between(.162,.838))/rows,v=(band+r.between(.162,.838))/bands;
        const auto bed=plot.Root(u,v);
        if(bed.weight<.779 || bed.z<Ground(bed.p)-.08 || Understory::Garden(bed.p,3.6)) continue;
        const auto lane=Nearest(bed.p);
        if(lane.distance<lane.halfWidth+19. && bed.z<Surface(lane.centre,lane.main())+20.) continue;
        const Point slope=Grade(plot,u,v);
        const double tilt=slope.length();
        if(tilt>4.2 || std::abs(soil(bed.p)-bed.z)>.04) continue;

        // Local climate bands continue across road section boundaries.
        // The lee side carries young trees and shrubs, while eroded ribs
        // break through the turf along the contours of the slope.
        const auto& habitat=Botany::Zone(bed.p);
        const double rib=Relief::Noise(bed.p*(1./22.)+Point{61.,-15.});
        const double lee=Smooth(.533+.635*Relief::Noise(bed.p*(1./53.))-.43*rib);
        const double soilDepth=Smooth((1.28-tilt-.19*rib)/.76);
        const double angle=r.noise()*Pi*2.;
        const bool wood=!portal && !desert && !snow && tilt<1.04 &&
            r.noise()<soilDepth*(.29+.77*habitat.canopy)*(.49+.95*lee);
        const bool ledge=snow || tilt>1.06 || (!wood && r.noise()<
            (desert ? .47 : .102)+.59*(1.-soilDepth)+.33*rib);
        if(wood)
        {
            const double size=r.between(.528,1.081)*(.681+.237*lee+.162*soilDepth);
            const auto tree=FirStand::Species(bed.p,r.choose(habitat.trees));
            const double sink=.14+tilt*size*.29;
            emit(Placement{tree,bed.p,bed.z-sink,angle,{},size,size,size*r.between(.93,1.19)});
        }
        else if(ledge)
        {
            const double large=portal ? 1.366 : 2.114+1.86*std::max(0.,rib)+(1.-soilDepth)*1.28;
            const double size=r.between(.57,large);
            const auto stone=desert ? r.choose({Sandstone,RedRock}) : r.choose(habitat.stones);
            const double axis=tilt>.41 ? slope.heading()+Pi*.5+r.between(-.41,.41) : angle;
            emit(Placement{stone,bed.p,bed.z-size*.274,axis,slope*.824,
                           size,size*r.between(.57,.943),size*r.between(.606,1.166)});
        }

        if(snow || tilt>1.12 || (ledge && r.noise()>.42)) continue;
        const auto family=r.choose(habitat.shrubs);
        const int clump=1+int(r.noise()*(desert ? 1.81 : 2.27+1.86*lee));
        for(int i=0;i<clump;++i)
        {
            const double a=angle+i*2.4;
            const double dist=(!i && !wood && !ledge) ? 0. : r.between(1.01,2.96);
            const Point q=bed.p+Point{std::cos(a),std::sin(a)}*dist;
            const double z=soil(q);
            if(z<Ground(q)-.08 || std::abs(z-bed.z)>dist*1.13+.03) continue;
            const auto kind=!i || r.noise()<.443 ? family :
                (r.noise()<.715 ? r.choose(habitat.grasses) : r.choose(habitat.flowers));
            const double size=r.between(.713,1.286);
            Placement p{kind,q,z,a,{},size,size,size};
            PlantScale(p);
            if(Botany::Fit(p,soil)) emit(p);
        }
    }
}
}
