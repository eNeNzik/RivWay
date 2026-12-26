#pragma once
#include "DriveModel.h"
#include <initializer_list>

// Dimensions in metres. Colours are sRGB. Primitive 0 box, 1 cylinder, 2 cone.
namespace RivWay
{
struct Part
{
    double x,y,z, length,width,height;
    unsigned rgb;
    int kind = 0;
    double yaw = 0, pitch = 0, roll = 0;
    int hub = -1;
    bool barrier=false;
};
// Clip both shoulders at side roads, including the angled mouths of T turns.
template<class Emit> void RoadEdges(const Segment& s,int side,Emit emit)
{
    const Point a=s.a+s.leftJoin*(side*RoadHalf), b=s.b+s.rightJoin*(side*RoadHalf);
    const int n=int(std::ceil((b-a).length()*2));
    int start=-1;
    for(int i=0;i<=n;++i)
    {
        const bool open=i==n || Nearest(a+(b-a)*((i+.5)/n),s.route).distance<RoadHalf+.3;
        if(!open && start<0) start=i;
        if(open && start>=0)
        {
            emit(a+(b-a)*(double(start)/n),a+(b-a)*(double(i)/n));
            start=-1;
        }
    }
}
template<class Emit> void BuildPad(Emit emit)
{
    constexpr unsigned white=0xf4f0d9, metal=0xb1bfc4, wood=0x865435;
    emit(Part{0,-450,-3.5,18000,18000,1,0x147d94});
    for(const auto& s:Roads())
    {
        const Point centre=(s.a+s.b)*.5;
        const double yaw=s.dir.heading()*180/Pi;
        if(Nearest(centre,s.route).distance>RoadHalf+2)
            emit(Part{centre.x,centre.y,.012,s.length*.47,.16,.018,0xffc54a,0,yaw});
        for(int side:{-1,1})
        {
            RoadEdges(s,side,[&](Point a,Point b){
                const Point mid=(a+b)*.5;
                const double length=(b-a).length(),angle=(b-a).heading()*180/Pi;
                const Point stripe=mid-s.dir.normal()*(side*.75);
                emit(Part{stripe.x,stripe.y,.011,length+.04,.16,.016,white,0,angle});
                const bool coast=s.route==0 && side==1;
                const bool fence=!coast && mid.x>260 && mid.y>-430;
                const bool rock=!coast && mid.x<-345 && mid.y<-345;
                const unsigned tint=coast ? white : (fence ? wood : (rock ? 0x687681 : metal));
                // One continuous colliding beam per interval, including the low sea wall.
                Part beam{mid.x,mid.y,coast?.31:.53,length+.14,coast?.46:.26,coast?.66:.48,tint,0,angle};
                beam.barrier=true;
                emit(beam);
                if(fence) emit(Part{mid.x,mid.y,1.03,length+.08,.15,.16,wood,0,angle});
                const int count=int(std::ceil(length/4.8));
                for(int i=0;i<count;++i)
                {
                    const Point p=a+(b-a)*(double(i)/count);
                    if(!coast) emit(Part{p.x,p.y,fence?.53:.38,.19,.24,fence?1.23:.94,fence?wood:0x48545du,0,angle});
                    if(i==0) emit(Part{p.x,p.y,coast?.65:.81,.32,coast?.47:.28,.09,0xff681e,0,angle});
                }
                if(rock)
                {
                    const Point p=mid+s.dir.normal()*(side*9.);
                    if(Nearest(p).distance>16)
                        emit(Part{p.x,p.y,1,11,10,14+4*std::sin(mid.x),0x697984,0,angle,0,side*12.});
                }
            });
        }
    }

    // Low-poly silhouettes. Keep all scenery away from the driving surface.
    unsigned seed=392;
    auto random=[&]() { seed=1664525*seed+1013904223; return (seed>>8)/16777216.; };
    for(int i=0;i<1300;++i)
    {
        const Point p{-625+1200*random(),-796+704*random()};
        const double d=Nearest(p).distance;
        if(d<13) continue;
        if(p.y<-415 && p.x<140)
        {
            if(d<31 || i%3) continue;
            const bool snow=p.x<-310;
            const double r=Limit(d-9,12,73), h=r*(1.1+1.35*random());
            if(snow)
            {
                emit(Part{p.x,p.y,h*.5-1,2*r,2*r,h,0x687982,2});
                emit(Part{p.x,p.y,h*.85-1,.62*r,.62*r,h*.31,0xf4f5eb,2});
            }
            else
            {
                emit(Part{p.x,p.y,h*.22-1,1.8*r,1.5*r,h*.44,0xa44e32,1});
                emit(Part{p.x,p.y,h*.48-1,1.53*r,1.34*r,h*.13,0xd7874f,1});
            }
        }
        else if(p.y<-495)
        {
            if(d>32 && i%4==0) emit(Part{p.x,p.y,0,44,40,49,0xd09957,2});
        }
        else if(p.x>240 && p.y>-409)
        {
            if(d>37 && i%3==0) emit(Part{p.x,p.y,-.13,51,38,.12,i%2 ? 0xcfa94cu : 0x99a04cu});
            if(i%9==0 && d>20)
            {
                emit(Part{p.x,p.y,3,16,10,6.5,0xb74f34});
                emit(Part{p.x,p.y,6.45,17,11,.8,white});
                emit(Part{p.x+11,p.y,4,5,5,8.5,metal,1});
            }
        }
        else if(p.x>-126 && p.x<119 && p.y>-300 && p.y<-143 && d>19)
        {
            emit(Part{p.x,p.y,2,11,8,4.3,white});
            emit(Part{p.x,p.y,4.45,12,9,1,0x983f28});
        }
        else
        {
            const double h=6+random()*13;
            emit(Part{p.x,p.y,1,.75,.75,3,wood});
            emit(Part{p.x,p.y,h*.5+1,6,6,h,i%2?0x24584au:0x347057u,2});
        }
    }
    emit(Part{-413,-773,-.115,116,59,.16,0x308baa,1});
    // Leave broad stretches of open water between outcrops.
    for(Point p: {Point{-520,110},Point{-149,212},Point{253,99},Point{703,128}})
    {
        const double h=11+random()*14;
        emit(Part{p.x,p.y,-5,h*2.9,h*1.45,h,0x566d77,0,27,14,7});
        emit(Part{p.x+h,p.y+5,-3,h*1.2,h,h*1.35,0x758891,0,15,24,-9});
        emit(Part{p.x-h*1.4,p.y-15,-4,h,h*.86,h*.6,0x637781,0,43,-18,10});
    }
}
template<class Emit> void BuildCar(Emit emit)
{
    constexpr unsigned trim = 0x182631;
    for (int side : {-1,1})
    {
        for(int axle : {-1,1})
        {
            const int hub = (axle>0 ? 0 : 2) + (side>0 ? 1 : 0);
            emit(Part{0,0,0,WheelRadius*2,WheelRadius*2,.24,0x142029,1,0,0,90,hub});
            emit(Part{0,side*.123,0,.414,.414,.035,0xcdd2cf,1,0,0,90,hub});
            emit(Part{0,side*.145,0,.31,.014,.08,trim,0,0,0,0,hub});
        }
    }
}
}
