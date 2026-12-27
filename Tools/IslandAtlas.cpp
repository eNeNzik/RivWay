// Bake the muted satellite layer. No text, road, route or marker is baked.
// Compile with cl /std:c++20 /O2 /EHsc /utf-8 and run from the project root.
#include "../Source/RivWay/Terrain.h"
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdint>
#include <thread>

namespace
{
using namespace RivWay;
constexpr int W=4096,H=2048,NX=1537,NY=1025;
struct Cell { float z,river,proximity; };
struct Bgr { unsigned char b,g,r; };
std::vector<Cell> ground(NX*NY);
std::vector<Bgr> image(W*H);

template<class Fn> void Each(int rows,Fn fn)
{
    std::atomic<int> line=0;
    std::array<std::thread,6> pool;
    for(auto& t:pool) t=std::thread([&] {
        int y;
        while((y=line.fetch_add(1))<rows) fn(y);
    });
    for(auto& t:pool) t.join();
}
double Grain(int x,int y)
{
    unsigned n=unsigned(x)*173743u+unsigned(y)*914699u;
    n^=n>>16; n*=2246822519u; n^=n>>13; n*=3266489917u; n^=n>>16;
    return (n>>8)/16777216.;
}
double Mix(double a,double b,double t) { return a+(b-a)*t; }
double Noise(double x,double y)
{
    const int i=int(std::floor(x)),j=int(std::floor(y));
    const double p=Smooth(x-i),q=Smooth(y-j);
    return Mix(Mix(Grain(i,j),Grain(i+1,j),p),Mix(Grain(i,j+1),Grain(i+1,j+1),p),q);
}
unsigned char Byte(double v) { return static_cast<unsigned char>(Limit(v+.5,0,255)); }
Bgr Pixel(int col,int row)
{
    const double x=(col+.5)*1536/W,y=(row+.5)*1024/H;
    const int xi=int(x),yi=int(y);
    const auto* q=&ground[yi*NX+xi];
    const double u=x-xi,v=y-yi;
    auto sample=[&](float Cell::*field) {
        return Mix(Mix(q[0].*field,q[1].*field,u),Mix(q[NX].*field,q[NX+1].*field,u),v);
    };
    const double z=sample(&Cell::z);
    const double river=sample(&Cell::river);
    const double grain=(Grain(col,row)-.5)*4.;
    const double moss=Noise(x*.022,y*.022)*.52+Noise(.08*x,.08*y)*.28+Noise(.32*x,.32*y)*.2;
    const double water=std::min({(z-SeaLevel)*.15,river*.22,(LakeDistance(MapPosition(x,y))-LakeRadius)*.19});
    if(water<1)
    {
        const double edge=Smooth((water+3)*.25);
        const double deep=4+moss*5+grain*.42+edge*15;
        return {Byte(deep+5),Byte(deep+5),Byte(deep)};
    }
    const double dx=Mix(q[1].z-q[0].z,q[NX+1].z-q[NX].z,v)/Scale;
    const double dy=Mix(q[NX].z-q[0].z,q[NX+1].z-q[1].z,u)/Scale;
    const double light=(1+.92*dx+.77*dy)/std::sqrt(1+dx*dx+dy*dy);
    const double elevation=Smooth((z-500)/770);
    double value=11+16*moss+3*elevation+grain+10*light;
    const double contour=std::abs(std::remainder(z,32.));
    value-=Smooth((1.4-contour)*.9)*3.6;
    const double urban=Smooth((410.-sample(&Cell::proximity))/250.)*Smooth((.48-std::hypot(dx,dy))/.34);
    if(urban>0 && moss>.24)
    {
        // Irregular fields, avenues and blocks alongside the road network.
        const double district=Noise(x/93.,y/93.)*2.45;
        const double a=(x-770)*.46+(y-470)*.89+district*8;
        const double b=(y-470)*.46-(x-770)*.89+district*5;
        const double width=4.6+2.4*Grain(int(b/9),11);
        const int bx=int(std::floor(a/width)),by=int(std::floor(b/9));
        const double line=std::min(std::abs(std::remainder(a,width)),std::abs(std::remainder(b,9.)));
        const double lot=10+24*Grain(bx,by)+Smooth((line-.15)*3)*22+grain;
        value=Mix(value,lot,urban*.84);
    }
    const double arid=Smooth((x-806)/231)*Smooth((493-y)/122);
    return {Byte(value*.90+elevation*4),Byte(value*1.09+2),
            Byte(value*(.85+arid*.16)+elevation*6)};
}
}

int main()
{
    (void)RivWay::Roads();
    Each(NY,[](int y) {
        for(int x=0;x<NX;++x)
        {
            const auto p=MapPosition(x,y);
            const double z=TerrainVertex(p),hill=TunnelRelief(p);
            ground[y*NX+x]={float(hill>0 ? std::max(z,Elevation(p)+hill-2.) : z),
                float(RiverDistance(p)-48),float(Nearest(p).distance)};
        }
    });
    Each(H,[](int row){for(int x=0;x<W;++x) image[row*W+x]=Pixel(x,row);});
    FILE* out=nullptr;
    if(fopen_s(&out,"Saved/T_IslandAtlas.tga","wb")) return 1;
    const uint8_t header[]={0,0,2,0,0,0,0,0,0,0,0,0,W&255,W>>8,H&255,H>>8,24,32};
    const bool ok=std::fwrite(header,1,sizeof(header),out)==sizeof(header) &&
        std::fwrite(image.data(),sizeof(Bgr),image.size(),out)==image.size();
    std::fclose(out);
    std::printf("Island terrain %d x %d  %s\n",W,H,ok?"PASS":"FAIL");
    return ok ? 0 : 1;
}
