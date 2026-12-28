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
    constexpr unsigned white=0xf7f3dd, steel=0xaabac1, dark=0x394952;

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
        // Visible curbs and the divider already carry box collision.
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
    for(const auto& bay:ServiceBays())
    {
        upper=Nearest(bay.origin).main();
        if(wheelPhysics) RoadsideContact::Forecourt(bay,fixture);
        const auto right=bay.forward.normal();
        const double yaw=bay.forward.heading()*180/Pi;
        // A low steel divider with reflective caps. Only the middle of the
        // bay is fenced, so drivers can enter and leave from either end.
        for(int i=0;i<=10;++i)
        {
            const double step=2*ServiceBay::Divider/10;
            const double x=-ServiceBay::Divider+i*step;
            const auto a=bay.Fence(x);
            if(i<10)
            {
                const auto b=bay.Fence(x+step);
                // Leave the last 1.65 m for the impact barrels. They share
                // the rounded contact edge of the service road divider.
                const auto c=i==0 ? bay.Fence(x+ServiceBay::Drums) : a;
                const auto end=i==9 ? bay.Fence(x+step-ServiceBay::Drums) : b;
                beam(c,end,.48,.42,.78,dark,true);
                beam(c,end,.86,.45,.09,steel);
                for(int sign:{-1,1})
                {
                    const auto d=right*(sign*.224);
                    beam(c+d,end+d,.63,.025,.105,i%2 ? white : 0xffaa36);
                }
            }
            if(i==0 || i==10) continue;
            const double z=Surface(a,upper);
            emit(Part{a.x,a.y,z+.52,.28,.5,1.05,steel,0,yaw});
            emit(Part{a.x,a.y,z+1.04,.3,.51,.12,0xffad28,0,yaw});
        }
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
