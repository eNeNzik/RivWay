#include "../Source/RivWay/Breakers.h"
#include "../Source/RivWay/HorizonMesh.h"
#include <cassert>
#include <cstdio>
#include <set>

using namespace RivWay;
using namespace RivWay::Breakers;

// Use the same terrain triangles as the rendered sea and reservoir.
// Expand the new indices and compare to the input in the original order.
static void CheckStillWater(const Field& coast)
{
    int corners=0,vertices=0,frames=0;
    constexpr int n=Horizon::Cells;
    for(int ty=-10;ty<4;++ty) for(int tx=-10;tx<10;++tx)
    {
        bool open=true;
        for(int j=-1;open && j<=n+1;++j) for(int i=-1;i<=n+1;++i)
            if(TerrainSample(tx*n+i,ty*n+j)>SeaLevel-19.99) {open=false;break;}
        if(open) continue;
        const auto tile=coast.Query({tx*n*Grid,ty*n*Grid},n*Grid);
        SurfaceIndex index[2];
        std::vector<Water> stream[2];
        for(int j=0;j<n;++j) for(int i=0;i<n;++i)
        {
            const Relief::Cell cell(tx*n+i,ty*n+j);
            const bool lake=LakeDistance(cell.Position(12))<LakeRadius+136.;
            cell.Shape().Each([&](Relief::Face f)
            {
                const double lowest=std::min({cell.Height(f.a),cell.Height(f.b),cell.Height(f.c)});
                const double highest=std::max({cell.Height(f.a),cell.Height(f.b),cell.Height(f.c)});
                for(int body=0;body<2;++body)
                {
                    const double z=body ? LakeLevel : SeaLevel;
                    if(lowest>=z || (body && (!lake || highest<SeaLevel))) continue;
                    auto original=[&](int k) {
                        const int id=(4*j+k/5)*Horizon::Pitch+4*i+k%5;
                        return Water{cell.Position(k),z,z-cell.Height(k),id};
                    };
                    const Water a=original(f.a),b=original(f.b),c=original(f.c);
                    if(body && LakeDistance((a.p+b.p+c.p)*(1./3.))>=LakeRadius+120.) continue;
                    auto sink=[&](Water u,Water v,Water w,Pair mask)
                    {
                        assert((v.p-u.p).dot((w.p-u.p).normal())>0.);
                        for(Water q:{u,v,w})
                        {
                            ++corners;
                            auto& points=stream[body];
                            const int before=int(points.size());
                            const int at=index[body].Corner(q,mask,[&](){
                                ++vertices;
                                points.push_back(q);
                                return before;
                            });
                            if(mask.a) ++frames;
                            if(mask.a || mask.b || q.bed<0) assert(at==before);
                            const Water old=points.at(at);
                            assert(q.p.x==old.p.x && q.p.y==old.p.y && q.z==old.z && q.depth==old.depth);
                        }
                    };
                    tile.Slice(body,a,b,c,sink);
                }
            });
        }
    }
    std::printf("Still water: %d to %d vertices, %d independent foam corners\n",corners,vertices,frames);
    assert(corners>100000 && vertices*2<corners && frames>0);
}

int main()
{
    Field coast;
    coast.Populate([](const Placement&) { return true; });
    int expected=0;
    for(const auto& p:Harbour::FleetAtAnchor().models) if(p.model!=Prefab::NetShed) ++expected;
    Structures::Build([&](const Placement& p){
        if(p.model==Prefab::TideMark || p.model==Prefab::LunaPylon) ++expected;
    });
    std::printf("Registered %zu of %d waterlines\n",coast.items.size(),expected);
    assert(coast.items.size()==size_t(expected));
    CheckStillWater(coast);
    std::set<int> profiles;
    for(const auto& f:coast.items)
    {
        profiles.insert(f.slot);
        assert(f.body>=0 && f.body<3 && f.slot>0 && f.slot<16);
        assert(f.u>0 && f.v>0);
        const auto local=f.Local(f.origin);
        assert(local.x==.5 && local.y==.5);
        const auto right=f.Local(f.origin+f.forward.normal()*(.34/f.v));
        assert(std::abs(right.y-.84)<1.e-8 && std::abs(right.x-.5)<1.e-8);
    }
    assert(profiles.size()==std::size(Atlas));
    int fine=0,dual=0,coarse=0,splits=0;
    std::set<const Frame*> all;
    constexpr double span=1024.;
    for(int tx=-10;tx<10;++tx) for(int ty=-10;ty<4;++ty)
    {
        const Point lo{tx*span,ty*span};
        const auto tile=coast.Query(lo,span);
        if(tile.close.empty()) continue;
        auto check=[&](const Frame* f,Water a,Water b,Water c,Point first,Point second,Point third,int code){
            if(!f) { assert(!code); return; }
            assert(f->slot==code);
            all.insert(f);
            const auto centre=(a.p+b.p+c.p)*(1./3);
            assert((f->Local(centre)-(first+second+third)*(1./3)).length()<1.e-9);
        };
        int layer=0;
        double total=0.;
        auto verify=[&](Water a,Water b,Water c,Pair hit) {
            ++fine;
            const double area=(b.p-a.p).dot((c.p-a.p).normal())*.5;
            assert(area>0. && !hit.crowded);
            if(area<.499*Grid*Grid) ++splits;
            if(area>.51*Grid*Grid) ++coarse;
            total+=area;
            if(hit.b) { ++dual; assert(hit.a && hit.a!=hit.b); }
            check(hit.a,a,b,c,hit.First(a.p),hit.First(b.p),hit.First(c.p),hit.Code()%16);
            check(hit.b,a,b,c,hit.Second(a.p),hit.Second(b.p),hit.Second(c.p),hit.Code()/16);
            for(auto* f:tile.close) if(f->body==layer && f!=hit.a && f!=hit.b)
                for(auto p:{a.p,b.p,c.p,(a.p+b.p+c.p)*(1./3)})
                    assert(!f->Affects(p,{}));
            if(layer>0)
            {
                for(auto p:{a,b,c})
                {
                    assert(std::abs(p.depth-(.3*p.p.x-.7*p.p.y))<.001);
                    assert(std::abs(p.z-(.12*p.p.y+.48*p.p.x))<.001);
                }
            }
        };
        tile.Shelf(lo,span,verify);
        assert(total==span*span);
        for(layer=1;layer<=2;++layer)
        {
            total=0.;
            auto corner=[](Point p) { return Water{p,.12*p.y+.48*p.x,.3*p.x-.7*p.y}; };
            for(int i=0;i<64;++i) for(int j=0;j<64;++j)
            {
                const auto e=lo+Point{i*Grid,j*Grid};
                const auto a=corner(e),b=corner(e+Point{0.,Grid});
                const auto c=corner(e+Point{Grid,Grid}),d=corner(e+Point{Grid,0.});
                tile.Slice(layer,a,b,c,verify);
                tile.Slice(layer,a,c,d,verify);
            }
            assert(total==span*span);
        }
    }
    assert(all.size()==size_t(expected) && coarse>0 && splits>0 && dual>0);
    Field dry;
    dry.Populate([](const Placement&) { return false; });
    assert(dry.items.empty());
    dry.Add({Prefab::Skiff,{250.,-340.},SeaLevel+7.,0.});
    assert(dry.items.empty());
    std::printf("Breakers PASS %d triangles, %d pairs, %d simplified, %d subdivided\n",
                fine,dual,coarse,splits);
}
