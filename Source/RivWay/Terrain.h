#pragma once
#include "RoadMap.h"

namespace RivWay
{
constexpr double Grid=32;

// Each hill is centred between the actual portals. Its longer axis runs
// across the road, so the ridge continues well beyond both sides of the bore.
struct TunnelHill
{
    Point entrance,exit;
    double relief(Point p) const
    {
        const Point offset=p-(entrance+exit)*.5;
        if(offset.dot(offset)>440*440) return 0;
        const Point axis=exit-entrance;
        const double length=axis.length();
        const double cross=offset.dot(axis.normal())/length;
        const double along=offset.dot(axis)/length;
        const double lateral=cross+28*std::sin(p.y/112)+18*std::cos(p.x/73);
        const double longitudinal=along+cross*.21+14*std::sin(cross/41)+9*std::sin(p.x/23+p.y/37);
        const double crest=Smooth(1-std::abs(longitudinal)/(.5*length+98));
        const double flank=Smooth(1-std::abs(lateral)/315);
        const double rock=12*std::sin(p.x/38+p.y/61)+9*std::cos(p.y/24-p.x/47)
            +5*std::cos(p.x/13-p.y/15)+3*std::sin(p.x/6+p.y/9);
        return (117+rock)*crest*flank;
    }
};

inline const std::vector<TunnelHill>& TunnelHills()
{
    static const auto hills=[] {
        std::vector<TunnelHill> result;
        int previous=0;
        for(const auto& s:Roads())
        {
            const int bore=s.tunnel();
            if(bore && bore!=previous) result.push_back({s.a,s.b});
            if(bore) result.back().exit=s.b;
            previous=bore;
        }
        return result;
    }();
    return hills;
}

inline double TunnelRelief(Point p)
{
    double height=0;
    for(const auto& hill:TunnelHills()) height=std::max(height,hill.relief(p));
    return height;
}

inline double TunnelRadius(Point p)
{
    double endDistance=1000;
    for(const auto& hill:TunnelHills())
        endDistance=std::min({endDistance,(p-hill.entrance).length(),(p-hill.exit).length()});
    return 46+93*Smooth(endDistance/85);
}

inline double TunnelCrest(Point p)
{
    return Elevation(p)-2.3+std::max(19.,TunnelRelief(p));
}

constexpr Point River[]={{596,396},{563,416},{559,461},{541,482},{524,507},{466,510},{437,517},
    {450,545},{441,561},{417,561},{350,550},{316,557},{279,580},{286,594},{312,608},
    {314,619},{286,644},{293,660},{320,665},{398,652},{421,663},{426,677},{401,713},
    {413,731},{442,753},{468,760},{503,757},{524,769},{506,799},{531,822},{540,868}};
inline double RiverDistance(Point p)
{
    const Point q=Plan(p);
    if(q.x<250 || q.x>616 || q.y<370 || q.y>880) return 10000;
    double best=1e20;
    Point start=River[0];
    for(unsigned i=1;i<sizeof(River)/sizeof(Point);i++)
    {
        const Point d=River[i]-start;
        const Point offset=q-start;
        const Point lateral=offset-d*Limit(offset.dot(d)/d.dot(d),0,1);
        best=std::min(best,lateral.dot(lateral));
        start=River[i];
    }
    return std::sqrt(best)*Scale;
}

inline double PassFace(Point p)
{
    const auto [x,y]=Plan(p);
    return Smooth((x-196)/64)*Smooth((489-x)/50)*Smooth((y-227)/57)*Smooth((501-y)/68);
}

inline Point HillsideGradient(Point p)
{
    return {(Elevation({p.x+2,p.y})-Elevation({p.x-2,p.y}))*.25,
            (Elevation({p.x,p.y+2})-Elevation({p.x,p.y-2}))*.25};
}

inline double TerrainVertex(Point p)
{
    const auto coast=Nearest(p,-1,true);
    const double outside=(p-coast.centre).dot(coast.dir.normal());
    if(outside>64) return SeaLevel-20;
    const auto hit=Nearest(p);
    const auto [x,y]=Plan(p);
    const double mountain=Smooth((565-x)/125)*Smooth((524-y)/95);
    const double canyon=Smooth((493-y)/87)*Smooth((x-472)/158)*Smooth((1050-x)/192);
    const double forest=Smooth((953-x)/188)*Smooth((y-378)/120);
    const double stone=std::sin(p.x/477+p.y/290)+.51*std::cos(p.y/121-p.x/245)
        +.31*std::sin(p.x/88+p.y/141)+.15*std::sin(p.y/47-p.x/56);
    const double ridge=1-std::min(1.,std::abs(stone*.6));
    const double crags=Smooth((ridge-.34)*4);
    auto crest=[](double delta,double breadth) { return Smooth(1-std::abs(delta)/breadth); };
    const double divide=crest(y-437-19*std::sin(x/63),66);
    const double spur=crest(x-550-24*std::sin(y/46),61);
    const double bluff=crest(x-982-27*std::sin(y/70),55);
    const double spines=crest(x-308+63*std::sin(y/54)+14*std::sin(y/19),127)
        +.6*crest(y-352+46*std::cos(x/60),84);
    const double desert=Smooth((x-938)/142)*Smooth((468-y)/120);
    const double rolling=22+12*stone+forest*(64+92*ridge)+canyon*(88+247*crags)
        +desert*(18+56*ridge)+mountain*(92+445*ridge+137*crags+244*spines);
    const double base=Elevation(p);
    const double relief=rolling+divide*(215+66*std::sin(x/51))+spur*266+bluff*192
        +crest(y-736-23*std::cos(x/91),49)*89;
    // Keep the road corridor clear even along the diagonals of coarse triangles.
    const double cut=Smooth((hit.distance-59)/(mountain>.45 ? 163 : 248));
    // Keep the plaza under the interchange level. Distant desert ridges
    // emerge beyond the urban blocks, gradually returning to full relief.
    const double outsideTown=Smooth(((p-CityHub).length()-562)/351);
    double z=base-(hit.segment->kind==RoadKind::Pass ? 3.8 : 2.3)+cut*relief*outsideTown;
    // Open the valley below each traverse, keeping a rock face above it.
    // Probe both sides of the contour so adjacent switchbacks blend together.
    const double face=PassFace(p);
    if(face>0 && hit.distance>15)
    {
        const Point slope=HillsideGradient(p);
        const Point step=slope*(37/std::max(.05,slope.length()));
        const double exposure=Smooth((Nearest(p-step).distance-Nearest(p+step).distance+18)/65);
        const double apron=Smooth((595-hit.distance)/362);
        const double cutback=Smooth((hit.distance-15)/115)*(104+14*stone);
        z-=face*apron*((.89+.11*exposure)*cut*relief+exposure*cutback);
    }
    const double lake=LakeDistance(p);
    if(lake<LakeRadius+380)
    {
        const double shore=LakeLevel-23+Smooth((lake-LakeRadius+85)/140)*37;
        z-=std::max(0.,z-shore)*Smooth((LakeRadius+380-lake)/321);
    }
    const double river=RiverDistance(p);
    if(river<146) z-=(z-base+32)*Smooth((146-river)/99);
    // The portal mesh fills the centre. Keep the coarse grid below the
    // open lanes, even when a second road passes near the hillside.
    const double hill=TunnelRelief(p);
    if(hill>0) z=std::max(z,base-2.3+hill*Smooth((hit.distance-59)/53));
    if(outside>12) z+=(SeaLevel-20-z)*Smooth((outside-12)/52);
    return z;
}

// Share the sampled elevation grid between landscape tiles and all their
// sockets. The one-sample overlap is used to blend normals across tile edges.
inline double TerrainSample(int x,int y)
{
    constexpr int left=-321,top=-321,w=643,h=451;
    if(x<left || y<top || x>=left+w || y>=top+h)
        return TerrainVertex({x*Grid,y*Grid});
    static const auto samples=[] {
        std::vector<double> values;
        values.reserve(w*h);
        for(int j=top;j<top+h;++j) for(int i=left;i<left+w;++i)
            values.push_back(TerrainVertex({i*Grid,j*Grid}));
        return values;
    }();
    return samples[(y-top)*w+x-left];
}

struct GroundPatch
{
    double height;
    Point grade;
};

// Intersect the actual triangle under each planting. A sloped bank must
// carry its rocks and ground cover at the same angle as the rendered soil.
inline GroundPatch SampleGround(Point p)
{
    const int i=int(std::floor(p.x/Grid)),j=int(std::floor(p.y/Grid));
    const Point t=p-Point{i*Grid,j*Grid};
    const double z0=TerrainSample(i,j),z1=TerrainSample(i+1,j+1);
    const bool first=t.x>t.y;
    const double z=first ? TerrainSample(i+1,j) : TerrainSample(i,j+1);
    const Point plane=(first ? Point{z-z0,z1-z} : Point{z1-z,z-z0})*(1/Grid);
    return {z0+t.dot(plane),plane};
}

inline double Ground(Point p) { return SampleGround(p).height; }

inline unsigned TerrainColor(Point p,double z,double slope)
{
    const auto [x,y]=Plan(p);
    const double variation=std::sin(x/12+y/5+.9*std::cos(x/18))+std::sin(y/16-x/8+std::sin(y/6))
        +.52*std::sin(x/4.7+y/3.6);
    if(z<SeaLevel+4) return 0xbfa57b;
    if(slope>.81) return x>510 && x<983 && y<435 ? 0x8e4631 : 0x596268;
    if(x<502+24*std::cos(y/60)+5*variation && y<482+18*std::sin(x/65))
    {
        if(z>1080+variation*55 && slope<.69) return 0xe2eced;
        return z>575 ? 0x768492 : 0x3f6052;
    }
    if(y<416-31*std::cos(x/94) && x>488)
    {
        const double landscaped=(p-CityHub).length()-variation*24;
        if(landscaped<412) return variation>.48 ? 0x78874a : 0x637943;
        if(landscaped<474) return 0x9b945d;
        if(x>970+30*std::sin(y/35)) return variation>.6 ? 0xe4b578 : 0xd69f5e;
        return variation>0 ? 0xb96540 : 0x974931;
    }
    if(x>981+32*std::cos(y/38) && y<789+11*variation)
    {
        constexpr unsigned fields[]={0x87963b,0xb39b4a,0x748743,0xc8a45b,0x939c42};
        return fields[(int((x+y*.06)/43)*7+int((y-x*.03)/26)*3)%5];
    }
    return variation>.65 ? 0x507542 : (x<668 ? 0x2a573e : 0x54733b);
}
}
