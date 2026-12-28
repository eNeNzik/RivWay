#include "../Source/RivWay/Terrain.h"
#include "../Source/RivWay/HorizonMesh.h"
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>

using namespace RivWay;
using namespace RivWay::Horizon;

// Cancel oppositely oriented half-edges. A crack or a T-junction
// changes this set even if the area and outer vertex count are identical.
static std::vector<uint64_t> Boundary(const std::vector<int>& list)
{
    std::vector<uint64_t> edges,open;
    edges.reserve(list.size());
    for(size_t i=0;i<list.size();i+=3)
        for(int j=0;j<3;++j)
        {
            const int a=list[i+j],b=list[i+(j+1)%3];
            assert(a!=b);
            edges.push_back((uint64_t(std::min(a,b))<<32) | (uint64_t(std::max(a,b))<<1) | uint64_t(a>b));
        }
    std::sort(edges.begin(),edges.end());
    for(size_t i=0;i<edges.size();)
    {
        const auto item=edges[i++];
        if(i<edges.size() && (edges[i]>>1)==(item>>1))
        {
            assert(edges[i]==(item^1));
            ++i;
            assert(i==edges.size() || (edges[i]>>1)!=(item>>1));
        }
        else open.push_back(item);
    }
    return open;
}

int main()
{
    int faces=0,reduced=0,tiles=0;
    int parents=0,eligible=0,saved=0,group=0,members=0,proxy=0;
    std::vector<int> grid(Pitch*Pitch),index,perimeter(Pitch*Pitch);
    std::vector<double> heights(grid.size());
    std::vector<Span> spans(Cells*Cells);
    for(int ty=-10;ty<=3;++ty) for(int tx=-10;tx<=9;++tx)
    {
        if(tx%2==0) group=members=proxy=0;
        std::fill(grid.begin(),grid.end(),-1);
        std::fill(perimeter.begin(),perimeter.end(),0);
        index.clear();
        auto xy=[](int k) { return Point{double(k%Pitch),double(k/Pitch)}; };
        auto boundary=[](int k)
        {
            return k<Pitch || k%Pitch==0 || k%Pitch==Pitch-1 || k/Pitch==Pitch-1;
        };
        auto note=[&](int k) { if(boundary(k)) perimeter[k]=1; };
        int original=0;
        for(int j=0;j<Cells;++j) for(int i=0;i<Cells;++i)
        {
            Relief::Cell cell(tx*Cells+i,ty*Cells+j);
            const auto p=cell.Position(12);
            auto& span=spans[j*Cells+i];
            span.begin=int(index.size());
            span.keep=LakeDistance(p)<LakeRadius+136. || RiverDistance(p)<174.;
            auto add=[&](int k)
            {
                const int n=(4*j+k/5)*Pitch+4*i+k%5;
                heights[n]=cell.Height(k);
                return grid[n]=n;
            };
            cell.Shape().Each([&](Relief::Face f)
            {
                const int a=add(f.a),b=add(f.b),c=add(f.c);
                if(std::min({heights[a],heights[b],heights[c]})<SeaLevel+1.2) span.keep=true;
                if(std::max({heights[a],heights[b],heights[c]})<SeaLevel) return;
                index.insert(index.end(),{a,b,c});
                note(a);note(b);note(c);
                const auto u=xy(b)-xy(a),v=xy(c)-xy(a);
                original+=int(u.y*v.x-u.x*v.y);
            });
            span.end=int(index.size());
        }
        if(!original) continue;
        ++tiles;
        std::vector<int> product;
        product.reserve(index.size());
        int emitted=0,area=0;
        const int removed=Reduce(grid.data(),spans.data(),index.data(),
            [&](int k) { assert(k>=0 && k<int(grid.size()) && grid[k]==k); return heights[k]; },
            [&](int a,int b,int c)
            {
                ++emitted;
                product.insert(product.end(),{a,b,c});
                for(int k:{a,b,c})
                {
                    assert(k>=0 && grid[k]==k);
                    if(boundary(k)) { assert(perimeter[k]); perimeter[k]=2; }
                }
                const auto u=xy(b)-xy(a),v=xy(c)-xy(a);
                const double twice=u.y*v.x-u.x*v.y;
                assert(twice>0);
                area+=int(twice);
                // Probe each retained triangle against the original relief.
                const Point q=(xy(a)+xy(b)+xy(c))*(1./3.);
                const Point origin={tx*Cells*Grid,ty*Cells*Grid};
                const auto world=origin+q*(Grid/4.);
                const double source=Ground(world);
                assert(std::abs(source-(heights[a]+heights[b]+heights[c])/3.)<=Deviation+.025);
            });
        assert(Boundary(product)==Boundary(index));
        assert(original==area && emitted+removed==int(index.size()/3));
        assert(std::find(perimeter.begin(),perimeter.end(),1)==perimeter.end());
        faces+=int(index.size()/3);
        reduced+=removed;
        group+=emitted+removed;
        proxy+=emitted;
        if(Economical(++members,group,proxy))
        {
            ++parents;
            eligible+=group;
            saved+=group-proxy;
        }
    }
    std::printf("Terrain hierarchy %d parents, %d combined faces, saving %d\n",parents,eligible,saved);
    assert(tiles>50 && reduced>0 && parents>0 && saved>eligible/4);
    std::printf("Terrain HLOD PASS %d tiles, %d to %d faces, unchanged borders and plan area\n",tiles,faces,faces-reduced);
}
