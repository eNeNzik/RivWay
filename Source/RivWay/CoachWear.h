#pragma once

#include "VehicleContact.h"

namespace RivWay::CoachWear
{
// Shell coordinates in cm, measured on Tools/autoshop/coach.py. Each row
// gives the door, nose and tail, in fleet order. Sample Coach.side at
// x=3.5/22.3/41.1 cm and Coach.face at 34/53/72% of the end's half width.
// The column dz is the change in reach per cm of height at the middle.
// The collision hull is too wide for a surface mark on a recessed panel.
struct Panel
{
    double inner,middle,outer,width,height,dz;

    double Reach(double t,double z) const
    {
        return middle+.5*t*(outer-inner+t*(outer+inner-2.*middle))+z*dz;
    }
};
constexpr Panel Skin[][3]={
    {{86.1, 86.8, 87.7, 0.0, 51.0, 0.04}, {218.0, 216.2, 212.0, 75.6, 47.9, 0.05}, {214.0, 212.4, 209.0, 79.1, 48.0, 0.28}}, // Cayman
    {{90.6, 90.8, 91.1, 0.0, 51.0, 0.05}, {229.2, 227.7, 224.3, 76.6, 63.7, 0.01}, {223.6, 222.0, 218.6, 80.1, 48.0, 0.27}}, // GTS
    {{93.2, 93.5, 94.2, 0.0, 51.0, 0.03}, {231.2, 229.5, 226.0, 79.5, 59.3, 0.01}, {227.3, 225.7, 222.3, 85.1, 48.0, 0.28}}, // SLS
    {{92.7, 93.4, 94.1, 0.0, 51.0, 0.04}, {221.0, 219.3, 215.3, 81.6, 48.5, 0.05}, {217.2, 215.6, 212.1, 85.1, 48.0, 0.28}}, // R8
    {{90.2, 91.1, 92.4, 0.0, 51.0, 0.06}, {225.7, 223.4, 218.3, 80.5, 38.9, 0.12}, {222.1, 220.4, 217.0, 86.1, 48.0, 0.28}}, // Spider
    {{93.9, 94.3, 95.0, 0.0, 51.0, 0.03}, {235.0, 233.0, 228.6, 80.5, 51.4, 0.03}, {230.3, 228.7, 225.2, 86.1, 48.0, 0.28}}, // GTO
    {{96.4, 97.1, 98.1, 0.0, 51.0, 0.06}, {237.9, 236.3, 232.8, 84.5, 36.0, 0.09}, {234.7, 232.7, 229.0, 90.1, 48.0, 0.25}}, // Aventador
    {{89.8, 90.7, 91.9, 0.0, 51.0, 0.05}, {230.9, 228.9, 224.4, 79.5, 42.6, 0.08}, {227.7, 226.1, 222.7, 85.1, 48.0, 0.28}}, // Hybrid
    {{90.4, 91.3, 92.6, 0.0, 51.0, 0.06}, {228.7, 226.5, 221.5, 80.5, 39.1, 0.11}, {224.7, 222.5, 217.7, 83.3, 48.0, 0.28}}, // P1
    {{95.8, 96.8, 98.4, 0.0, 51.0, 0.06}, {249.5, 247.3, 242.6, 87.5, 33.7, 0.12}, {247.2, 245.2, 241.5, 93.1, 48.0, 0.24}}, // Veneno
    {{90.9, 91.1, 91.5, 0.0, 51.0, 0.09}, {237.1, 235.4, 231.6, 80.4, 64.9, 0.01}, {230.8, 229.1, 225.7, 81.1, 48.0, 0.31}}, // Saloon
    {{88.5, 88.7, 89.0, 0.0, 51.0, 0.08}, {206.3, 204.9, 201.8, 77.4, 61.6, 0.02}, {199.8, 198.2, 194.7, 78.1, 48.0, 0.31}}, // Hatch
    {{95.9, 96.1, 96.4, 0.0, 51.0, 0.13}, {236.1, 234.5, 230.9, 85.4, 76.8, -0.01}, {228.8, 227.2, 223.7, 86.1, 48.0, 0.29}}, // Wagon
};
static_assert(std::size(Skin)==CarCount+3);

// Use the drop in world-space momentum to select the struck panel. This
// also works on a remote vehicle without transmitting decal coordinates.
struct History
{
    Point velocity{};
    double condition=1.;
    unsigned depth[3][2]{};

    bool Update(const Car& car,double fraction)
    {
        const auto now=car.Direction()*car.speed;
        const auto impulse=(car.railSpeed>0 ? car.railIncoming : velocity)-now;
        velocity=now;
        const double old=condition;
        condition=fraction;
        if(fraction>=1.)
        {
            if(old>=1.) return false;
            for(auto& panel:depth) panel[0]=panel[1]=0;
            return true;
        }
        if(fraction>=old) return false;
        const Point axis{std::cos(car.heading),std::sin(car.heading)};
        const double along=impulse.dot(axis),side=impulse.dot(axis.normal());
        const int panel=std::abs(side)>std::abs(along) ? 0 : along>0 ? 1 : 2;
        const int flank=side>=0;
        auto& level=depth[panel][flank];
        if(level==3) return false;
        level=std::max(level+1,fraction<.35 ? 3u : fraction<.7 ? 2u : 1u);
        return true;
    }
};
}
