#pragma once
#include "Pavement.h"
#include "SceneryKit.h"

namespace RivWay::Breeze
{
// Direction used by the vegetation material in Tools/scenery/surfaces.py.
constexpr Point Prevailing{.95106,.30902};
inline Point Wind(Point p,double seconds)
{
    const double g=seconds*1.87+.034*p.x+.017*p.y;
    const double a=seconds*.592+.009*p.y;
    return Prevailing*(2.22+.46*std::sin(g)+.77*std::cos(a))+
           Prevailing.normal()*(.51*std::cos(.53*g)+.34*std::sin(a));
}

// Project three radius vectors of a dust volume into the plane facing
// the observer. The symmetric square root of A*A' maps a unit disk onto
// its silhouette without swapping the UV axes as the wind turns end-on.
struct DustFootprint
{
    Point u,v;
    DustFootprint(Point along,Point across,Point rise)
    {
        const double xx=along.x*along.x+across.x*across.x+rise.x*rise.x;
        const double yy=along.y*along.y+across.y*across.y+rise.y*rise.y;
        const double xy=along.x*along.y+across.x*across.y+rise.x*rise.y;
        const double area=std::sqrt(std::max(0.,xx*yy-xy*xy));
        const double divisor=std::sqrt(std::max(1.e-12,xx+yy+2.*area));
        u={(xx+area)/divisor,xy/divisor};
        v={xy/divisor,(yy+area)/divisor};
    }
};

enum class Shed : unsigned char { None, Broad, Maple, Needle, Wing, Petal, Husk, Float };
inline Shed Litter(Prefab plant,double choice)
{
    if(plant>=Prefab::Fir && plant<=Prefab::Cypress)
        return choice<.79 ? Shed::Needle : Shed::Wing;
    if(plant==Prefab::Maple) return choice<.22 ? Shed::Wing : Shed::Maple;
    if(plant>=Prefab::Oak && plant<=Prefab::Alder)
        return plant==Prefab::Birch && choice<.18 ? Shed::Float : Shed::Broad;
    if(plant>=Prefab::Poppy && plant<=Prefab::Fireweed)
        return choice<.83 ? Shed::Petal : Shed::Float;
    if(plant==Prefab::GoldOats || plant==Prefab::RyeTuft || plant==Prefab::Fallow ||
       plant==Prefab::DuneGrass || plant==Prefab::Steppe || plant==Prefab::Reed)
        return choice<.78 ? Shed::Husk : Shed::Float;
    if(plant==Prefab::Spirea || plant==Prefab::RockRose) return Shed::Petal;
    if(plant==Prefab::Hazel || plant==Prefab::Hawthorn || plant==Prefab::Bramble) return Shed::Broad;
    return Shed::None;
}

struct Fall
{
    double length,aspect,sink,tumble,wobble;
};
constexpr Fall Motion(Shed kind)
{
    // Length and terminal speeds are in metres and m/s. Thin samaras
    // autorotate faster than broad leaves. Floss rides a thermal.
    switch(kind)
    {
        case Shed::Broad:  return {.122,.57,1.36,4.7,1.24};
        case Shed::Maple:  return {.147,.99,1.08,3.8,1.38};
        case Shed::Needle: return {.104,.12,1.65,6.3,.59};
        case Shed::Wing:   return {.075,.41,1.01,19.1,.72};
        case Shed::Petal:  return {.047,.72,.61,6.9,1.07};
        case Shed::Husk:   return {.069,.19,.84,11.1,.69};
        case Shed::Float:  return {.033,.82,.167,3.19,.63};
        default: return {};
    }
}

// TumbleContact is the support function exported from level zero. The
// root and the opposite side are asymmetric by more than ten centimetres.
inline double Radius(double angle)
{
    static constexpr unsigned short mm[]={
#include "TumbleContact.inl"
    };
    static_assert(sizeof(mm)/sizeof(mm[0])==128);
    const double turns=angle/(2.*Pi);
    const double u=(turns-std::floor(turns))*128.;
    const int i=int(u)&127;
    return (mm[i]+(mm[(i+1)&127]-mm[i])*(u-std::floor(u)))*.001;
}

struct Crossing
{
    Point centre{},direction{};
    double start=0,finish=0;
    bool main=false;

    bool PlanAt(Point candidate)
    {
        const auto road=Nearest(candidate);
        if(!road.segment || road.distance>39. || road.segment->tunnel() ||
            HasBridgeDeck(*road.segment) || Ecology::Climate(road.centre).arid<.61) return false;
        const auto& s=*road.segment;
        if(ServiceAt(s) || DrivewayAt(s)) return false;
        const int sign=Prevailing.dot(road.dir.normal())<0 ? -1 : 1;
        const double part=Limit((road.centre-s.a).dot(s.dir)/s.length,0.,1.);
        const double up=EdgeOf(s,-sign).Run(part),down=EdgeOf(s,sign).Run(part);
        if(std::min(up,down)<3.4) return false;
        const Point dir=road.dir.normal()*sign+road.dir*(Prevailing.dot(road.dir)*.28);
        centre=road.centre;
        main=road.main();
        direction=dir*(1./dir.length());
        start=-(road.halfWidth+std::min(up-1.14,9.3));
        finish=road.halfWidth+std::min(down-1.14,9.3);
        // Do not cross another road, a forecourt, a guardrail or a ramp.
        for(double station=start;station<finish+1.;station+=1.)
        {
            const auto at=centre+direction*std::min(finish,station);
            const auto contact=Pavement::Mesh().Find(at,main);
            if(!contact || contact.surface->grade.length()>.49 ||
                (contact.surface->kind!=Pavement::Kind::Road && contact.surface->kind!=Pavement::Kind::Gravel))
                return false;
            const auto lane=DrivingRoad(at,main);
            if(!lane.segment || lane.segment->route!=s.route || lane.segment->tunnel()) return false;
            if(lane.distance+1.09<lane.halfWidth) continue;
            const int side=(at-lane.centre).dot(lane.dir.normal())>=0 ? 1 : -1;
            const double t=Limit((lane.centre-lane.segment->a).dot(lane.dir)/lane.segment->length,0.,1.);
            if(lane.distance+.68>lane.halfWidth+EdgeOf(*lane.segment,side).Run(t)) return false;
        }
        return true;
    }
};

struct Roller
{
    Crossing route{};
    double position=0,angle=0,speed=0,scale=1,hop=0,lift=0,breeze=0;
    bool rolling=false;

    Point Anchor() const { return route.centre+route.direction*position; }
    double Reach() const { return std::max(.12,scale*Radius(angle)-.009); }
    void Begin(const Crossing& way,double size,double pace,double spin)
    {
        route=way;
        position=way.start;
        angle=spin;
        speed=breeze=pace;
        scale=size;
        rolling=true;
        hop=lift=0;
    }
    void Tick(double dt,double now,double strength)
    {
        if(!rolling || dt<=0 || strength<=0) return;
        // Small physics steps integrate a light, gust-driven rolling body.
        // The wind pushes over the crossfall. Loose grit damps the rebound.
        const int n=std::max(1,int(std::ceil(dt*120.-1e-6)));
        const double h=dt/n;
        for(int i=0;i<n;++i)
        {
            const auto bed=Pavement::Mesh().Find(Anchor(),route.main);
            if(!bed) { rolling=false; break; }
            const bool loose=bed.surface->kind==Pavement::Kind::Gravel;
            const double slope=bed.surface->grade.dot(route.direction);
            const double left=std::max(0.,route.finish-position);
            const double gust=Wind(Anchor(),now-dt+i*h).dot(Prevailing)-2.;
            const double target=std::max(1.,breeze+gust-.53*loose)*strength;
            speed+=((target-speed)*2.07-5.3*slope)*h;
            speed=Limit(speed,.18,std::max(.18,std::sqrt(13.6*left)));
            const double ds=std::min(speed*h,left);
            position+=ds;
            angle+=ds*std::sqrt(1.+slope*slope)/(.443*scale);
            lift-=9.81*h;
            hop+=lift*h;
            if(hop<0.)
            {
                hop=0.;
                lift=std::max(-lift*(loose ? .11 : .29),
                              speed*(.128+.074*std::sin(angle*3.13)));
            }
            if(left<=ds) { rolling=false; speed=hop=lift=0.; break; }
        }
    }
};

enum class Bird { Gull, Rook, Swift, Hawk };
inline Bird Species(Point at,double z,double value)
{
    if(z<SeaLevel+60. || LakeDistance(at)<LakeRadius+170.) return Bird::Gull;
    const Ecology::Climate zone(at);
    if(zone.arid>.44 || zone.peaks>.65) return Bird::Hawk;
    return value<.64 ? Bird::Rook : Bird::Swift;
}
struct Anatomy
{
    double span,length,beat,cruise,glide;
};
constexpr Anatomy Shape(Bird kind)
{
    switch(kind)
    {
        case Bird::Gull: return {1.34,.57,3.16,10.6,.58};
        case Bird::Swift: return {.447,.18,7.59,16.6,.39};
        case Bird::Hawk: return {1.58,.61,2.41,9.48,.79};
        default: return {.96,.47,4.04,12.12,.28};
    }
}
}
