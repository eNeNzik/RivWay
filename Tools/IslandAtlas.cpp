// Bake terrain, settlements and vegetation in their default layout.
// Roads, current routes, labels and markers remain live vector overlays.
// Build with cl /std:c++20 /O2 /EHsc /utf-8 from the project root.
#include "../Source/RivWay/Scenery.h"
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdint>
#include <thread>

namespace
{
using namespace RivWay;
constexpr int W=4096,H=4096,NX=1537,NY=1025;
constexpr double MetresX=1536.*Scale/W,MetresY=1024.*Scale/H;
struct Cell { float z,depth,proximity,shade,trees,wet,farms,town; };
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
    return .5+.5*Relief::Seed(x,y);
}
double Mix(double a,double b,double t) { return a+(b-a)*t; }
double Noise(double x,double y)
{
    return .5+.5*Relief::Noise({x,y});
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
    const double depth=sample(&Cell::depth);
    const double grain=Grain(col,row)-.5;
    const double coarse=Noise(x*.034,y*.034)-.5;
    const double gust=Noise(.24*x+coarse*1.87,.31*y+coarse*.63)-.5;
    const double tuft=Noise(.83*x,.71*y)-.5;
    if(depth>0)
    {
        const double shoal=Smooth((15.-depth)/16.);
        const double deep=6.+coarse*3+gust*3+grain*2+shoal*9+Smooth(1.-depth/3.)*15;
        return {Byte(deep+4),Byte(deep+3+shoal*2),Byte(deep*.79)};
    }

    const double dx=Mix(q[1].z-q[0].z,q[NX+1].z-q[NX].z,v)/Scale;
    const double dy=Mix(q[NX].z-q[0].z,q[NX+1].z-q[1].z,u)/Scale;
    const double slope=std::hypot(dx,dy);
    const double facing=(.684+dx*.68+dy*.454)/std::hypot(1.,slope);
    const double wet=sample(&Cell::wet);
    const double exposure=sample(&Cell::shade);
    const double rough=Smooth((slope-.19)/.86);
    const double green=sample(&Cell::trees)*(1.-rough);
    const double arid=Smooth((x-458)/217.)*Smooth((488-y)/143.);
    const double hill=Smooth((z-826+coarse*71+gust*63)/394.);
    const double wind=std::sin(z*.418+.421*tuft+.751*coarse);
    const double swale=Smooth((26-sample(&Cell::proximity))/25.);
    const double verge=1.+.131*swale;
    const double rock=3.5*wind+11*gust+4*tuft+4*grain;
    double value=23.+13.4*facing+12.*coarse+10.6*gust+11.*tuft+9.13*grain;
    value+=rough*rock+hill*(21.+9.*tuft);
    value*=verge*(1.-.211*green)*(1.-.23*wet)*(.59+.41*exposure);

    const double farms=sample(&Cell::farms)*(1.-rough);
    if(farms>0)
    {
        const double a=x+y*.06+coarse*.16,b=y-x*.03+coarse*.16;
        const int i=int(std::floor(a/43.)),j=int(std::floor(b/26.));
        const double crop=Grain(i,j);
        const double by=std::abs(std::remainder(b,26.));
        const double bx=std::abs(std::remainder(a,43.));
        const double line=std::min(bx,by);
        const double fallow=Noise(x*.0221+.393,y*.0137+4.19);
        const double rows=(crop<.437 ? a : b)+.027*gust;
        const double furrow=std::cos(rows*5.11)*.074;
        value*=1.+farms*Smooth((fallow-.13)/.43)*((.059+.514*crop+furrow)*Smooth(line/.49)-
                                                .247*Smooth((.94-line)/.671));
    }
    const double urban=sample(&Cell::town)*(1.-rough);
    if(urban>0)
    {
        const double a=.918*x+.396*y,b=-.396*x+.918*y;
        const double line=std::min(std::abs(std::remainder(a,7.)),std::abs(std::remainder(b,12.)));
        const double block=Grain(int(std::floor(a/7.)),int(std::floor(b/12.)));
        value*=1.+urban*(.517*block-.201-.218*Smooth((.56-line)/.454));
    }
    const double red=.734+.174*urban+.267*arid+.114*farms+.159*rough+.109*hill;
    const double blue=.786+.139*urban-.095*farms+.153*rough+.14*hill;
    const double wash=Smooth((6.+depth)/7.);
    value+=wash*10.;
    return {Byte(value*blue),Byte(value*(1.012+.041*green)),Byte(value*red)};
}

// Low-contrast roof and canopy silhouettes with feathered edges. The metre
// scales are intentionally independent: the chart spans 1536 by 1024 units.
void Impression(Point where,double heading,double rx,double ry,double ink,bool square=false)
{
    const auto grid=Plan(where);
    const double x=grid.x*W/1536.-.5,y=grid.y*H/1024.-.5;
    const double r=(square ? std::hypot(rx,ry) : std::max(rx,ry))+2.7;
    const int xmin=std::max(0,int(std::floor(x-r/MetresX))),xmax=std::min(W-1,int(std::ceil(x+r/MetresX)));
    const int ymin=std::max(0,int(std::floor(y-r/MetresY))),ymax=std::min(H-1,int(std::ceil(y+r/MetresY)));
    const Point f{std::cos(heading),std::sin(heading)};
    for(int j=ymin;j<=ymax;++j)
    for(int i=xmin;i<=xmax;++i)
    {
        const Point p{(i-x)*MetresX,(j-y)*MetresY};
        const double a=p.dot(f),b=p.dot(f.normal());
        const double edge=square ? std::max(std::abs(a)-rx,std::abs(b)-ry) :
            (std::sqrt((a*a)/(rx*rx)+(b*b)/(ry*ry))-1.)*std::min(rx,ry);
        if(edge>2.5) continue;
        auto& px=image[j*W+i];
        const double amount=Smooth(.5-edge*.217);
        const double value=ink*amount;
        px.b=Byte(px.b+value*.85);
        px.g=Byte(px.g+value);
        px.r=Byte(px.r+value*.902);
    }
}
void Cover()
{
    unsigned n=0;
    auto plant=[&](const Placement& p) {
        if(p.model<Prefab::Fir || p.model>Prefab::Palm) return;
        const double factor=Grain(int(n++),319);
        const double size=(2.74+factor*2.36)*p.sx;
        const double sun=Ground(p.position)>890 ? .75 : 1.;
        Impression(p.position+Point{.88,.59}*size,p.heading,size*1.29,size*.9,-14.6*sun);
        Impression(p.position-Point{.19,.12}*size,p.heading,size*1.02,size,(-4.+factor*18.)*sun);
    };
    // Streets under the flyovers read as part of the aerial image.
    // Only the actual driveable network receives the live vector overlay.
    for(const auto& street:Civic::District().streets)
    {
        const double d=.5*street.Length()+Civic::Mouth;
        const auto c=street.Centre();
        Impression(c,street.axis.heading(),d,5.6,11.,true);
        Impression(c,street.axis.heading(),d,3.46,-26.,true);
    }
    if constexpr(TownPlan::BridgeQuarter)
    {
        Impression(CityHub,0.,17.86,17.86,12.);
        Impression(CityHub,0.,15.84,15.84,-28.);
        Impression(CityHub,0.,9.83,9.83,26.);
    }
    for(const auto& p:Civic::District().parts)
    {
        if(p.model==Prefab::CivicPodium) Impression(p.position,p.heading,19.5,19.5,9.,true);
        if(p.model==Prefab::CivicCourt)
        {
            Impression(p.position,p.heading,15.7,9.27,21.,true);
            Impression(p.position,p.heading,14.,7.5,-31.,true);
        }
        if(p.model==Prefab::CivicShelter) Impression(p.position,p.heading,7.,4.,19.,true);
    }
    PlantIsland({},plant);
    const auto& town=TownPlan::Settlements().Lots();
    auto house=[](const Placement& p,double radius) {
        const Point facing{std::cos(p.heading),std::sin(p.heading)};
        const double a=radius*.69,b=radius*.44;
        const double shadow=(p.model==Prefab::GlassTower || p.model==Prefab::NorthSpire) ? 1.74 : .573;
        Impression(p.position+Point{.89,.47}*(radius*shadow),p.heading,a*1.096,b*1.244,-17.9,true);
        Impression(p.position,p.heading,a,b,16.,true);
        Impression(p.position-facing.normal()*(b*.42),p.heading,a,b*.5,23.,true);
    };
    for(const auto& p:town) house(p,p.model==Prefab::WindTower ? 4. : PlotSize(p.model));
    for(const auto& p:SiteSockets()) house(p,16.3);
    for(const auto& p:Harbour::FleetAtAnchor().models)
    {
        if(p.model==Prefab::FishingPier)
        {
            const Point toward{std::cos(p.heading),std::sin(p.heading)};
            Impression(p.position+toward*12,p.heading,15.,2.2,22.,true);
        }
        else if(p.model>=Prefab::SeaStack && p.model<=Prefab::Skerry)
        {
            const auto q=p.position;
            const double width=(p.model==Prefab::SeaStack ? 14. : 23.)*p.sx;
            Impression(q+Point{6,4},p.heading,width*1.21,p.sy*13.,-6.);
            Impression(q,p.heading,width*1.12,p.sy*12.,12.);
            Impression(q-Point{4,3},p.heading,width*.79,p.sy*8.3,13.);
        }
    }
    std::printf("Baked %u crowns, %zu buildings, %zu service lots\n",n,town.size(),SiteSockets().size());
}
void Survey(int y)
{
    for(int x=0;x<NX;++x)
    {
        const auto p=MapPosition(x,y);
        const double bed=Ground(p),hill=TunnelRelief(p);
        const double z=hill>0 ? std::max(bed,Elevation(p)+hill-2.) : bed;
        const double river=RiverDistance(p);
        double water=SeaLevel;
        if(LakeDistance(p)<LakeRadius+120.) water=std::max(water,LakeLevel);
        if(river<162.) water=std::max(water,RiverLevel(p));
        if(bed<water)
        {
            ground[y*NX+x]={float(z),float(water-bed)};
            continue;
        }
        const auto spot=Nearest(p);
        const auto area=TownPlan::Neighbourhood(p);
        double farming=0.,city=0.;
        if(area)
        {
            const auto d=Plan(p)-area->centre;
            const double front=std::hypot(d.x/area->width,d.y/area->depth);
            const double coverage=Smooth((1.-front)/.21)*Smooth((441.-spot.distance)/284.);
            if(area->kind==TownPlan::Kind::Vineyard || area->kind==TownPlan::Kind::Fields)
                farming=coverage;
            else if(TownPlan::BuiltUp(p))
                city=coverage*Smooth((219.-spot.distance)/118.);
        }
        const double forest=Botany::Zone(p,spot.segment->route==0).canopy*Botany::GroveCover(p);
        double horizon=-2.;
        for(double d:{23.,67.,156.,358.,728.})
        {
            const auto q=p-Point{.837,.547}*d;
            horizon=std::max(horizon,(Ground(q)-z)/d);
        }
        const double shade=1.-Smooth((horizon-.18)/1.263);
        const double wet=Runoff(int(std::round(p.x/Grid)),int(std::round(p.y/Grid)));
        ground[y*NX+x]={float(z),float(water-bed),float(spot.distance),float(shade),float(forest),
                         float(wet),float(farming),float(city)};
    }
}
}

int main()
{
    (void)SurveyedTerrain();
    Each(NY,Survey);
    Each(H,[](int row){for(int x=0;x<W;++x) image[row*W+x]=Pixel(x,row);});
    Cover();
    FILE* out=nullptr;
    if(fopen_s(&out,"Saved/T_IslandAtlas.tga","wb")) return 1;
    const uint8_t header[]={0,0,2,0,0,0,0,0,0,0,0,0,W&255,W>>8,H&255,H>>8,24,32};
    const bool ok=std::fwrite(header,1,sizeof(header),out)==sizeof(header) &&
        std::fwrite(image.data(),sizeof(Bgr),image.size(),out)==image.size();
    std::fclose(out);
    std::printf("Island terrain %d x %d  %s\n",W,H,ok?"PASS":"FAIL");
    return ok ? 0 : 1;
}
