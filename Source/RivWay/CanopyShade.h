#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace RivWay::Canopy
{
// A world-fixed 75 cm sampling grid. The moving window is only 256 KiB.
// Its origin always snaps to whole texels. Nearby pixels are therefore
// identical before and after a refresh, even when crossing the origin.
constexpr int Size=512, Step=48;
constexpr float Pitch=.75f, Span=Size*Pitch, Bin=48.f, MaxRadius=24.f;
struct Window
{
    int x=0,y=0;
    static int Anchor(double metres) { return int(std::floor(metres/(Pitch*Step)+.5))*Step-Size/2; }
    Window(double east,double north):x(Anchor(east)),y(Anchor(north)) {}
    bool operator==(const Window&) const = default;
};
class Field
{
    struct Tree { float x,y,r; };
    std::unordered_map<std::uint64_t,std::vector<Tree>> grid;
    static std::uint64_t Key(int x,int y)
    {
        return (std::uint64_t(std::uint32_t(x))<<32)|std::uint32_t(y);
    }
    static int Cell(float p) { return int(std::floor(p/Bin)); }
public:
    int count=0;
    void Plant(float x,float y,float radius)
    {
        if(!(radius>.1f)) return;
        grid[Key(Cell(x),Cell(y))].push_back({x,y,std::clamp(.91f*radius+.81f,1.24f,MaxRadius)});
        ++count;
    }
    int Draw(Window view,std::uint8_t* out) const
    {
        std::fill_n(out,Size*Size,std::uint8_t(0));
        int live=0;
        const float west=float(view.x)*Pitch,north=float(view.y)*Pitch;
        for(int y=Cell(north-MaxRadius);y<=Cell(north+Span+MaxRadius);++y)
        for(int x=Cell(west-MaxRadius);x<=Cell(west+Span+MaxRadius);++x)
        {
            auto tile=grid.find(Key(x,y));
            if(tile==grid.end()) continue;
            for(auto tree:tile->second)
            {
                const float u=tree.x/Pitch-.5f;
                const float v=tree.y/Pitch-.5f;
                const float r=tree.r/Pitch,inv=1.f/(r*r);
                const int x0=std::max(0,int(std::ceil(u-r))-view.x),x1=std::min(Size-1,int(std::floor(u+r))-view.x);
                const int y0=std::max(0,int(std::ceil(v-r))-view.y),y1=std::min(Size-1,int(std::floor(v+r))-view.y);
                if(x0>x1 || y0>y1) continue;
                ++live;
                // Soft occlusion from the whole crown plus closer trunk contact.
                // Multiply remaining sky visibility when crowns overlap.
                for(int j=y0;j<=y1;++j)
                {
                    const float dy=float(view.y+j)-v;
                    auto* row=out+j*Size;
                    for(int i=x0;i<=x1;++i)
                    {
                        const float dx=float(view.x+i)-u;
                        const float d=(dx*dx+dy*dy)*inv;
                        if(d>=1.f) continue;
                        const float core=std::max(0.f,1.f-8.6f*d);
                        const float cover=.46f*(1.f-d)*(1.f-d)+.33f*core*core;
                        row[i]+=std::uint8_t(float(255-row[i])*cover+.5f);
                    }
                }
            }
        }
        return live;
    }
};
}
