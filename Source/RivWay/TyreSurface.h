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
    bool Loose() const { return bed>=Cover::Gravel; }
};

inline Patch Sample(Point centre,bool main)
{
    const auto hit=Pavement::Mesh().Find(centre,main);
    if(!hit) return {centre};
    // These are the same triangles supporting the suspension, including
    // overpasses, forecourts, the gate apron and the inside of hairpins.
    if(hit.surface->kind!=Pavement::Kind::Gravel) return {centre,hit.height,Cover::Asphalt};
    const Ecology::Climate climate(centre);
    if(climate.arid>.52) return {centre,hit.height,Cover::Sand};
    const auto road=DrivingRoad(centre,main);
    const bool earth=climate.crops>.36 || road.distance>road.halfWidth+1.34;
    return {centre,hit.height,earth ? Cover::Soil : Cover::Gravel};
}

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
