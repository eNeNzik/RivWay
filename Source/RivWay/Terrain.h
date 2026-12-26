#pragma once
#include "RoadMap.h"

namespace RivWay
{
constexpr double Grid=32, LakeLevel=501;
constexpr Point Lake{-4686,-13580};

inline double Smooth(double x)
{
    const double t=Limit(x,0,1);
    return t*t*(3-2*t);
}

// The road cuts through a rougher height field. Keep a corridor wide enough
// that no triangle in the coarse ground grid can protrude through the road.
inline double TerrainVertex(Point p)
{
    const auto coast=Nearest(p,-1,true);
    const double outside=(p-coast.centre).dot(coast.dir.normal());
    if(outside>42) return SeaLevel-20;
    const double d=Nearest(p).distance;
    const double x=p.x,y=p.y;
    const double mountain=Smooth((-x-2100)/1200)*Smooth((-y-6550)/1000);
    const double canyon=Smooth((-y-7700)/1500)*Smooth((x+3100)/1000)*Smooth((3050-x)/1400);
    const double crags=std::sin(x/477+y/290)+.51*std::cos(y/121-x/245)
        +.31*std::sin(x/88+y/141)+.15*std::sin(x/47-y/56);
    const double ridge=1-std::abs(crags*.55);
    const double cliffs=Smooth((ridge-.39)*6);
    double z=Elevation(p)-1.8+Smooth((d-55)/240)*
        (25+27*crags+mountain*(80+370*ridge)+canyon*(40+130*cliffs));
    const Point l=p-Lake;
    const double radius=Point{l.x,l.y*1.45}.length();
    if(radius<900) z+=(LakeLevel-18+Smooth((radius-450)/200)*68-z)*Smooth((900-radius)/230);
    if(outside>10) z+=(SeaLevel-20-z)*Smooth((outside-10)/32);
    return z;
}

// Match the diagonal used by the ground mesh so trunks and buildings sit on it.
inline double Ground(Point p)
{
    const Point a{std::floor(p.x/Grid)*Grid,std::floor(p.y/Grid)*Grid};
    const Point t=(p-a)*(1/Grid);
    const double z0=TerrainVertex(a),z1=TerrainVertex(a+Point{Grid,Grid});
    if(t.x>t.y) return z0*(1-t.x)+z1*t.y+TerrainVertex(a+Point{Grid,0})*(t.x-t.y);
    return z0*(1-t.y)+z1*t.x+TerrainVertex(a+Point{0,Grid})*(t.y-t.x);
}
inline unsigned TerrainColor(Point p,double z,double slope)
{
    const double variation=std::sin(p.x/126+p.y/60)+std::sin(p.y/192-p.x/90);
    if(z<SeaLevel+3) return 0xbfa57b;
    if(slope>.8) return p.x>-3300 && p.y<-7800 ? 0x994f37 : 0x606972;
    if(z>735+variation*37) return 0xe2eced;
    if(p.x<-2900 && p.y<-7000) return z>610 ? 0x819298 : 0x506e5b;
    if(p.y<-8250 && p.x>-3100)
    {
        if(p.x>2100) return variation>.6 ? 0xd5a663 : 0xc18f50;
        return variation>0 ? 0xb96540 : 0x9c5238;
    }
    if(p.x>2400 && p.y<-1100)
        return int(std::floor(p.x/320)+std::floor(p.y/224))%2 ? 0x9aab55 : 0xc1a653;
    return variation>.65 ? 0x739755 : (p.x<-1600 ? 0x456f50 : 0x8aa852);
}
}
