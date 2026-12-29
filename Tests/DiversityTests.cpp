// Check all island parcels, including the ones far from roads. Measure
// from a dry plot's centre to a real shrub, trunk or rock, ignoring the
// small shoots on the parcel itself. This catches empty mountain ranges
// that can pass a purely local density test at the foot of the hill.
#include "../Source/RivWay/Wildland.h"
#include "../Source/RivWay/Ridge.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <vector>
using namespace RivWay;
using namespace RivWay::Understory;

namespace
{
struct Spatial
{
    static constexpr int Width=324,Height=228;
    static constexpr double Step=64.;
    std::vector<Point> bins[Height][Width];
    static int X(double metres) { return 162+int(std::floor(metres/Step)); }
    void Put(Point p)
    {
        const int x=X(p.x),y=X(p.y);
        if(x>=0 && y>=0 && x<Width && y<Height) bins[y][x].push_back(p);
    }
    double Distance(Point p) const
    {
        const int x=X(p.x),y=X(p.y);
        double best=1.e9;
        for(int k=0;k<8;++k)
        {
            for(int j=std::max(y-k,0);j<=std::min(y+k,Height-1);++j)
            for(int i=std::max(x-k,0);i<=std::min(x+k,Width-1);++i)
            {
                if(std::max(std::abs(x-i),std::abs(y-j))!=k) continue;
                for(const auto& q:bins[j][i])
                {
                    const auto d=p-q;
                    best=std::min(best,d.dot(d));
                }
            }
            if(best<=k*k*Step*Step) break;
        }
        return std::sqrt(best);
    }
};

struct Edge
{
    double metres=0;
    Point at{};
    void Push(Point position,double distance)
    {
        if(distance>metres) *this={distance,position};
    }
};
struct Count
{
    Edge worst;
    int plots=0,beyond=0;
    double sum=0.;
    void Add(Point p,double d)
    {
        worst.Push(p,d);
        ++plots;
        if(d>=96.) ++beyond;
        sum+=d;
    }
};
}

int main()
{
    static Spatial field;
    std::array<int,int(Prefab::Count)> entries{};
    auto record=[&](const Placement& v) {
        using enum Prefab;
        if((v.model>=Fir && v.model<=Palm) || (v.model>=Boxwood && v.model<=Yucca) ||
           (v.model>=Granite && v.model<=BasaltCut) || (v.model>=Schist && v.model<=LavaRock) ||
           v.model==Snag || v.model==Log)
            field.Put(v.position);
        if(v.model>=JoshuaTree && v.model<=SilverSnag) field.Put(v.position);
    };
    PlantIsland(LayoutSettings{},record);
    for(const auto& p:Rural::Layout().parts)
        if(p.model==Prefab::WindPump || p.model==Prefab::GrapeTrellis || p.model==Prefab::FieldWall)
            field.Put(p.position);
    int planted=0,faces=0,profiles=0;
    Wildland::Plant(LayoutSettings{},[&](const Placement& v) {
        assert(std::isfinite(v.position.x+v.position.y+v.height+v.grade.x+v.grade.y+v.heading));
        assert(v.sx>0. && v.sy>0. && v.sz>0.);
        assert(!Garden(v.position,0.));
        assert(v.height<=Ground(v.position)+.001);
        if((v.model>=Prefab::SlateCut && v.model<=Prefab::BasaltCut) ||
           (v.model>=Prefab::Schist && v.model<=Prefab::LavaRock))
        {
            ++faces;
            const Point axis{std::cos(v.heading),std::sin(v.heading)};
            for(int i=-7;i<=7;++i)
            {
                const auto edge=v.position+axis*(i*v.sx*Botany::ShelfWidth(v.model));
                assert(v.height-v.sz<=Ground(edge)+.001);
                assert(v.height+.413*v.sz<=Ground(edge+axis.normal()*(5.5*v.sy))+.001);
                assert(v.height-1.1*v.sz<=Ground(edge+axis.normal()*(10.67*v.sy))+.001);
                ++profiles;
            }
        }
        ++entries[int(v.model)];
        ++planted;
        record(v);
    });
    int ridges=0,plates=0,roots=0,off=0;
    std::array<int,7> tunnel{},trees{},plants{},stones{};
    std::array<bool,int(Prefab::Count)> ridgeSpecies{};
    Ridge::Mantles([&](const Plot& plot,int number,bool portal){
        assert(plot.Size()<=Plot::Capacity && plot.nx<16 && plot.ny<16);
        ++plates;
        assert(number>0 && number<int(tunnel.size()));
        auto stand=[&](const Placement& p) {
            ++ridges; ++tunnel[number];
            const auto lane=Nearest(p.position);
            assert(lane.distance>lane.halfWidth+8. || p.height>Surface(lane.centre,lane.main())+12.);
            assert(p.height<=Ridge::ShellZ(plot,p.position)+.001);
            assert(std::isfinite(p.height+p.grade.x+p.grade.y+p.heading));
            ridgeSpecies[int(p.model)]=true;
            if(p.model>=Prefab::Fir && p.model<=Prefab::Palm)
            {
                ++trees[number];
                assert(!portal);
                if(FirStand::Belt(p.position)) assert(p.model<=Prefab::Cypress);
            }
            else if(p.model>=Prefab::BentGrass && p.model<=Prefab::Fireweed)
            {
                ++plants[number];
                const double radius=Botany::RootSpread(p.model)*std::max(p.sx,p.sy);
                for(auto axis:Botany::Rim) for(double sign:{-1.,1.})
                {
                    const auto d=axis*(radius*sign);
                    const double floor=Ridge::ShellZ(plot,p.position+d);
                    assert(p.height+p.grade.dot(d)<floor+.001);
                    ++roots;
                }
            }
            else ++stones[number];
            record(p);
        };
        Ridge::Grow(plot,portal,LayoutSettings{},stand);
        auto disabled=[&](const auto&){++off;};
        Ridge::Grow(plot,portal,{392,0.},disabled);
    });
    assert(!off);
    for(int k=1;k<=6;++k)
    {
        assert(tunnel[k]>1000 && trees[k]>80 && plants[k]>600 && stones[k]>200);
        std::printf("Ridge %d trees %d plants %d rocks %d\n",k,trees[k],plants[k],stones[k]);
    }
    const int varieties=int(std::count(ridgeSpecies.begin(),ridgeSpecies.end(),true));
    assert(varieties>=24 && roots>100000);
    std::printf("Tunnel ridges %d stands, %d surface plots, %d varieties, %d root samples\n",ridges,plates,varieties,roots);
    int species=0;
    for(int i=0;i<int(Prefab::Count);++i) species+=entries[i]>0;
    std::printf("Stands %d objects, %d different models\n",planted,species);
    std::printf("Secondary crags %d faces, %d seated profiles\n",faces,profiles);
    assert(faces>2500 && profiles==faces*15);
    int disabled=0;
    Wildland::Plant({392,0.},[&](const auto&){ ++disabled; });
    assert(!disabled);
    Count types[int(Type::Verge)]{},all;
    Edge worst[36][14]{};
    Hills([&](const Plot& plot) {
        const auto mid=plot.Root(.5,.5);
        if(mid.weight<.52) return;
        const auto p=mid.p;
        const double d=field.Distance(p);
        types[int(plot.type)].Add(p,d);
        all.Add(p,d);
        worst[int(p.x/Grid+640)/36][int(p.y/Grid+640)/64].Push(p,d);
    });
    for(int t=0;t<int(Type::Verge);++t)
    {
        const auto& a=types[t];
        const auto& w=a.worst;
        std::printf("%-10s %6d parcels, mean %.1f m, worst %.1f m at %.0f %.0f, >=96m %d\n",
                    Names[t],a.plots,a.sum/std::max(a.plots,1),w.metres,w.at.x,w.at.y,a.beyond);
        assert(a.plots>100 && a.sum<32.*a.plots && w.metres<96.);
    }
    for(int i=0;i<36;++i) for(int j=0;j<14;++j)
    {
        const auto& w=worst[i][j];
        if(w.metres<64.) continue;
        const auto r=Nearest(w.at);
        std::printf("sector %02d %02d max %.1f m at %.0f %.0f road %.1f m tunnel %d buildings %d\n",
                    i,j,w.metres,w.at.x,w.at.y,r.distance,int(r.segment->tunnel()),int(Garden(w.at,8.)));
    }
    std::printf("All parcels %d, mean %.1f m, beyond 96 m %d\n",all.plots,all.sum/all.plots,all.beyond);
    const auto& scree=types[int(Type::Scree)];
    assert(scree.sum<8.5*scree.plots);
    assert(field.Distance({-5496.,-4056.})<18.);
    assert(all.plots>500000 && !all.beyond && ridges>1400 && planted>270000 && species>=32);
    std::puts("Diversity PASS");
}
