#pragma once

#include "RoadSession.h"
#include "Pavement.h"
#include "Terrain.h"
#include "VehicleContact.h"

// Presentation only. Observe the chassis after simulation and interpolation.
// Distances and heights in this file are in metres, velocities are m/s.
namespace RivWay::WheelFX
{
enum class Cover : unsigned char { Void, Asphalt, Gravel, Soil, Sand };

struct Patch
{
    Point centre{};
    double z=0;
    Cover bed=Cover::Void;
    double slope=0.;
    bool Loose() const { return bed>=Cover::Gravel; }
};

inline Patch Sample(Point centre,bool main)
{
    const auto hit=Pavement::Mesh().Find(centre,main);
    if(!hit) return {centre};
    // These are the same triangles supporting the suspension, including
    // overpasses, forecourts, the gate apron and the inside of hairpins.
    if(hit.surface->kind!=Pavement::Kind::Gravel) return {centre,hit.height,Cover::Asphalt,hit.surface->grade.length()};
    const Ecology::Climate climate(centre);
    if(climate.arid>.52) return {centre,hit.height,Cover::Sand};
    const auto road=DrivingRoad(centre,main);
    const bool earth=climate.crops>.36 || road.distance>road.halfWidth+1.34;
    return {centre,hit.height,earth ? Cover::Soil : Cover::Gravel};
}

// Mirror the three metre-scale octaves of BASIN in weather_material.py.
// On the CPU omit subpixel filtering, paint and individual aggregate texels.
// The same patch of tarmac keeps its puddle when cameras or cars change.
inline double Pool(Point p,double fill,double slope)
{
    const double live=fill*(1.-Smooth((slope-.036)/.083));
    if(live<=.048) return 0.;
    const double a=p.x+.41*std::sin(p.y*.83+.59*std::sin(p.x*1.91));
    const double b=p.y+.41*std::sin(p.x*.83+.59*std::sin(p.y*1.91));
    double x=(.783*a+.622*b)*.278,y=(.783*b-.622*a)*.194;
    auto corner=[](uint32_t i,uint32_t j)
    {
        uint32_t h=i*1597334677u+j*3812015801u;
        h=(h^(h>>16))*2246822519u;
        h=(h^(h>>13))*3266489917u;
        return (h>>8)*(1./16777216.);
    };
    double depth=.512,weight=.53;
    for(int i=0;i<3;++i)
    {
        const int ix=int(std::floor(x)),iy=int(std::floor(y));
        const double sx=Smooth(x-ix),sy=Smooth(y-iy);
        const double low=(1.-sx)*corner(ix,iy)+sx*corner(ix+1,iy);
        const double high=(1.-sx)*corner(ix,iy+1)+sx*corner(ix+1,iy+1);
        depth+=weight*(low+sy*(high-low)-.5);
        weight*=.56;
        const double tx=1.91*x-1.47*y+15.81;
        y=1.47*x+1.91*y+43.34;
        x=tx;
    }
    return Smooth((depth-.852+.376*live)/.196)*Smooth((live-.048)/.647);
}

// A raindrop and a tyre refer to the same water depth. Rings need
// standing water. A hard film throws a low crown and porous ground
// absorbs most of the impact. All extents are in metres.
struct RainContact
{
    double ring=0.,radius=0.,crown=0.,width=0.,height=0.,bead=0.,drift=0.;
};

inline RainContact Drop(const Patch& patch,double fill,double strength,double seconds,double seed)
{
    RainContact mark;
    if(patch.bed==Cover::Void || strength<=0. || seconds<0. || seconds>=.172) return mark;
    const bool loose=patch.Loose();
    const double depth=loose ? 0. : Pool(patch.centre,fill,patch.slope);
    const double size=(.55+.45*strength)*(.65+.47*seed);
    const double spread=Smooth(seconds/.172);
    mark.radius=(.009+.097*std::sqrt(spread))*size;
    mark.ring=depth*(1.-spread)*Smooth(seconds/.014);
    const double life=seconds/((.043+.055*depth)*size);
    if(life<1.)
    {
        const double rise=4.*life*(1.-life);
        mark.crown=(loose ? .22 : .52+.39*depth)*rise*(1.-.47*life);
        mark.width=(.009+.022*std::sqrt(life))*(loose ? .61 : 1.+.41*depth)*size;
        mark.height=(loose ? .005 : .011+.016*depth)*rise*size;
    }
    // A separate droplet arcs back to the road after the sheet has
    // collapsed. Keep the trajectory continuous across changing cameras.
    if(!loose && seed>.38)
    {
        const double launch=(.43+.31*depth)*size;
        mark.bead=std::max(0.,seconds*(launch-4.905*seconds));
        mark.drift=(.382+.35*seed)*seconds;
    }
    return mark;
}

struct Ripple
{
    Point at{};
    double z=0.,strength=0.;
};

struct WaterCrossing
{
    Patch last{};
    double rest=0.;
    bool inside=false;
    Ripple Read(const Patch& here,double fill,double speed,double dt,bool continuous)
    {
        Ripple wave;
        if(!continuous || dt<=0. || dt>.3 || here.bed!=Cover::Asphalt || fill<=.048 || speed<2.5)
        {
            *this={};
            return wave;
        }
        const auto delta=here.centre-last.centre;
        const double metres=delta.length();
        // One wheel may cross a whole pool in a single frame. Follow the
        // actual tyre segment, breaking the trace at spawns and jumps.
        if(last.bed!=Cover::Asphalt || metres>speed*dt*1.72+1.35 || std::abs(here.z-last.z)>1.+.21*metres)
        {
            inside=Pool(here.centre,fill,here.slope)>.32;
            last=here;
            rest=0.;
            return wave;
        }
        const int steps=std::clamp(int(std::ceil(metres/.47)),1,24);
        for(int k=1;k<=steps;++k)
        {
            rest=std::max(0.,rest-dt/steps);
            const double t=double(k)/steps;
            const auto p=last.centre+delta*t;
            const double depth=Pool(p,fill,last.slope+(here.slope-last.slope)*t);
            if(depth<.17) inside=false;
            if(depth<.42 || inside || metres<.001) continue;
            inside=true;
            if(rest>0.) continue;
            rest=.162;
            wave={p,last.z+(here.z-last.z)*t,(.29+.71*depth)*Smooth((speed-2.5)/19.)};
        }
        last=here;
        return wave;
    }
};

inline double TrackWidth(int model)
{
    return model<CarCount ? Fleet[model].track : CivilFleet[model-CarCount].track;
}

inline double TreadHalfWidth(int model)
{
    // Match the profiled tyres in Tools/autoshop/rims.py. Only the
    // tread block, not the bulged sidewall, lays rubber on the road.
    const double scale=RollingRadius(model)/.34;
    const double space=HalfWidthCm[model]*.01-.016-TrackWidth(model)*.5;
    return .865*Limit(space/scale,.099,.153)*scale;
}

struct Film
{
    double amount=0,sand=0;
    void Collect(double earthDistance,double sandDistance)
    {
        const double metres=earthDistance+sandDistance;
        if(metres<=0) return;
        // Optical coverage is a function of distance. New material also
        // recolours the existing film when the terrain changes.
        const double cover=1.-std::exp(-metres*.0078);
        const double fraction=sandDistance/metres;
        amount+=cover*(1.-amount);
        sand+=(fraction-sand)*(cover/amount);
    }
};

struct Trace
{
    Patch wheel[4];
    Point forward{};
    double metres=0,drag=0,slide=0,wake=0,speed=0;
    bool continuous=false;
    double Rubber(int i) const
    {
        if(wheel[i].bed!=Cover::Asphalt) return 0;
        return std::max(drag*(i<2 ? 1. : .74),slide*(i<2 ? .31 : 1.));
    }
    double LooseDust(int i) const
    {
        return wheel[i].Loose() ? Smooth((speed-1.4)/18.)*(i<2 ? .38 : 1.) : 0.;
    }
};

struct Observer
{
    Film film;
    Point previous{};
    double speed=0,deceleration=0;
    int last=-1;

    void Break(bool clean)
    {
        last=-1;
        deceleration=0;
        if(clean) film={};
    }

    Trace Read(const Car& car,int model,double dt,double pedal,bool local)
    {
        Trace out;
        if(model<0 || model>=BodyCount || !(dt>0)) return out;
        const auto here=Point{car.x,car.y};
        const auto motion=here-previous;
        const double metres=motion.length();
        const double v=std::abs(car.speed);
        const Point nose{std::cos(car.heading),std::sin(car.heading)};
        out.forward=nose;
        out.speed=v;
        out.continuous=last==model && dt<.31 &&
            metres<std::min(36.,1.65+1.7*dt*std::max(v,std::abs(speed)));
        if(!out.continuous)
        {
            if(!local || (last>=0 && last!=model)) film={};
            deceleration=0;
        }
        else
        {
            const double observed=Limit((std::abs(speed)-v)/(dt*9.81),0.,1.65);
            deceleration+=(observed-deceleration)*(1.-std::exp(-13.*dt));
            out.metres=metres;
            if(film.amount>0 && metres>0)
                for(const auto& stop:Roadside())
                    if(stop.Entered(previous,car)) { film={}; break; }
        }
        previous=here;
        speed=car.speed;
        last=model;
        if(v<.6 || (out.continuous && metres<.0001)) return out;

        // Remote poses carry speed and heading, but can omit the input and
        // slide angle. Estimate lateral motion from the displaced wheelbase.
        double sideways=std::abs(std::sin(car.slip))*v;
        if(!local && out.continuous && metres>.04)
            sideways=std::max(sideways,std::abs(motion.dot(nose.normal()))*std::min(1./dt,v/metres));
        out.slide=Smooth((sideways-1.17)/6.8)*Smooth((v-3.)/6.);
        const double gravity=car.longitudinalG*(car.speed<0 ? 1. : -1.);
        const double g=local ? gravity : std::max(gravity,deceleration);
        const double passive=(1.5+.0012*v*v)/9.81;
        const double clampBrake=Smooth((g-.49)/.42);
        const double hard=pedal>=0 ? Smooth((pedal-.56)/.39)*clampBrake :
            Smooth((g-std::max(.49,passive+.22))/.43);
        out.drag=hard*Smooth((v-2.)/7.5);
        out.wake=Smooth((v-28.)/31.);
        // Avoid wheel-by-wheel road lookups in slow, steady traffic when
        // all four tyres are safely inside the lane.
        const auto road=DrivingRoad(here,car.mainRoad);
        if(out.drag<=0 && out.slide<=0 && out.wake<=0 &&
           road.distance+AxleSpacing(model)*.5+TrackWidth(model)*.5+.32<road.halfWidth) return out;
        double earth=0,sand=0;
        for(int i=0;i<4;++i)
        {
            const auto at=here+nose*((i<2 ? .5 : -.5)*AxleSpacing(model))+
                          nose.normal()*((i%2 ? .5 : -.5)*TrackWidth(model));
            out.wheel[i]=Sample(at,car.mainRoad);
            switch(out.wheel[i].bed)
            {
                case Cover::Sand: sand+=.1975; break;
                case Cover::Soil: earth+=.25; break;
                case Cover::Gravel: earth+=.118; break;
                default: break;
            }
        }
        const double churn=out.metres*(.54+.64*Smooth(v/25.)+.33*out.slide);
        film.Collect(churn*earth,churn*sand);
        return out;
    }
};
}
