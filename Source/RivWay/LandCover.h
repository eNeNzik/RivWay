#pragma once
#include "IslandPlants.h"
#include "Pavement.h"

namespace RivWay::Understory
{
// Every surface carries planted meshes on High and Ultra. A fixed set of
// knots encodes the exact triangles under one parcel. The GPU places each
// individual root on its triangle before adding bending or wind. No
// camera-relative random spawning, ray casts or per-frame scatter.
enum class Type
{
    Meadow,Forest,Alpine,Snow,Scree,Reeds,Strand,Orchard,Barley,
    Badlands,Sand,Common,Verge,Gravel,Roadcut,Saltgrass,Count
};
constexpr const char* Names[]={
    "Meadow","Forest","Alpine","Snow","Scree","Reeds","Strand","Orchard","Barley",
    "Badlands","Sand","Common","Verge","Gravel","Roadcut","Saltgrass"
};
static_assert(std::size(Names)==size_t(Type::Count));

struct Peg
{
    Point p;
    double z;
    // The sign gives the diagonal of the square starting here. Magnitude
    // encodes planting clearance, including the edge of a town pavement.
    double weight;
};

struct Plot
{
    static constexpr int Capacity=(BankStrip::Maximum+1)*(BankStrip::Steps+1);
    static_assert(Capacity>=25 && Capacity>=OuterSlope::Rows*2);
    int nx,ny;
    Type type;
    Peg v[Capacity];
    int Size() const { return (nx+1)*(ny+1); }
    int Id(int x,int y) const { return x+y*(nx+1); }
    // The mirror of the vertex shader, used for footprint and seam tests.
    Peg Root(double u,double w) const
    {
        const int i=std::clamp(int(u*nx),0,nx-1),j=std::clamp(int(w*ny),0,ny-1);
        const double x=Limit(u*nx-i,0.,1.),y=Limit(w*ny-j,0.,1.);
        const auto& a=v[Id(i,j)];
        const auto& b=v[Id(i+1,j)];
        const auto& c=v[Id(i,j+1)];
        const auto& d=v[Id(i+1,j+1)];
        const double t=a.weight>0 ? std::min(x,y) : std::max(0.,x+y-1.);
        auto f=[&](auto A,auto B,auto C,auto D){
            return A*(1.-x-y+t)+B*(x-t)+C*(y-t)+D*t;
        };
        return {f(a.p,b.p,c.p,d.p),f(a.z,b.z,c.z,d.z),
                f(std::abs(a.weight),std::abs(b.weight),std::abs(c.weight),std::abs(d.weight))};
    }
};

inline Type Biome(Point p,double z,double grade,double river,double lake)
{
    using enum Type;
    const auto [x,y]=Plan(p);
    const double n=Relief::Noise(p*(1./82.));
    if(z<SeaLevel+7.+n*4.) return Strand;
    if((lake<175. && z<LakeLevel+16.) || river<136.)
        return grade<1.12 ? Reeds : Scree;
    if((TownPlan::BridgeQuarter && (p-CityHub).length()<591.) || (x>699 && x<859 && y>664 && y<726))
        return Common;
    const Ecology::Climate weather(p);
    // Use the same windward slopes, breaks in the rain shadow and
    // field layout as the land shader. At a boundary, locally mix
    // families instead of switching a whole row at once.
    const double phase=.476+.342*Relief::Noise(p*(1./37.)+Point{63.1,-92.1})+.13*n;
    const bool highland=weather.peaks>phase;
    if(highland && z>1141+61*n && grade<1.46) return Snow;
    if(!highland && weather.arid>phase && weather.garden<1.-phase)
        return weather.dunes>1.-phase && grade<.81 ? Sand : Badlands;
    if(grade>1.224+.236*n) return Scree;
    if(highland) return z>913+65*n || grade>.473 ? Alpine : Forest;
    if(grade<.58 && weather.crops>phase)
    {
        const auto grid=Ecology::Furrows({x,y});
        const int field=Ecology::Field(int(std::floor(grid.x/43.)),int(std::floor(grid.y/26.)));
        return field==1 || field==3 ? Barley : Orchard;
    }
    return weather.timber>phase || grade>.63 ? Forest : Meadow;
}

inline bool Garden(Point p,double margin)
{
    return Wayside::Occupied(p,margin) || WithinSite(p,margin) || TownPlan::Settlements().Occupied(p,margin) ||
        ((p-CityHub).length()<690. && Civic::District().Occupied(p,margin));
}

// Chip away civic paving at the survey level. Buildings, service bays and
// sidewalks have exact per-root footprints in the soil atlas.
inline bool Paved(Point p,double margin)
{
    return (p-CityHub).length()<690. && Civic::District().Occupied(p,margin);
}

inline double Room(Point p,double z,bool wet,bool lake,bool built)
{
    if(built && Paved(p,1.42)) return .035;
    double height=SeaLevel;
    if(lake && LakeDistance(p)<LakeRadius+120.) height=LakeLevel;
    if(wet && RiverDistance(p)<162.) height=RiverLevel(p);
    return .035+.965*Smooth((z-height+.14)/.45);
}

template<class Emit> void Hills(Emit&& emit,int startRow=-640,int endRow=256)
{
    using namespace Relief;
    for(int j=startRow;j<endRow;++j)
    for(int i=-640;i<640;++i)
    {
        const Cell cell(i,j);
        const auto shape=cell.Shape();
        // Keep isolated ledges and headlands even when only a corner of
        // the cell makes it above water.
        if(!shape.level && std::max({cell.Height(0),cell.Height(4),cell.Height(20),cell.Height(24)})<SeaLevel-.14)
            continue;
        const Point centre=cell.Position(12);
        const double river=RiverDistance(centre),lake=LakeDistance(centre)-LakeRadius;
        const auto mid=cell.Sample(centre);
        const bool built=Paved(centre,12.3);
        const bool wet=river<176.,reservoir=lake<136.;
        const int dim=(built || wet || reservoir || mid.height<SeaLevel+7.) ? 4 : 1<<shape.level;
        Plot sheet;
        sheet.nx=sheet.ny=dim;
        bool active=false;
        for(int y=0;y<=dim;++y) for(int x=0;x<=dim;++x)
        {
            const auto p=cell.Position((x+y*5)*(4/dim));
            const double z=cell.Sample(p).height;
            const double weight=Room(p,z,wet,reservoir,built);
            active|=weight>.036;
            // A fan always joins opposite corners to its centre. On a
            // straight survey square extra samples inherit its diagonal.
            const int stride=dim>>shape.level;
            const bool invert=shape.level && ((x/stride+y/stride)&1);
            sheet.v[sheet.Id(x,y)]={p,z,invert ? -weight : weight};
        }
        if(!active) continue;
        sheet.type=Biome(centre,mid.height,mid.grade.length(),river,lake);
        emit(sheet);
    }
}

inline double BankRoom(const Segment& s,Point p,double z,bool close)
{
    if(close)
    {
        if(Paved(p,.88)) return .035;
        const auto road=Nearest(p);
        if(road.segment->route!=s.route && road.distance<road.halfWidth+1.27) return .035;
    }
    return Room(p,z,true,true,false);
}

template<class Emit> void Shoulders(Emit&& emit)
{
    for(const auto& s:Roads()) for(int side:{-1,1})
    {
        if(HasBridgeDeck(s) || s.tunnel()) continue;
        const auto& form=EdgeOf(s,side);
        const auto mid=(s.a+s.b)*.5;
        const auto [x,y]=Plan(mid);
        const bool coast=s.route==0 && side>0;
        const bool dry=x>515 && y<416.-31.*std::cos(x/94.);
        const bool close=Garden(mid,56.) || Nearest(mid,s.route).distance<63.;
        auto sow=[&](Plot& plot)
        {
            for(int k=0;k<plot.Size();++k) if(plot.v[k].weight>.036)
            {
                emit(plot);
                return;
            }
        };
        if(form.Run(.5)>4.7 && std::min(form.start,form.end)>2.6)
        {
            // Use the same diagonal as the two drivable triangles. A
            // square subdivision permits irregular patches on their inner
            // edges without changing the support plane of a single root.
            Plot plane;
            plane.nx=plane.ny=1;
            for(int end=0;end<2;++end)
            {
                const auto a=Pavement::Node(BayEdge(s,side,end!=0),s.main());
                const auto b=Pavement::Node(MarginEdge(s,side,end!=0),s.main(),form.Bed(end,0.));
                plane.v[plane.Id(end,0)]={a.p,a.z,1.};
                plane.v[plane.Id(end,1)]={b.p,b.z,1.};
            }
            Plot apron;
            constexpr int cells=6;
            apron.nx=apron.ny=cells;
            const Ecology::Climate weather(mid);
            const bool sparse=weather.arid>.52;
            apron.type=form.Run(.5)>9. ? (sparse ? Type::Sand : Type::Meadow) :
                                         (sparse ? Type::Gravel : Type::Verge);
            for(int xk=0;xk<=cells;++xk)
            {
                const double t=double(xk)/cells;
                const auto rim=plane.Root(t,0.);
                for(int yk=0;yk<=cells;++yk)
                {
                    auto q=plane.Root(t,double(yk)/cells);
                    const double distance=(q.p-rim.p).length();
                    const double patch=Relief::Noise(q.p*(1./3.2)+Point{4.3,51.2});
                    const double coarse=Relief::Noise(q.p*(1./11.8));
                    const double depth=Smooth((distance-.61)/1.56);
                    const double opening=Smooth((distance-1.4)/6.);
                    const double growth=Limit(.556+.23*opening+.376*patch+.167*coarse,.27,1.);
                    const double room=yk ? BankRoom(s,q.p,q.z,close) : .035;
                    q.weight=.035+(room-.035)*growth*depth;
                    apron.v[apron.Id(xk,yk)]=q;
                }
            }
            sow(apron);
        }
        if(form.kind!=Margin::Kind::Walk && !ServiceAt(s) && !DrivewayAt(s))
        {
            const BankStrip strip(s,side);
            Plot plot;
            plot.nx=strip.count;
            plot.ny=form.Raised() ? BankStrip::Steps : 1;
            plot.type=dry ? Type::Gravel : coast ? Type::Saltgrass :
                form.kind==Margin::Kind::Cliff ? Type::Roadcut : Type::Verge;
            for(int i=0;i<=plot.nx;++i)
            {
                const auto& section=strip.Shape(i);
                for(int j=0;j<=plot.ny;++j)
                {
                    const auto& a=section.row[j*BankStrip::Steps/plot.ny];
                    plot.v[plot.Id(i,j)]={a.p,a.z,BankRoom(s,a.p,a.z,close)};
                }
            }
            sow(plot);
        }
        const OuterSlope fill(s,side);
        Plot plot;
        plot.nx=1;
        plot.ny=OuterSlope::Rows-1;
        plot.type=dry ? Type::Badlands : coast ? Type::Strand :
            form.kind==Margin::Kind::Cliff ? Type::Alpine : Type::Meadow;
        for(int row=0;row<OuterSlope::Rows;++row)
        {
            for(int i=0;i<=1;++i)
            {
                const auto& a=(i ? fill.right : fill.left).v[row];
                plot.v[plot.Id(i,row)]={a.p,a.z,BankRoom(s,a.p,a.z,close)};
            }
        }
        sow(plot);
    }
}
}
