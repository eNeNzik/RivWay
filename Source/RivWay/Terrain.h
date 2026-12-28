#pragma once
#include "RoadMap.h"

namespace RivWay
{
constexpr double Grid=16;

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
inline double RiverDistance(Point p,Point* closest=nullptr)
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
        const double distance=lateral.dot(lateral);
        if(distance<best)
        {
            if(closest) *closest=p-lateral*Scale;
            best=distance;
        }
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

// The relief is deterministic at every LOD. Broad warped divides split
// into small ridges without moving the level beds beneath the roads.
namespace Relief
{
inline double Seed(int x,int y)
{
    unsigned h=unsigned(x)*0x8da6b343u+unsigned(y)*0xd8163841u;
    h^=h>>16;
    h*=0x7feb352du;
    h^=h>>15;
    h*=0x846ca68bu;
    return double((h^(h>>16))&0x00ffffffu)/8388607.5-1.;
}
inline double Noise(Point p)
{
    const int x=int(std::floor(p.x)),y=int(std::floor(p.y));
    const double a=Smooth(p.x-x),b=Smooth(p.y-y);
    return (1-b)*((1-a)*Seed(x,y)+a*Seed(x+1,y))+
        b*((1-a)*Seed(x,y+1)+a*Seed(x+1,y+1));
}
inline Point Warp(Point p)
{
    return {p.x+Noise(p*(1./187))*43,p.y+Noise(p*(1./211)+Point{56,81})*49};
}
inline double Flutes(Point p)
{
    Point v=Warp(p)*(1./261);
    double sum=0,weight=1;
    for(int i=0;i<4;++i)
    {
        const double ridge=1.-std::abs(Noise(v));
        sum+=weight*(ridge*ridge-.443);
        v={v.x*1.71+v.y*1.11+51,v.y*1.71-v.x*1.11+33};
        weight*=.51;
    }
    return sum;
}
inline double Shoulder(Point p)
{
    return LakeDistance(p)-LakeRadius+45*Noise(p*(1./232))+29*Noise(p*(1./97))+
           12*Noise(p*(1./49));
}
inline double Rise(double open,double maxGrade,double height)
{
    if(open<=0 || height<=0) return 0.;
    const double front=open*maxGrade*Smooth(open/82.);
    const double r=front/height;
    return front/std::sqrt(std::sqrt(1.+r*r*r*r));
}
}

inline double TerrainVertex(Point p,double* displacement=nullptr)
{
    const auto coast=Nearest(p,-1,true);
    const double outside=(p-coast.centre).dot(coast.dir.normal());
    if(displacement) *displacement=0;
    if(outside>426) return SeaLevel-20;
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
    // Eroded buttresses have broad toes. Avoid making a vertical wall
    // around the entire valley just because the local summit is high.
    const double distance=hit.distance-59.;
    const double flutes=distance>0 ? Relief::Flutes(p) : 0.;
    const double grade=.55+mountain*1.031+canyon*.98+.21*forest;
    const double shaped=Relief::Rise(distance,grade*(1.+.379*flutes),
        relief*std::max(.24,.807+.411*flutes));
    // Keep the plaza under the interchange level.
    const double outsideTown=Smooth(((p-CityHub).length()-562)/351);
    const double raised=shaped*outsideTown;
    double amplitude=Smooth((raised-4)/111.)*(3.1+mountain*9.34+canyon*6.67+forest*2.43);
    double z=base-(hit.segment->kind==RoadKind::Pass ? 3.8 : 2.3)+raised;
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
        z-=face*apron*((.89+.11*exposure)*raised+exposure*cutback);
        amplitude*=1.-face*apron;
    }
    const double lake=LakeDistance(p);
    if(lake<LakeRadius+850)
    {
        const double reach=Relief::Shoulder(p);
        const double shore=LakeLevel-23+Smooth((reach+83)/141)*37;
        const double bank=Smooth((reach-31)/675);
        const double high=std::min(z,shore);
        z=high+(z-high)*bank;
        amplitude*=bank;
    }
    const double river=RiverDistance(p);
    if(river<178)
    {
        const double width=Relief::Noise(p*(1./236.))*15.+Relief::Noise(p*(1./83.))*8.;
        const double depth=Smooth((149+width-river)/117);
        z-=(z-base+32)*depth;
        amplitude*=1.-depth;
    }
    // The portal mesh fills the centre. Keep the coarse grid below the
    // open lanes, even when a second road passes near the hillside.
    const double hill=TunnelRelief(p);
    if(hill>0) z=std::max(z,base-2.3+hill*Smooth((hit.distance-59)/53));
    if(outside>16)
    {
        // Broad sandstone points and tidal flats alternate with steep
        // headlands. Keep the last few metres next to the road untouched.
        const double shelf=Relief::Noise(p*(1./507.)+Point{61,-8});
        const double rock=Relief::Noise(p*(1./177.)+Point{62,16});
        const double groove=Relief::Noise(p*(1./76.));
        const double shelfBreak=Smooth(.515+1.031*shelf+.446*rock);
        const double high=Smooth((z-SeaLevel-76.)/453.);
        const double headland=Smooth(.33+.643*rock+.329*groove);
        const double apron=91.+135.*shelfBreak+94.*high+36.*headland;
        const double reach=Limit(std::min({x,y,1536.-x,1024.-y})*Scale*.301+outside*.84,
                                 82.,apron);
        const double breadth=std::min(apron,reach);
        const double foot=breadth*(.487+.24*high+.127*headland);
        const double blend=Smooth((outside-16.)/foot);
        const double point=(.7*rock+.41*groove+.36*shelf);
        const double shelfZ=SeaLevel+2.7+3.7*point+headland*11.+high*28.;
        const double wave=1.26*std::sin(outside*.138+.81*rock);
        const double cliff=shelfZ+wave*headland+point*12.*high;
        const double upper=z+(cliff-z)*blend;
        const double beach=Smooth((outside-.615*foot-16.)/
                                   (breadth-.615*foot+18.+11.*groove));
        z=upper+(SeaLevel-20.-upper)*beach;
        amplitude=amplitude*(1.-blend)+6.*(1.+high*4.67)*blend*(1.-blend)+
                  2.27*headland*beach*(1.-beach);
    }
    if(displacement) *displacement=amplitude;
    return z;
}

namespace Relief
{
// Compute catchment area on the completed height field. Working down from
// the highest point makes each source contribute exactly once. Blend the
// two steepest drops and dissipate a little flow at every step to avoid a
// regular eight-way drainage pattern. The mask excludes road embankments,
// towns, lake beds and the outer rim of the survey.
struct Catchment
{
    static constexpr int left=-641,top=-641,width=1283,height=899;
    std::vector<double> bed;
    std::vector<unsigned char> runoff;

    static int Index(int x,int y)
    {
        if(x<left || y<top || x>=left+width || y>=top+height) return -1;
        return (y-top)*width+x-left;
    }

    void Weather(const std::vector<float>& erode)
    {
        constexpr int n=width*height;
        std::vector<int> order;
        order.reserve(n/3);
        runoff.assign(n,0);
        for(int i=width+1;i<n-width-1;++i)
            if(erode[i]>.002f && i%width && i%width!=width-1)
                order.push_back(i);
        std::sort(order.begin(),order.end(),[&](int a,int b) {
            return bed[a]>bed[b] || (bed[a]==bed[b] && a<b);
        });
        std::vector<float> rain(n,1.f);
        std::vector<float> cuts(n,0.f);
        constexpr int steps[]={1,width,-1,-width,width+1,width-1,-width+1,-width-1};
        for(int i:order)
        {
            int a=i,b=i;
            double x=0,y=0;
            const double z=bed[i];
            for(int j=0;j<8;++j)
            {
                const int k=i+steps[j];
                const double fall=(z-bed[k])*(j<4 ? 1. : .70710678118);
                if(fall>x) { y=x; b=a; x=fall; a=k; }
                else if(fall>y) { y=fall; b=k; }
            }
            if(x<=0.) continue;
            const double weight=x*x*x/(x*x*x+y*y*y);
            rain[a]+=float(.956*weight*rain[i]);
            if(y>0.) rain[b]+=float(.956*(1.-weight)*rain[i]);
            const double grade=x/Grid;
            const double water=Limit(std::log2(rain[i])*.197,0.,1.);
            const double incision=water*water*Smooth(grade/.94)*std::min(18.5,.513*x);
            // Break down needle-like peaks and talus above the local angle
            // of repose without depositing anything on the driving mesh.
            const double mean=(bed[i-1]+bed[i+1]+bed[i-width]+bed[i+width])*.25;
            const double frost=std::max(0.,z-mean)*.31+std::max(0.,x-Grid*1.97)*.161;
            cuts[i]=float(erode[i]*std::min(.56*x,incision+frost));
            runoff[i]=static_cast<unsigned char>(255*water*erode[i]+.5);
        }
        for(int i:order)
        {
            const double nudge=(cuts[i-1]+cuts[i+1]+cuts[i-width]+cuts[i+width])*.25;
            bed[i]-=.769*cuts[i]+.231*nudge*erode[i];
        }
    }
};
}

// Grading roads is the expensive part. Survey it at 32 m, then refine
// to a 16 m indexed mesh, including small-scale ridges on exposed faces.
// Interpolate the displacement limit too, so an adjacent knife edge never
// pushes a vertex up through a neighbouring carriageway.
inline const Relief::Catchment& SurveyedTerrain()
{
    static const auto samples=[] {
        Relief::Catchment land;
        constexpr int left=land.left,top=land.top,w=land.width,h=land.height;
        struct Survey { double height=0,amplitude=0; };
        constexpr int firstX=-321,firstY=-321,pitch=643,rows=451;
        std::vector<Survey> coarse(pitch*rows);
        auto at=[&](int i,int j)->Survey& { return coarse[(j-firstY)*pitch+i-firstX]; };
        for(int j=firstY;j<firstY+rows;++j) for(int i=firstX;i<firstX+pitch;++i)
        {
            auto& v=at(i,j);
            v.height=TerrainVertex({i*2*Grid,j*2*Grid},&v.amplitude);
        }
        std::vector<float> erode;
        land.bed.reserve(w*h);
        erode.reserve(w*h);
        for(int j=top;j<top+h;++j) for(int i=left;i<left+w;++i)
        {
            const int a=int(std::floor(i*.5)),b=int(std::floor(j*.5));
            const int c=a+(i&1),d=b+(j&1);
            const auto p=at(a,b),q=at(c,b),r=at(a,d),s=at(c,d);
            const double amount=(p.amplitude+q.amplitude+r.amplitude+s.amplitude)*.25;
            double z=(p.height+q.height+r.height+s.height)*.25;
            if(amount>0.)
            {
                const Point world{i*Grid,j*Grid};
                const double talus=Relief::Noise(world*(1./61.))*.722+
                    Relief::Noise(world*(1./31.)+Point{14,76})*.44+
                    Relief::Seed(i,j)*.229;
                z+=amount*talus;
            }
            land.bed.push_back(z);
            erode.push_back(float(Smooth((amount-.32)/4.53)*Smooth((z-SeaLevel-15.)/41.)));
        }
        land.Weather(erode);
        return land;
    }();
    return samples;
}

inline double TerrainSample(int x,int y)
{
    const auto i=Relief::Catchment::Index(x,y);
    return i<0 ? TerrainVertex({x*Grid,y*Grid}) : SurveyedTerrain().bed[i];
}

inline double Runoff(int x,int y)
{
    const auto i=Relief::Catchment::Index(x,y);
    return i<0 ? 0. : SurveyedTerrain().runoff[i]/255.;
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
    if(z<SeaLevel+3.7+variation) return 0xbfa57b;
    if(z<LakeLevel+6.5+1.21*variation && LakeDistance(p)<LakeRadius+110) return 0x988f7d;
    if(z<LakeLevel+21. && LakeDistance(p)<LakeRadius+205+39*variation) return 0x536748;
    if(slope>.81) return x>510 && x<983 && y<435 ? 0x8e4631 : 0x596268;
    if(x<502+24*std::cos(y/60)+5*variation && y<482+18*std::sin(x/65))
    {
        if(z>1157+variation*45 && slope<.593) return 0xb6c3ce;
        if(z>899+variation*56 || slope>.577) return variation>.184 ? 0x676c6c : 0x596467;
        return variation>.586 ? 0x486149 : 0x3d5747;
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
    return variation>.65 ? 0x4f663e : (x<668 ? 0x2e4939 : 0x445937);
}
}
