#pragma once
#include "TownZones.h"
#include "TerrainCells.h"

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
    // Include the outermost 527 m of carved bank in the quick rejection.
    if(q.x<232 || q.x>643 || q.y<349 || q.y>915) return 10000;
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

// Heights in metres, surveyed along the stream rather than the road.
// Within each reach the water plane is perpendicular to the channel.
// Blend neighbouring projections on the inside of a bend, where simply
// switching to the nearest segment leaves a visible step across the water.
constexpr double RiverMarks[]={403.,395.,375.,371.,364.,359.,356.,351.,345.,342.,
    338.,334.,327.,308.,278.,253.,207.,183.,176.,166.,145.,124.,99.,76.,
    32.,18.,14.,10.,-3.,-16.,SeaLevel};
static_assert(std::size(RiverMarks)==std::size(River));
inline double RiverLevel(Point p)
{
    const Point q=Plan(p);
    double sum=0.,amount=0.;
    constexpr double span=63./Scale;
    for(unsigned i=1;i<std::size(River);++i)
    {
        const auto a=River[i-1],b=River[i];
        const Point line=b-a,delta=q-a;
        const double t=Limit(delta.dot(line)/line.dot(line),0.,1.);
        const Point across=delta-line*t;
        const double d2=across.dot(across);
        // A smooth inverse sixth-power weight extends to both banks.
        const double r=span*span+d2;
        const double weight=1./(r*r*r);
        const double e=t*t*(3.-2.*t);
        const double height=RiverMarks[i-1]+(RiverMarks[i]-RiverMarks[i-1])*(.64*t+.36*e);
        sum+=weight*height;
        amount+=weight;
    }
    const double lip=Smooth((q.y-849.)/14.);
    return (sum/amount)*(1.-lip)+SeaLevel*lip;
}

inline Point RiverGradient(Point p)
{
    return {(RiverLevel({p.x+1.,p.y})-RiverLevel({p.x-1.,p.y}))*.5,
            (RiverLevel({p.x,p.y+1.})-RiverLevel({p.x,p.y-1.}))*.5};
}

// Entire bends are carved on the coarse survey. Keep the finer bank pass
// local to the valley, including a margin around the source and mouth.
inline bool NearChannel(Point p)
{
    const Point q=Plan(p);
    return q.x>264 && q.x<611 && q.y>381 && q.y<883;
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

inline double TerrainVertex(Point p,double* displacement=nullptr,double* margin=nullptr)
{
    const auto coast=Nearest(p,-1,true);
    const double outside=(p-coast.centre).dot(coast.dir.normal());
    if(displacement) *displacement=0;
    if(margin) *margin=520;
    if(outside>426) return SeaLevel-20;
    const auto hit=Nearest(p);
    if(margin) *margin=hit.distance-hit.halfWidth;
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
    // Recover dunes between the ramps, while leaving the surveyed motorway
    // deck elevations, shoulders and the approaches to each pier undisturbed.
    const double hubRange=(p-CityHub).length();
    const double outsideTown=TownPlan::BridgeQuarter ? Smooth((hubRange-562)/351) : 1.;
    const double ripple=!TownPlan::BridgeQuarter && hubRange<925. && hit.distance>21. ?
        Smooth((925.-hubRange)/352.)*Smooth((hit.distance-21.)/46.)*
        (1.64*Relief::Noise(p*(1./79.))+.65*Relief::Noise(p*(1./39.)+Point{74,-25})) : 0.;
    const double raised=shaped*outsideTown+ripple;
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
    // The portal mesh fills the centre. Keep the coarse grid below the
    // open lanes, even when a second road passes near the hillside.
    const double hill=TunnelRelief(p);
    if(hill>0) z=std::max(z,base-2.3+hill*Smooth((hit.distance-59)/53));
    const double river=RiverDistance(p);
    if(river<527.)
    {
        // Incise a rounded bed *after* building the portal hills. Widen
        // the valley below high bluffs so softening their toes cannot
        // dam the channel. Never raise the ground on a road platform.
        const double flood=RiverLevel(p);
        const double gravel=Relief::Noise(p*(1./246.))+.53*Relief::Noise(p*(1./87.));
        const double gorge=Smooth((z-flood-67.)/270.);
        const double reach=12.+12.*Smooth((y-400.)/336.);
        // The source is a spring below the tunnel. Narrow the first pool
        // before it reaches the junction so no isolated crescent of water
        // appears on the uphill side of the feeder road.
        const auto spring=MapPosition(River[0].x,River[0].y);
        const auto source=p-spring;
        const double upstream=source.dot({.546,-.838});
        const double head=Smooth((164.-source.length())/61.)*Smooth((upstream-6.)/46.);
        const double shore=std::max(0.,river*(1.+1.37*head)-reach-gravel*16.);
        const double climb=std::sqrt(shore*shore+26.*26.)-26.;
        const double bank=flood-17.+climb*(.639+.477*gorge-.087*gravel);
        const double width=Smooth((527.-river)/177.);
        const double cut=width*std::min(0.,bank-z);
        z+=cut;
        amplitude*=Smooth((river-68.)/121.);
    }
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
        // Hold the coast road on a low-gradient shelf. Even on a high
        // headland both the slope and its rate of change start at zero.
        const double u=Limit((outside-21.)/foot,0.,1.);
        const double blend=u*u*u*(10.+u*(6.*u-15.));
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
    // Continue the stream through the coastal shelf. The last surveyed
    // reach is already tidal, so both surfaces meet at exactly SeaLevel.
    // Widen into a gently meandering inlet, then blend into open water.
    constexpr auto tail=River[std::size(River)-1];
    const auto delta=p-MapPosition(tail.x,tail.y);
    if(delta.y> -56. && delta.y<449. && std::abs(delta.x)<210.)
    {
        const double spread=Smooth(delta.y/226.);
        const double axis=delta.y*.087+14.*std::sin(delta.y*.021);
        const double width=9.+21.*spread+8.7*Relief::Noise(p*(1./62.));
        const double rim=std::max(0.,std::abs(delta.x-axis)-width);
        const double bed=SeaLevel-14.+.61*(std::hypot(rim,17.)-17.);
        const double flow=Smooth((delta.y+56.)/82.)*Smooth((449.-delta.y)/97.)*
                          Smooth((210.-std::abs(delta.x))/54.);
        z+=std::min(0.,bed-z)*flow;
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
    std::vector<unsigned char> runoff,erosion;

    static int Index(int x,int y)
    {
        if(x<left || y<top || x>=left+width || y>=top+height) return -1;
        return (y-top)*width+x-left;
    }

    // Work below the scale of a valley, after broad erosion. On a point
    // bar the low gravel becomes gently inclined. The opposite cut bank
    // stays steeper. Vary the width within each reach to avoid parallel
    // banks. Keep the thalweg, outer rim and graded roads intact.
    void Banks(const std::vector<float>& freedom)
    {
        for(int j=1;j<height-1;++j) for(int i=1;i<width-1;++i)
        {
            const int ix=i+j*width;
            if(freedom[ix]<=0.) continue;
            const Point p{(left+i)*Grid,(top+j)*Grid};
            if(!NearChannel(p)) continue;
            const double r=RiverDistance(p);
            if(r<=16. || r>=133.) continue;
            const double level=RiverLevel(p);
            const double d=bed[ix]-level;
            if(d<=-14. || d>=24. || level<=SeaLevel+.2) continue;
            const double bend=Noise(p*(1./145.)+Point{11.1,31.2});
            const double bar=Smooth(.5+.97*bend+.41*Noise(p*(1./63.)));
            const double riffle=Noise(p*(1./67.)+Point{13.2,5.4})+.47*Noise(p*(1./31.));
            const double crest=6.8*bend+5.9*riffle;
            const double delta=crest-(d+.27*crest)*(.29+.54*bar);
            const double mask=Smooth((r-16.)/24.)*Smooth((133.-r)/46.)*Smooth((level-SeaLevel-.2)/19.);
            const double feather=Smooth((24.-d)/17.)*Smooth((14.+d)/11.);
            bed[ix]+=delta*feather*mask*freedom[ix];
        }
    }

    // Round the ridgelines and the transitions into the tidal shelf after
    // drainage has cut the valleys. Limit uphill movement under roads,
    // keep the graded city platform and the bed of the open sea fixed.
    void Soften(const std::vector<float>& freedom)
    {
        auto tmp=bed;
        for(int pass=0;pass<12;++pass)
        {
            if(pass==5) Banks(freedom);
            for(int j=1;j<height-1;++j)
            for(int i=1+j*width;i<(j+1)*width-1;++i)
            {
                const double f=freedom[i];
                const double z=bed[i];
                if(f<=0. && z<=SeaLevel-19.99) continue;
                const double h=(bed[i-width-1]+bed[i-width+1]+bed[i+width-1]+bed[i+width+1]+
                    2.*(bed[i-width]+bed[i-1]+bed[i+1]+bed[i+width]))/12.;
                const double amount=.412+.31*Smooth(std::abs(h-z)/1.72);
                // Outside the free terrain only downward erosion is
                // allowed, so the road is never buried by a neighbour.
                const double cut=Limit((h-z)*.43,-2.97,0.);
                double edit=(h-z)*amount*f+cut*(1.-f);
                if(pass>=5)
                {
                    // After the broad pass, spend the remaining erosion
                    // mostly on abrupt changes in grade. A straight,
                    // steep face keeps its incline. A flat terrace gets
                    // a rounded transition at its lip and foot.
                    double bend=0.;
                    for(int k:{1,width,width+1,width-1})
                        bend=std::max(bend,std::abs(2.*z-bed[i-k]-bed[i+k])*(k==width || k==1 ? 1. : .7071));
                    edit*=.087+.913*Smooth((bend-1.)/7.);
                }
                tmp[i]=z+edit;
            }
            tmp.swap(bed);
        }
    }

    void Weather(const std::vector<float>& erode)
    {
        constexpr int n=width*height;
        std::vector<int> order;
        order.reserve(n/3);
        runoff.assign(n,0);
        erosion.resize(n);
        for(int i=0;i<n;++i) erosion[i]=static_cast<unsigned char>(erode[i]*255.f+.5f);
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
        struct Survey { double height=0,amplitude=0,margin=0; };
        constexpr int firstX=-321,firstY=-321,pitch=643,rows=451;
        std::vector<Survey> coarse(pitch*rows);
        auto at=[&](int i,int j)->Survey& { return coarse[(j-firstY)*pitch+i-firstX]; };
        for(int j=firstY;j<firstY+rows;++j) for(int i=firstX;i<firstX+pitch;++i)
        {
            auto& v=at(i,j);
            v.height=TerrainVertex({i*2*Grid,j*2*Grid},&v.amplitude,&v.margin);
        }
        std::vector<float> erode,freedom;
        freedom.reserve(w*h);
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
            const double room=(p.margin+q.margin+r.margin+s.margin)*.25;
            const double district=TownPlan::BridgeQuarter ? Smooth(((Point{i*Grid,j*Grid}-CityHub).length()-515.)/112.) : 1.;
            freedom.push_back(float(Smooth((room-9.)/29.)*district*Smooth((z-SeaLevel+20.)/4.)));
            land.bed.push_back(z);
            erode.push_back(float(Smooth((amount-.32)/4.53)*Smooth((z-SeaLevel-15.)/41.)));
        }
        land.Weather(erode);
        land.Soften(freedom);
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

// Steep eroded areas need extra relief, while the graded road bed, lake
// bottom and low fields keep the cheaper survey triangles. Resolution
// and heights are shared by placement, tests and the rendered surface.
namespace Relief
{
struct FineSquare
{
    Pattern shape;
    float z[25]{};
};

class DetailSurvey
{
    std::vector<int> indices;
    std::vector<FineSquare> patches;

public:
    static constexpr double Step=Grid*.25;
    static constexpr int width=Catchment::width;
    const FineSquare* Find(int i,int j) const
    {
        const int slot=Catchment::Index(i,j);
        const int id=slot<0 ? -1 : indices[slot];
        return id<0 ? nullptr : &patches[id];
    }
    DetailSurvey()
    {
        const auto& surface=SurveyedTerrain();
        const auto& z=surface.bed;
        const auto& weather=surface.erosion;
        const auto size=surface.bed.size();
        indices.assign(size,-1);
        std::vector<unsigned char> levels(size,0);
        int active=0;
        for(int y=2;y<Catchment::height-3;++y) for(int x=2;x<width-3;++x)
        {
            const int i=y*width+x;
            const double a=z[i],b=z[i+width],c=z[i+width+1],d=z[i+1];
            if(std::max({a,b,c,d})<=SeaLevel-1.) continue;
            auto sq=[](double k){return k*k;};
            const double steep=std::max(sq(a-b)+sq(c-b),sq(a-d)+sq(c-d));
            double bend=std::abs(a+c-b-d);
            for(int k:{i,i+width,i+width+1,i+1})
                for(int dir:{1,width})
                    bend=std::max(bend,std::abs(2.*z[k]-z[k-dir]-z[k+dir]));
            const Point centre{(Catchment::left+x+.5)*Grid,(Catchment::top+y+.5)*Grid};
            // Only retain fine shoreline geometry where a triangle can
            // actually meet the water or the wet gravel immediately above it.
            const bool stream=NearChannel(centre) && RiverDistance(centre)<135. &&
                std::abs((a+b+c+d)*.25-RiverLevel(centre)-.85)<5.25+.52*std::sqrt(steep);
            const double low=std::min({a,b,c,d}),high=std::max({a,b,c,d});
            const bool shore=stream || low<SeaLevel+11.;
            const double water=stream ? RiverLevel(centre) :
                (std::abs(LakeDistance(centre)-LakeRadius)<162. ? LakeLevel : SeaLevel);
            // Interpolate the bank even where an almost planar square
            // would normally stay coarse. A narrow transition row keeps
            // every fine/coarse join shared along its complete edge.
            const double gap=std::max(low-water,water-high);
            if(gap>4.1 && steep<sq(Grid*.651) && bend<Grid*.138 && !(shore && bend>.76)) continue;
            levels[i]=gap<.71 || (steep>sq(Grid*1.98) && bend>2.07) || bend>Grid*.28 || (shore && bend>1.97) ? 2 : 1;
            ++active;
        }
        constexpr int neighbours[]={-1,width,1,-width};
        // A coarse cell cannot face four steps on one edge. Give each
        // transition a one-cell band and leave all protected cells alone.
        for(int i=2*width;i<int(size)-2*width;++i)
            if(levels[i]==2) for(int side:neighbours)
                if(!levels[i+side]) levels[i]=1;
        patches.reserve(active);

        for(int j=2;j<Catchment::height-3;++j) for(int i=2;i<width-3;++i)
        {
            const int ix=j*width+i;
            const int level=levels[ix];
            if(!level) continue;
            indices[ix]=int(patches.size());
            auto& patch=patches.emplace_back();
            patch.shape.level=level;
            for(int k=0;k<4;++k)
                if(levels[ix+neighbours[k]]>=level) patch.shape.split|=1<<k;
            const int gx=Catchment::left+i,gy=Catchment::top+j;
            // Evaluate a shared edge from the same two rows on either
            // side of it. A patch cannot displace the corner of another.
            auto sample=[&](int key) {
                const int a=key%5,b=key/5;
                const double u=a*.25,v=b*.25;
                auto interp=[&](const auto& h) {
                    return (1.-v)*((1.-u)*h[ix]+u*h[ix+1])+
                              v*((1.-u)*h[ix+width]+u*h[ix+width+1]);
                };
                auto row=[&](int q) {
                    return Section(z[q-1],z[q],z[q+1],z[q+2],u);
                };
                const double raw=interp(z);
                const double mask=interp(weather)/255.;
                const double fit=Section(row(ix-width),row(ix),row(ix+width),row(ix+2*width),v);
                const Point p{(gx*4+a)*Step,(gy*4+b)*Step};
                const double cut=Noise(p*(1./18.34)+Point{4.421,-5.94});
                const double fissure=Noise({p.x*.1048+p.y*.0271+cut*.329,p.y*.1146-p.x*.0291});
                const double shale=std::sin(raw*.876+p.y*.097+p.x*.122+1.93*fissure);
                const double crag=.52*cut+.87*(.361-std::abs(fissure))+
                      .231*shale+.253*Seed(gx*4+a,gy*4+b);
                double gravel=0.;
                // Subtract the corner interpolation of the noise field,
                // keeping every original survey peg and shared edge exact.
                const bool tidal=std::abs(fit-SeaLevel)<3.8;
                const bool lake=!tidal && std::abs(fit-LakeLevel)<3.8 && std::abs(LakeDistance(p)-LakeRadius)<155.;
                const bool channel=!tidal && !lake && NearChannel(p) && RiverDistance(p)<136.;
                const double gapToWater=tidal ? fit-SeaLevel : lake ? fit-LakeLevel :
                    channel ? fit-RiverLevel(p) : 10.;
                if(std::abs(gapToWater)<3.8)
                {
                    auto ripple=[](Point at) {
                        return Noise(at*(1./10.7)+Point{51.47,32.12})+
                          .45*Noise(at*(1./5.7)+Point{-17.4,23.41});
                    };
                    auto value=[&](int dx,int dy){return ripple({(gx+dx)*Grid,(gy+dy)*Grid});};
                    const double base=(1.-v)*((1.-u)*value(0,0)+u*value(1,0))+
                          v*((1.-u)*value(0,1)+u*value(1,1));
                    gravel=(ripple(p)-base)*(tidal ? .42 : .274)*Smooth(1.-std::abs(gapToWater)/3.8);
                }
                return fit+.85*mask*crag*(.226+mask*.243)+gravel;
            };
            unsigned used=0;
            patch.shape.Each([&](Face face){
                for(int key:{face.a,face.b,face.c})
                {
                    if(used&(1u<<key)) continue;
                    used|=1u<<key;
                    patch.z[key]=float(sample(key));
                }
            });
        }
    }
};
inline const DetailSurvey& Detail()
{
    static const DetailSurvey data;
    return data;
}

struct Cell
{
    int x,y;
    const FineSquare* square;
    Cell(int i,int j):x(i),y(j),square(Detail().Find(i,j)) {}
    Pattern Shape() const { return square ? square->shape : Pattern{}; }
    Point Origin() const { return {x*Grid,y*Grid}; }
    Point Position(int k) const { return Origin()+Offset(k)*DetailSurvey::Step; }
    double Height(int k) const
    {
        // Keep the original centimetre-accurate data at all survey pegs.
        if(k==0 || k==4 || k==20 || k==24) return TerrainSample(x+k%5/4,y+k/20);
        return square->z[k];
    }
    double Drainage(int key) const
    {
        const Point f=Offset(key)*.25;
        return (1.-f.y)*((1.-f.x)*Runoff(x,y)+f.x*Runoff(x+1,y))+
                f.y*((1.-f.x)*Runoff(x,y+1)+f.x*Runoff(x+1,y+1));
    }
    GroundPatch Surface(Face triangle,Point q) const
    {
        const auto a=Position(triangle.a);
        const auto b=Position(triangle.b)-a,c=Position(triangle.c)-a;
        const auto z=Height(triangle.a),u=Height(triangle.b)-z,v=Height(triangle.c)-z;
        const double inv=1./(b.x*c.y-b.y*c.x);
        const Point plane{(u*c.y-v*b.y)*inv,(v*b.x-u*c.x)*inv};
        return {z+(q-a).dot(plane),plane};
    }
    GroundPatch Sample(Point p) const
    {
        auto q=(p-Origin())*(1./DetailSurvey::Step);
        return Surface(Shape().Locate(q),p);
    }
};
}

// Intersect the actual triangle under each planting. A sloped bank must
// carry its rocks and ground cover at the same angle as the rendered soil.
inline GroundPatch SampleGround(Point p)
{
    const int i=int(std::floor(p.x/Grid)),j=int(std::floor(p.y/Grid));
    const Relief::Cell cell(i,j);
    if(cell.square) return cell.Sample(p);
    const Point t=p-Point{i*Grid,j*Grid};
    const double z0=TerrainSample(i,j),z1=TerrainSample(i+1,j+1);
    const bool first=t.x>t.y;
    const double z=first ? TerrainSample(i+1,j) : TerrainSample(i,j+1);
    const Point plane=(first ? Point{z-z0,z1-z} : Point{z1-z,z-z0})*(1/Grid);
    return {z0+t.dot(plane),plane};
}

inline double Ground(Point p) { return SampleGround(p).height; }

// Terrain, tall plants and roots share these continuous, metre-scale
// transition bands. A whole card of earth must never change material
// simply because one coordinate falls on the far side of a district.
namespace Ecology
{
inline double Band(double signedDistance,double halfWidth)
{
    return Smooth(.5+signedDistance*(.5/halfWidth));
}

struct Climate
{
    double grain,peaks,arid,dunes,timber,crops,garden;
    explicit Climate(Point p)
    {
        const auto [x,y]=Plan(p);
        grain=Relief::Noise(p*(1./143.))+.507*Relief::Noise(p*(1./52.)+Point{13.,84.});
        peaks=Band(502.+24.*std::cos(y/60.)+6.*grain-x,12.)*
              Band(482.+18.*std::sin(x/65.)-y+3.5*grain,15.);
        arid=Band(416.-31.*std::cos(x/94.)-y+4.2*grain,16.5)*Band(x-488.-5.*grain,13.);
        dunes=Band(x-970.-30.*std::sin(y/35.)+5.7*grain,23.);
        timber=Band(668.+22.*grain-x,25.);
        crops=Band(x-981.-32.*std::cos(y/38.)+2.7*grain,16.)*Band(789.+9.*grain-y,12.);
        garden=TownPlan::BridgeQuarter ? Band(456.-(p-CityHub).length()+31.*grain,79.) : 0.;
    }
};

struct Pigment
{
    double r,g,b;
    Pigment(double red,double green,double blue) : r(red),g(green),b(blue) {}
    Pigment(unsigned rgb) : r(rgb>>16),g((rgb>>8)&255),b(rgb&255) {}
    Pigment Mix(Pigment tone,double amount) const
    {
        return {r+(tone.r-r)*amount,g+(tone.g-g)*amount,b+(tone.b-b)*amount};
    }
    unsigned RGB() const
    {
        return unsigned(r+.5)*65536u+unsigned(g+.5)*256u+unsigned(b+.5);
    }
};

inline Point Furrows(Point map) { return {map.x+map.y*.06,map.y-map.x*.03}; }
inline int Field(int x,int y) { return ((x*7+y*3)%5+5)%5; }
inline Pigment Pasture(Point map)
{
    // Blend around the four corners too. A shelter belt at the field
    // line still reads as such, without a straight painted stripe.
    constexpr unsigned colors[]={0x859344,0xb4994d,0x758344,0xc0a556,0x929944};
    const auto f=Furrows(map);
    const int cx=int(std::floor(f.x/43.+.5)),cy=int(std::floor(f.y/26.+.5));
    const double u=Band(f.x-cx*43.,1.45),v=Band(f.y-cy*26.,1.62);
    auto row=[&](int j) {
        return Pigment(colors[Field(cx-1,j)]).Mix(colors[Field(cx,j)],u);
    };
    return row(cy-1).Mix(row(cy),v);
}

inline Pigment Land(Point p,double z,double slope)
{
    if(z<SeaLevel-3.) return 0xbfa57b;
    const auto [x,y]=Plan(p);
    const auto c=Climate(p);
    const double swirl=std::sin(x/12.+y/5.+.9*std::cos(x/18.))+
        std::sin(y/16.-x/8.+std::sin(y/6.))+.52*std::sin(x/4.7+y/3.6);
    const double n=swirl*.518+c.grain*.71;
    const double fleck=Band(n-.18,1.13);
    auto green=Pigment(0x445937).Mix(0x2e4939,c.timber).Mix(0x576c40,.793*fleck);
    if(c.crops>0.) green=green.Mix(Pasture({x,y}),c.crops*(1.-Band(slope-.54,.216)));
    if(c.arid>0.)
    {
        const auto ochre=Pigment(0x974931).Mix(0xb96643,Band(n,1.08));
        const auto sand=Pigment(0xd6a364).Mix(0xdfb67b,fleck);
        const auto park=Pigment(0x637943).Mix(0x7a884e,fleck);
        const auto ash=ochre.Mix(sand,c.dunes).Mix(0x9b915e,4.*c.garden*(1.-c.garden));
        green=green.Mix(ash.Mix(park,c.garden),c.arid);
    }
    if(c.peaks>0.)
    {
        const auto fir=Pigment(0x3d5747).Mix(0x51674e,fleck);
        const auto slate=Pigment(0x596467).Mix(0x676c6c,fleck);
        const double treeLine=Band(z-899.-n*65.,94.);
        const double bare=Band(slope-.572-.038*n,.154);
        const double snow=Band(z-1157.-n*53.,126.)*(1.-Band(slope-.593,.209));
        green=green.Mix(fir.Mix(slate,treeLine+bare*(1.-treeLine)).Mix(0xb6c3ce,snow),c.peaks);
    }
    const auto stone=Pigment(0x596268).Mix(0x8e4835,c.arid*(1.-c.dunes)*(1.-c.peaks));
    auto soil=green.Mix(stone,Band(slope-.782+.038*n,.151));
    if(z<LakeLevel+43.)
    {
        const double d=LakeDistance(p)-LakeRadius;
        const double willow=Band(205.+38.*n-d,67.)*Band(LakeLevel+21.-z,19.);
        const double shingle=Band(110.-d,28.)*Band(LakeLevel+6.5+1.21*n-z,7.);
        soil=soil.Mix(0x536748,willow).Mix(0x988f7d,shingle);
    }
    // Give a river its own changing ribbon of wet shingle and riparian
    // green. Altitude alone cannot distinguish it from a high alpine lake.
    if(NearChannel(p))
    {
        const double width=Band(135.-RiverDistance(p),26.);
        if(width>0.)
        {
            const double bank=z-RiverLevel(p);
            const double shade=width*Band(13.5-bank+3.24*n,9.)*(1.-Band(slope-.77,.24));
            const auto gravel=Pigment(0x615f51).Mix(0xafa087,Band(bank-.36,3.7));
            soil=soil.Mix(0x354e3b,shade*.78).Mix(gravel,shade*Band(4.1-bank+1.36*n,4.));
        }
    }
    // Wet gravel gives way to dry beach grass several metres above surf.
    const double tide=Band(SeaLevel+4.7+n-z,5.);
    return soil.Mix(0xbfa57b,tide);
}
}

inline unsigned TerrainColor(Point p,double z,double slope)
{
    return Ecology::Land(p,z,slope).RGB();
}
}
