#pragma once
#include "RaceRoute.h"
#include <array>

namespace RivWay::Graphics
{
// Use the signed velocity, including slip and reverse. A second, cheaper
// view follows bends and stays on the correct deck at a multi-level crossing.
// No route or vehicle state is modified by the prediction.
struct Lead
{
    Point position;
    bool main=false;
    float weight=0.f;
};

inline std::array<Lead,2> Predict(const Car& car)
{
    std::array<Lead,2> views{};
    const double speed=std::abs(car.speed);
    if(!(speed>3.) || !std::isfinite(speed)) return views;
    const Point at{car.x,car.y};
    const Point motion=car.Direction()*(car.speed<0 ? -1. : 1.);
    const auto road=DrivingRoad(at,car.mainRoad);
    const double align=Smooth((std::abs(road.dir.dot(motion))-.47)/.43);
    const double track=align*Smooth((road.halfWidth+8.-road.distance)/8.);
    const double reach=Limit(10.+1.38*speed,16.,184.);
    const double near=std::min(reach*.62,6.+.42*speed);
    views[0]={at+motion*near,car.mainRoad,1.f};
    if(speed<16.) return views;
    const Point destination=at+motion*reach;
    Point aim=destination;
    bool main=car.mainRoad;
    if(track>.001)
    {
        auto path=Lane::From(road,motion.heading());
        const double shift=Limit((at-road.centre).dot(path.Dir().normal()),-5.,5.);
        path.Advance(reach,&destination);
        const auto curved=path.At(shift);
        if((curved-at).dot(motion)>0. || track>.83)
        {
            aim=destination+(curved-destination)*track;
            if(track>.5) main=path.Road().main();
        }
    }
    views[1]={aim,main,.68f};
    return views;
}
}
