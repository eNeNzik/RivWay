// Bake the native Survey photographs onto the same coordinates used by the
// event map. No road paths, labels, quest state or icons are baked into it.
#include "../Source/RivWay/IslandSurvey.h"
#include <array>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <thread>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#pragma comment(lib,"windowscodecs.lib")
#pragma comment(lib,"ole32.lib")

namespace
{
using namespace RivWay;
using namespace RivWay::IslandSurvey;
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
constexpr int Width=4096,Height=4096;
constexpr int NX=1537,NY=1025;
constexpr double StepX=1536./Width,StepY=1024./Height;
constexpr double PixelX=StepX*Scale;
constexpr int RawWidth=1920,RawHeight=1080;
constexpr int Factor=4,FW=RawWidth/Factor,FH=RawHeight/Factor;

template<class Fn> void EachRow(int rows,Fn fn)
{
    std::atomic<int> line=0;
    std::array<std::thread,5> pool;
    for(auto& t:pool) t=std::thread([&] {
        int y;
        while((y=line.fetch_add(1))<rows) fn(y);
    });
    for(auto& t:pool) t.join();
}

struct RGB
{
    float r=0,g=0,b=0;
    RGB operator+(RGB a) const { return {r+a.r,g+a.g,b+a.b}; }
    RGB operator-(RGB a) const { return {r-a.r,g-a.g,b-a.b}; }
    RGB operator*(float s) const { return {r*s,g*s,b*s}; }
    float Light() const { return r*.26f+g*.65f+b*.09f; }
};
struct Sample
{
    RGB rgb;
    float weight=0;
    void Add(RGB c,float w) { rgb=rgb+c*w; weight+=w; }
    RGB Value() const { return rgb*(1.f/std::max(.00001f,weight)); }
    Sample operator+(const Sample& v) const { return {rgb+v.rgb,weight+v.weight}; }
    Sample operator-(const Sample& v) const { return {rgb-v.rgb,weight-v.weight}; }
    Sample operator*(float f) const { return {rgb*f,weight*f}; }
};

template<class T> T Bilinear(const T* a,int pitch,float u,float v)
{
    return (a[0]*(1-u)+a[1]*u)*(1-v)+(a[pitch]*(1-u)+a[pitch+1]*u)*v;
}

void Require(HRESULT hr)
{
    if(FAILED(hr)) throw std::runtime_error("Windows Imaging Component could not decode survey frame");
}

class CameraImage
{
    ComPtr<IWICImagingFactory> wic;
    std::vector<BYTE> scan;
    std::vector<RGB> blocks;
public:
    CameraImage() : scan(RawWidth*RawHeight*3),blocks(FW*FH)
    {
        Require(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));
    }
    void Load(const fs::path& path)
    {
        if(!fs::is_regular_file(path)) throw std::runtime_error("Missing "+path.filename().string());
        ComPtr<IWICBitmapDecoder> png;
        Require(wic->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,
                                              WICDecodeMetadataCacheOnLoad,&png));
        ComPtr<IWICBitmapFrameDecode> frame;
        Require(png->GetFrame(0,&frame));
        UINT w=0,h=0;
        Require(frame->GetSize(&w,&h));
        if(w!=RawWidth || h!=RawHeight) throw std::runtime_error("Expected native 1920 x 1080 images");
        ComPtr<IWICFormatConverter> pixels;
        Require(wic->CreateFormatConverter(&pixels));
        Require(pixels->Initialize(frame.Get(),GUID_WICPixelFormat24bppRGB,WICBitmapDitherTypeNone,
                                   nullptr,0.,WICBitmapPaletteTypeCustom));
        Require(pixels->CopyPixels(nullptr,RawWidth*3,UINT(scan.size()),scan.data()));
        // Filter at the source sampling rate before projection. Each texel
        // covers several camera pixels, especially on the upper ridges.
        for(int v=0;v<FH;++v) for(int u=0;u<FW;++u)
        {
            RGB sum;
            for(int j=0;j<Factor;++j)
            {
                const auto* src=scan.data()+((v*Factor+j)*RawWidth+u*Factor)*3;
                for(int i=0;i<Factor;++i,src+=3)
                    sum=sum+RGB{float(src[0]),float(src[1]),float(src[2])};
            }
            blocks[v*FW+u]=sum*(1.f/(Factor*Factor));
        }
    }
    RGB Read(double u,double v) const
    {
        const double x=Limit(u/Factor-.5,0.,FW-1.001),y=Limit(v/Factor-.5,0.,FH-1.001);
        return Bilinear(blocks.data()+int(y)*FW+int(x),FW,float(x-int(x)),float(y-int(y)));
    }
};

struct GroundCell
{
    float z=0,dry=0,shore=0;
    GroundCell operator+(GroundCell v) const { return {z+v.z,dry+v.dry,shore+v.shore}; }
    GroundCell operator*(float a) const { return {z*a,dry*a,shore*a}; }
};
std::vector<GroundCell> relief;
std::vector<Sample> photo;

template<class T> T AtUV(const std::vector<T>& grid,int col,int row)
{
    const double x=(col+.5)*StepX, y=(row+.5)*StepY;
    return Bilinear(grid.data()+int(y)*NX+int(x),NX,float(x-int(x)),float(y-int(y)));
}

void Survey(int y)
{
    for(int x=0;x<NX;++x)
    {
        const auto p=MapPosition(x,y);
        const double bed=Ground(p);
        double water=SeaLevel;
        if(LakeDistance(p)<LakeRadius+120.) water=std::max(water,LakeLevel);
        if(RiverDistance(p)<162.) water=std::max(water,RiverLevel(p));
        double z=std::max(bed,water);
        if(TunnelRelief(p)>0) z=std::max(z,TunnelCrest(p));
        const auto hit=Nearest(p);
        if(!hit.segment->tunnel() && hit.distance<hit.halfWidth+1.5)
            z=std::max(z,Surface(p,hit.main()));
        relief[y*NX+x]={float(z),float(Smooth((bed-water+.3)*.7)),float(bed>SeaLevel || water>SeaLevel)};
    }
}

// Orthorectify each photograph at the local ground, deck or water height.
// The camera faces almost straight down, +X at top and +Y on the right.
// A linear stitch in screen space would disconnect roads on steep slopes.
void Project(const Sector& tile,const CameraImage& frame)
{
    const auto p=tile.Centre();
    const double halfX=Columns*Grid*.5,halfY=Rows*Grid*.5;
    constexpr double overlap=.132;
    const auto centre=Plan(p);
    const int x0=std::max(0,int((centre.x-halfX*(1.+overlap)/Scale)/StepX));
    const int x1=std::min(Width,1+int((centre.x+halfX*(1.+overlap)/Scale)/StepX));
    const int y0=std::max(0,int((centre.y-halfY*(1.+overlap)/Scale)/StepY));
    const int y1=std::min(Height,1+int((centre.y+halfY*(1.+overlap)/Scale)/StepY));
    const double f=.5*RawWidth/std::tan(Lens*Pi/360.);
    const double s=Inset/std::hypot(Inset,Clearance),c=Clearance/std::hypot(Inset,Clearance);
    for(int y=y0;y<y1;++y) for(int x=x0;x<x1;++x)
    {
        const auto q=MapPosition((x+.5)*StepX,(y+.5)*StepY)-p;
        const double d=std::max(std::abs(q.x)/halfX,std::abs(q.y)/halfY);
        const double w=Smooth((1.+overlap-d)/(2.*overlap));
        if(!w) continue;
        const double dz=AtUV(relief,x,y).z-tile.top-Clearance;
        const double factor=f/(s*(q.x+Inset)-c*dz);
        const double u=.5*RawWidth+factor*q.y,v=.5*RawHeight-factor*(c*(q.x+Inset)+s*dz);
        if(u<1 || v<1 || u>=RawWidth-1 || v>=RawHeight-1) continue;
        const double a=.25*factor*PixelX;
        photo[y*Width+x].Add((frame.Read(u,v-a)+frame.Read(u,v+a))*.5f,float(w));
    }
}

// Two scales of colour computed in plan coordinates (one sample per 11.5 m).
// Mixing only their difference keeps the small rock, shadow and tree detail
// of the actual photograph. Neutral roof, road, water and snow pixels are
// excluded both from the palette and from the colour adjustment.
std::vector<Sample> local,regional;
std::vector<Sample> coast,smallWater,deepWater;

float Wet(RGB c)
{
    return float(Smooth((c.b-c.r-1.)/13.)*(1.-Smooth((c.Light()-128.)/49.)));
}

float ColourWeight(RGB c)
{
    const auto y=c.Light();
    const float sat=std::max(c.r,c.g)-c.b;
    return float(Smooth((sat-3.)/22.)*Smooth((y-17.)/37.)*Smooth((239.-y)/34.));
}

void Average(std::vector<Sample>& src,int radius,int passes)
{
    std::vector<Sample> tmp(src.size());
    auto scan=[&](int off,int step,int count) {
        Sample sum;
        for(int i=0;i<radius;++i) sum=sum+src[off+i*step];
        for(int i=0;i<count;++i)
        {
            const int hi=i+radius,lo=i-radius-1;
            if(hi<count) sum=sum+src[off+hi*step];
            if(lo>=0) sum=sum-src[off+lo*step];
            tmp[off+i*step]=sum*(1.f/(std::min(count,hi+1)-std::max(0,lo+1)));
        }
    };
    for(int p=0;p<passes;++p)
    {
        EachRow(NY,[&](int y) { scan(y*NX,1,NX); });
        src.swap(tmp);
        EachRow(NX,[&](int x) { scan(x,NX,NY); });
        src.swap(tmp);
    }
}

void Palettes()
{
    EachRow(NY,[](int y) {
        for(int x=0;x<NX;++x)
        {
            const int i=y*NX+x;
            const auto& g=relief[i];
            const int u=std::min(Width-1,int(x/StepX)),v=std::min(Height-1,int(y/StepY));
            const auto& src=photo[v*Width+u];
            const auto c=src.Value();
            local[i].Add(c,g.dry*ColourWeight(c));
            smallWater[i].Add(c,(1.f-g.dry)*Wet(c)*float(Smooth(src.weight*3.)));
            const auto p=MapPosition(x,y);
            const Ecology::Climate zone(p);
            const double desert=zone.arid*(1.-zone.peaks);
            // Climate weights follow the same noisy ridgelines as the 3D
            // ground. Use their local variation to limit the colour blend.
            coast[i]={{float(desert),float(desert*zone.dunes),
                      float((1.-desert)*(zone.crops-zone.timber))},g.shore};
        }
    });
    deepWater=smallWater;
    Average(smallWater,2,1);
    Average(deepWater,21,3);
    regional=local;
    Average(local,2,2);
    Average(regional,24,3);
    Average(coast,15,2);
}

struct Bgr { unsigned char b,g,r; };
std::vector<Bgr> image;
unsigned char Byte(float n) { return static_cast<unsigned char>(Limit(n+.5,0,255)); }

RGB Colour(int x,int y,const Sample& src)
{
    const auto g=AtUV(relief,x,y);
    const auto env=AtUV(coast,x,y);
    RGB c=src.Value();
    const float a=env.rgb.r,b=env.rgb.g,t=std::abs(env.rgb.b);
    const float border=std::max({a*(1-a),b*(1-b),t*(1-t)});
    if(border>.002f && g.dry>.01f)
    {
        const auto nearTone=AtUV(local,x,y);
        const auto farTone=AtUV(regional,x,y);
        const auto delta=farTone.Value()-nearTone.Value();
        const float amount=ColourWeight(c)*g.dry*float(Smooth(5.*border)*
                          Smooth(5.*nearTone.weight)*Smooth(5.*farTone.weight));
        const float light=delta.Light();
        c=c+(delta-RGB{light,light,light}*.34f)*(.83f*amount);
    }
    if(g.dry<1.f)
    {
        // Reflections vary with the angle of each survey camera. Transfer
        // the local tint of open water toward the surrounding water body,
        // preserving the small wave highlights, bridge and pale surf.
        const auto here=AtUV(smallWater,x,y);
        const auto body=AtUV(deepWater,x,y);
        const float influence=(1.f-g.dry)*Wet(c)*float(Smooth(here.weight*6.)*Smooth(body.weight*6.));
        if(influence>0.f)
        {
            const RGB level=body.Value();
            const RGB flat=level*.72f+RGB{22,56,75}*.28f;
            const RGB wave=c-here.Value();
            const RGB target=flat+wave*.72f;
            c=c+(target-c)*(.89f*influence);
        }
    }
    constexpr RGB ocean{7.f,10.f,13.f};
    const int edge=std::min({x,y,Width-1-x,Height-1-y});
    const float alpha=float(Smooth(env.weight*1.94)*Smooth(src.weight*2.)*Smooth(edge/24.));
    return ocean+(c-ocean)*alpha;
}

void Bake(const fs::path& folder)
{
    const auto& sectors=Views();
    relief.resize(NX*NY);
    photo.resize(Width*Height);
    EachRow(NY,Survey);
    CameraImage frame;
    for(size_t i=0;i<sectors.size();++i)
    {
        const auto& tile=sectors[i];
        wchar_t name[80];
        swprintf_s(name,L"Sector%03zu_%02d_%02d.png",i,tile.Column(),tile.Row());
        frame.Load(folder/name);
        Project(tile,frame);
    }
    local.resize(NX*NY);
    coast.resize(NX*NY);
    smallWater.resize(NX*NY);
    Palettes();
    image.resize(Width*Height);
    std::atomic<int> missing=0;
    EachRow(Height,[&](int y) {
        int gaps=0;
        for(int x=0;x<Width;++x)
        {
            const int i=y*Width+x;
            if(photo[i].weight<.01f && AtUV(relief,x,y).dry>.52f) ++gaps;
            const auto c=Colour(x,y,photo[i]);
            image[i]={Byte(c.b),Byte(c.g),Byte(c.r)};
        }
        missing+=gaps;
    });
    if(missing.load()>0)
        throw std::runtime_error("Uncovered land pixels: "+std::to_string(missing.load()));
    static_assert(sizeof(Bgr)==3);
    FILE* out=nullptr;
    if(fopen_s(&out,"Saved/T_IslandAtlas.tga","wb")) throw std::runtime_error("Cannot write the atlas");
    const uint8_t header[]={0,0,2,0,0,0,0,0,0,0,0,0,Width&255,Width>>8,Height&255,Height>>8,24,32};
    const bool ok=std::fwrite(header,1,sizeof(header),out)==sizeof(header) &&
        std::fwrite(image.data(),sizeof(Bgr),image.size(),out)==image.size();
    if(std::fclose(out)!=0 || !ok) throw std::runtime_error("Incomplete TGA file");
    std::printf("Atlas PASS: %zu views, %d x %d, no missing land pixels\n",sectors.size(),Width,Height);
}
}

int wmain(int argc,wchar_t** argv)
{
    if(argc!=2 || !fs::is_directory(argv[1]))
    {
        std::fprintf(stderr,"Usage: Saved\\IslandAtlas.exe Saved\\Tests\\IslandNowViews\n");
        return 2;
    }
    const HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    if(FAILED(init)) return 3;
    int code=0;
    try { Bake(argv[1]); }
    catch(const std::exception& e) { std::fprintf(stderr,"Atlas error: %s\n",e.what()); code=1; }
    CoUninitialize();
    return code;
}
