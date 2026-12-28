#pragma once
#include "DriveModel.h"
#include "Pavement.h"
#include <initializer_list>

// Dimensions in metres. Colours are sRGB. Primitive 0 box, 1 cylinder, 2 cone, 3 sphere.
namespace RivWay
{
struct Part
{
    double x,y,z, length,width,height;
    unsigned rgb;
    int kind = 0;
    double yaw = 0, pitch = 0, roll = 0;
    int hub = -1;
    bool barrier=false,physicsOnly=false;
};
template<class Emit> void BuildPad(Emit emit,bool wheelPhysics=true)
{
    constexpr unsigned steel=0xaabac1;

    // A sloping beam follows the same two end elevations as the road mesh.
    bool upper=false;
    auto beam=[&](Point a,Point b,double base,double width,double height,unsigned color,bool solid=false,bool collisionOnly=false){
        const double za=Pavement::Height(a,upper),zb=Pavement::Height(b,upper),len=(b-a).length();
        const Point mid=(a+b)*.5;
        Part part{mid.x,mid.y,base+(za+zb)*.5,std::hypot(len,zb-za)+(solid?.14:.035),width,height,
            color,0,(b-a).heading()*180/Pi,std::atan2(zb-za,len)*180/Pi};
        part.barrier=solid;
        part.physicsOnly=collisionOnly;
        emit(part);
    };
    auto fixture=[&](const RoadsideContact::Solid& s) {
        using enum RoadsideContact::PartKind;
        // The berm and gravel are physical triangles in wheel mode.
        // Curbs and divider panels have their own sloped collision below.
        if(s.kind==Bank || s.kind==Curb || s.kind==Divider) return;
        const double za=Surface(s.First(),s.upper),zb=Surface(s.Last(),s.upper);
        const double run=2*s.length;
        Part p{s.middle.x,s.middle.y,(za+zb+s.height)*.5,std::hypot(run,zb-za),2*s.width,s.height,
            steel,int(s.Round()),s.axis.heading()*180/Pi,std::atan2(zb-za,run)*180/Pi};
        p.barrier=p.physicsOnly=true;
        emit(p);
    };
    for(const auto& s:Roads())
    {
        const Point centre=(s.a+s.b)*.5;
        const bool viaduct=s.bridge() && (centre-CityHub).length()<650;
        upper=s.main();
        // Lines, arrows and shoulder paint are embedded in M_Road.
        for(int side:{-1,1})
        {
            SiteEdges(s,side,[&](Point a,Point b){
                if(viaduct)
                {
                    beam(a,b,-1.55,.77,2.4,0xdedbd2);
                    beam(a,b,-2.78,.85,.38,0x345263);
                }
                if(wheelPhysics) RoadsideContact::Spans(s,side,a,b,fixture);
            },[&](Point a,Point b) {
                beam(a,b,.088,.27,.217,0x747270,true);
                beam(a,b,.212,.24,.044,0xe69232);
            });
        }
    }

    if(wheelPhysics) for(const auto& joint:Intersection::Layout().links) fixture(RoadsideContact::Corner(joint));
    if(wheelPhysics) for(const auto& bay:ServiceBays())
    {
        upper=Nearest(bay.origin).main();
        RoadsideContact::Forecourt(bay,fixture);
        bay.Panels([&](Point a,Point b) {
            beam(a,b,.45,.473,.91,steel,true,true);
        },[&](Point p) {
            Part part{p.x,p.y,Pavement::Height(p,upper)+.55,.30,.51,1.10,steel,0,bay.forward.heading()*180/Pi};
            part.barrier=part.physicsOnly=true;
            emit(part);
        });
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
