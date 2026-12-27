#pragma once
#include "DriveModel.h"
#include "Terrain.h"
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
    bool barrier=false;
};
// Clip both shoulders at side roads, including the angled mouths of T turns.
template<class Emit> void JunctionEdges(const Segment& s,int side,Emit emit)
{
    if(s.sharedDeck() && s.insideEdge(side)) return;
    const Point a=BayEdge(s,side,false), b=BayEdge(s,side,true);
    const double span=(b-a).length();
    const int layer=DeckRise((a+b)*.5)>4 ? int(s.main()) : -1;
    if(Nearest((a+b)*.5,s.route,false,layer).distance>HighwayHalf+2.4+span*.5)
    {
        emit(a,b);
        return;
    }
    // At the closed side of a T, the branch endpoint is tangent to the
    // shoulder. Only open the rail where the branch actually crosses it.
    const int n=int(std::ceil(span*6));
    int start=-1;
    for(int i=0;i<=n;++i)
    {
        const auto crossing=Nearest(a+(b-a)*((i+.5)/n),s.route,false,layer);
        const bool open=i==n || crossing.distance<crossing.halfWidth-.01;
        if(!open && start<0) start=i;
        if(open && start>=0)
        {
            emit(a+(b-a)*(double(start)/n),a+(b-a)*(double(i)/n));
            start=-1;
        }
    }
}
// Trim existing road furniture at a building, and put the visible
// contact edge on the far side of the apron. A pump plinth is its own curb.
template<class Emit,class Curb> void SiteEdges(const Segment& s,int side,Emit edge,Curb curb)
{
    const auto* drive=DrivewayAt(s);
    const auto* bay=ServiceAt(s);
    if(drive && drive->side!=side) drive=nullptr;
    if(bay && bay->side!=side) bay=nullptr;
    if(!drive && !bay) { JunctionEdges(s,side,edge); return; }
    const auto axis=drive ? drive->forward : bay->forward;
    const auto origin=drive ? drive->origin : bay->origin;
    const double half=drive ? Driveway::Mouth : 8.38;
    JunctionEdges(s,side,[&](Point a,Point b) {
        const double x=(a-origin).dot(axis),v=(b-a).dot(axis);
        if(std::abs(v)<.0001) { if(std::abs(x)>half) edge(a,b); return; }
        const double t0=Limit((-half-x)/v,0,1),t1=Limit((half-x)/v,0,1);
        const double lo=std::min(t0,t1),hi=std::max(t0,t1);
        if(lo>1.e-5) edge(a,a+(b-a)*lo);
        if(hi<1.-1.e-5) edge(a+(b-a)*hi,b);
        if(!drive || hi-lo<1.e-5) return;
        auto at=[&](double t) {
            const auto p=a+(b-a)*t;
            return p+axis.normal()*drive->Extra(drive->Along(p));
        };
        const int steps=int(std::ceil((hi-lo)*(b-a).length()/.56));
        auto prev=at(lo);
        for(int i=1;i<=steps;++i)
        {
            const auto next=at(lo+(hi-lo)*i/steps);
            curb(prev,next);
            prev=next;
        }
    });
}
template<class Emit> void RoadEdges(const Segment& s,int side,Emit emit)
{
    SiteEdges(s,side,emit,[](Point,Point){});
}

template<class Emit> void BuildPad(Emit emit)
{
    constexpr unsigned white=0xf7f3dd, steel=0xaabac1, dark=0x394952, wood=0x885536;
    emit(Part{0,-8100,SeaLevel-5,75000,75000,10,0x147e94});
    emit(Part{Lake.x,Lake.y,LakeLevel-4,2*LakeRadius,2*LakeRadius/LakeAspect,8,0x2f97af,1});

    unsigned seed=392;
    auto random=[&]() { seed=1664525*seed+1013904223; return (seed>>8)/16777216.; };
    // A sloping beam follows the same two end elevations as the road mesh.
    bool upper=false;
    auto beam=[&](Point a,Point b,double base,double width,double height,unsigned color,bool solid=false){
        const double za=Surface(a,upper),zb=Surface(b,upper),len=(b-a).length();
        const Point mid=(a+b)*.5;
        Part part{mid.x,mid.y,base+(za+zb)*.5,std::hypot(len,zb-za)+(solid?.14:.035),width,height,
            color,0,(b-a).heading()*180/Pi,std::atan2(zb-za,len)*180/Pi};
        part.barrier=solid;
        emit(part);
    };
    auto tree=[&](Point p,double z,double h,bool pine) {
        const double r=h*.22;
        emit(Part{p.x,p.y,z+h*.17,h*.038,h*.038,h*.48,0x624133,1});
        if(pine)
        {
            const bool blue=random()>.55;
            for(int layer=0;layer<4;layer++)
            {
                const unsigned leaves[]={blue?0x163f3au:0x1c4930u,blue?0x20554cu:0x285b38u,
                    blue?0x286659u:0x377146u,blue?0x397c67u:0x548443u};
                const double diameter=r*(2.25-.36*layer);
                emit(Part{p.x+.07*layer,p.y,z+h*(.36+layer*.157),diameter,diameter*.94,
                    h*(.43-.022*layer),leaves[layer],2,random()*90,random()*5-2.5});
            }
        }
        else
        {
            const bool gold=random()<.22;
            emit(Part{p.x,p.y,z+h*.57,r*2.7,r*2.4,h*.51,gold?0xbd702cu:0x42753fu,3});
            for(int i=0;i<3;i++)
            {
                const double a=i*2.1+p.x;
                emit(Part{p.x+std::cos(a)*r*.74,p.y+std::sin(a)*r*.74,z+h*(.62+.08*i),
                    r*1.75,r*1.84,h*.41,gold?0xe8ab39u:0x729f45u,3,0,11.*i});
            }
        }
    };
    auto barn=[&](Point p,double z) {
        emit(Part{p.x,p.y,z+2,18,11,7.6,0xaa4933});
        for(int side:{-1,1})
        {
            emit(Part{p.x,p.y+side*2.85,z+7.05,19,6.7,.45,0x374956,0,0,0,side*24.});
            emit(Part{p.x+side*9.,p.y,z+2,.3,5,4.5,wood});
            for(int i=-1;i<2;i++)
                emit(Part{p.x+i*5.,p.y+side*5.5,z+3,2,.24,1.8,0xbadeeb});
        }
        emit(Part{p.x+14,p.y,z+4,5,5,13,steel,1});
        emit(Part{p.x+14,p.y,z+11.5,5.6,5.6,2,white,2});
    };
    auto outcrop=[&](Point p,double z,double size,unsigned color){
        emit(Part{p.x,p.y,z-size*.15,size*1.6,size,size,color,0,random()*90,17,-14});
        emit(Part{p.x+size*.38,p.y-size*.1,z+size*.16,size*.83,size*.74,size*1.13,
            color,0,random()*90,28,7});
    };

    int index=0;
    for(const auto& s:Roads())
    {
        ++index;
        const Point centre=(s.a+s.b)*.5;
        const bool coast=s.route==0;
        const auto [x,y]=Plan(centre);
        const bool farm=x>986 && y>440;
        const bool desert=y<425 && x>531;
        const bool mountain=x<510 && y<495;
        const bool forest=x<965 && !mountain && !desert;
        const bool viaduct=s.bridge() && (centre-CityHub).length()<650;
        upper=s.main();
        const int layer=DeckRise(centre)>4 ? int(upper) : -1;
        const double junction=Nearest(centre,s.route,false,layer).distance;
        if(s.sharedDeck())
        {
            const double side=centre.y>CityHub.y?1.:-1.;
            const double stripe=CityHub.y+side*.23;
            beam({s.a.x,stripe},{s.b.x,stripe},.05,.19,.018,0xffc34e);
            const Point divider{centre.x,CityHub.y+side*SharedDeckHalf/3};
            const Point dash=s.dir*std::min(s.length*.25,2.4);
            beam(divider-dash,divider+dash,.055,.23,.02,white);
        }
        if(junction>HighwayHalf+3)
        {
            const Point dash=s.dir*std::min(s.length*.25,2.4);
            if(s.carriageway() || s.kind==RoadKind::Ramp)
                beam(centre-dash,centre+dash,.055,.23,.02,white);
            else if(upper)
            {
                for(double side:{-1.,1.})
                {
                    const Point shift=s.dir.normal()*(side*5.35);
                    beam(centre+shift-dash,centre+shift+dash,.045,.17,.018,white);
                    beam(s.a+s.leftJoin*(side*.19),s.b+s.rightJoin*(side*.19),.045,.15,.018,0xffc34e);
                }
            }
            else if(s.kind!=RoadKind::Circle) beam(centre-dash,centre+dash,.033,.16,.016,0xffc34e);
        }
        if(s.bridge() && index%(viaduct?4:6)==0 && Nearest(centre,s.route).distance>24)
        {
            const double deck=Surface(centre,upper)-1;
            const double foot=Ground(centre)-4;
            const double yaw=s.dir.heading()*180/Pi;
            if(viaduct)
            {
                for(double side:{-1.,1.})
                {
                    const Point leg=centre+s.dir.normal()*(s.startWidth*.56*side);
                    emit(Part{leg.x,leg.y,(foot+deck)*.5,3.6,3.6,deck-foot,0xc9c6b8,1});
                    emit(Part{leg.x,leg.y,deck-3.1,4.2,4.2,3,0xa7a79d,0,yaw});
                }
            }
            else emit(Part{centre.x,centre.y,(foot+deck)*.5,3.4,s.startWidth,deck-foot,0x817e78,0,yaw});
            emit(Part{centre.x,centre.y,deck-1.1,4,s.startWidth*1.8,2.4,0xb4b1a4,0,yaw});
        }
        if(s.tunnel() && index%2==0)
        {
            const double z=Elevation(centre);
            for(double side:{-1.,1.})
            {
                const Point lamp=centre+s.dir.normal()*(s.startWidth*.61*side);
                emit(Part{lamp.x,lamp.y,z+7.35,4.8,.48,.21,0xffe9aa,0,s.dir.heading()*180/Pi});
            }
        }
        if(s.tunnel())
        {
            const double radius=TunnelRadius(s.a);
            for(int side:{-1,1})
            {
                const double offset=radius*(.12+.41*random())*side;
                const Point p=s.a+s.leftJoin*offset;
                const double z=TunnelCrest(p);
                if(random()<.42) outcrop(p,z,5+random()*8,desert?0x994f37:0x626b70);
                else if(!desert) tree(p,z-.8,9+random()*12,true);
            }
        }
        for(int side:{-1,1})
        {
            const Point outward=s.dir.normal()*side;
            const bool sea=coast && side==1;
            const bool fence=!sea && farm && !s.bridge() && !s.tunnel();
            SiteEdges(s,side,[&](Point a,Point b){
                const double length=(b-a).length(),angle=(b-a).heading()*180/Pi;
                beam(a-outward*.75,b-outward*.75,.032,.16,.017,white);
                if(viaduct)
                {
                    beam(a,b,-1.55,.77,2.4,0xdedbd2);
                    beam(a,b,-2.78,.85,.38,0x345263);
                    beam(a,b,.52,.65,1.14,0xedeae1,true);
                    beam(a,b,1.14,.64,.13,0xffb638);
                    if(index%4==0 && length>7 && junction>26)
                    {
                        const Point mast=(a+b)*.5;
                        const double z=Surface(mast,upper);
                        const Point lamp=mast-outward*3;
                        emit(Part{mast.x,mast.y,z+5,.22,.22,10,dark,1});
                        emit(Part{mast.x-outward.x*1.5,mast.y-outward.y*1.5,z+10,
                            .22,3.2,.2,dark,0,angle});
                        emit(Part{lamp.x,lamp.y,z+9.8,1.6,.64,.28,0xffe6a3,0,angle});
                    }
                    return;
                }
                if(sea)
                {
                    beam(a,b,.35,.44,.76,0xcbc9b9,true);
                    beam(a,b,.765,.46,.08,white);
                }
                else
                {
                    if(fence) beam(a,b,.99,.18,.16,wood);
                    beam(a,b,.57,.26,fence?.32:.42,fence?wood:steel,true);
                    if(!fence) beam(a,b,.82,.24,.09,white);
                }
                const int count=int(std::ceil(length/5.8));
                for(int i=0;i<count;++i)
                {
                    const Point p=a+(b-a)*(double(i)/count);
                    const double z=Surface(p,upper);
                    if(!sea) emit(Part{p.x,p.y,z+(fence?.44:.28),.19,.22,fence?1.5:1.18,fence?wood:dark,0,angle});
                    if(i==0) emit(Part{p.x,p.y,z+(sea?.82:(fence?1.11:.88)),.32,sea?.47:.28,.09,0xff7419,0,angle});
                }
            },[&](Point a,Point b) {
                beam(a,b,.088,.27,.217,0x747270,true);
                beam(a,b,.212,.24,.044,0xe69232);
            });
            if(const auto* bay=ServiceAt(s); bay && side==bay->side)
            {
                // Break the old fog line on the approach. Keep signs, shrubs
                // and the tall pines clear of both entrances.
                const double travel=std::abs(bay->Along(centre));
                if(travel>34 && travel<99)
                {
                    const Point stripe=(s.edge(side,false)+s.edge(side,true))*.5-outward*.53;
                    beam(stripe-s.dir*2,stripe+s.dir*2,.045,.17,.018,white);
                }
                continue;
            }
            if(sea || junction<24 || s.bridge() || s.tunnel() || DeckRise(centre)>1) continue;
            // Trees in groups with clearings for longer views.
            const double density=desert?.035:(mountain?.29:(farm?.21:(forest?.92:.6)));
            if(random()<density && std::sin(centre.x/120+centre.y/175)>-.75)
            {
                const int trees=forest?4:2;
                for(int i=0;i<trees;i++)
                {
                    const Point p=centre+outward*(15+i*13+random()*10)+s.dir*(random()-.5)*13;
                    if(Nearest(p).distance<16 || LakeDistance(p)<LakeRadius+18 || RiverDistance(p)<85) continue;
                    tree(p,Ground(p),7+random()*12,forest || mountain || random()<.42);
                }
            }
            if(random()<(desert?.36:.16))
            {
                const Point p=centre+outward*(15+random()*8);
                if(Nearest(p).distance>18)
                    outcrop(p,Ground(p),2+random()*4,desert?0xad5b39:0x6d7b80);
            }
            if(!desert && index%3==0)
            {
                // Low shrubs break up the long banks behind the rail.
                const Point p=centre+outward*(16.6+std::sin(centre.x));
                if(Nearest(p).distance>16)
                {
                    const double z=Ground(p);
                    emit(Part{p.x,p.y,z+.48,3.6,2.3,2.45,0x466e38,3,centre.x,13});
                    const Point q=p+s.dir*1.7;
                    emit(Part{q.x,q.y,Ground(q)+.32,2.1,1.9,1.78,0x6f8e39,3,centre.x});
                }
            }
            if((farm || (x>674 && x<874 && y>635 && y<732)) && index%22==0)
            {
                const Point p=centre+outward*(49+25*random());
                if(Nearest(p).distance>30) barn(p,Ground(p));
            }
            // Chevron boards on tight bends, set beyond the collision rail.
            const double bend=(s.rightJoin-s.leftJoin).dot(s.dir);
            if(index%3==0 && bend*side>.021)
            {
                const Point p=centre+outward*(.5*(s.startWidth+s.endWidth)+.9);
                const double yaw=s.dir.heading()*180/Pi,z=Surface(p,upper);
                emit(Part{p.x,p.y,z+.9,.11,.11,2.1,dark});
                emit(Part{p.x,p.y,z+1.94,.13,1.32,1.25,0x202932,0,yaw});
                for(int sign:{-1,1})
                    emit(Part{p.x,p.y,z+1.94+sign*.22,.16,.73,.22,0xffcd37,0,yaw,0,-sign*side*39.});
            }
        }
    }

    for(const auto& bay:ServiceBays())
    {
        upper=Nearest(bay.origin).main();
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
                beam(a,b,.48,.42,.78,dark,true);
                beam(a,b,.86,.45,.09,steel);
                for(int sign:{-1,1})
                {
                    const auto d=right*(sign*.224);
                    beam(a+d,b+d,.63,.025,.105,i%2 ? white : 0xffaa36);
                    const auto line=right*(sign*.9);
                    beam(a+line,b+line,.05,.2,.022,white);
                }
            }
            const double z=Surface(a,upper);
            emit(Part{a.x,a.y,z+.52,.28,.5,1.05,steel,0,yaw});
            emit(Part{a.x,a.y,z+1.04,.3,.51,.12,0xffad28,0,yaw});
        }
        for(int sign:{-1,1})
        {
            // Painted arrows follow the diverging line into the apron.
            for(double distance:{36.,57.,78.})
            {
                const auto p=bay.At(-sign*distance,bay.edge+6-8*Smooth((distance-36)/50));
                const auto dir=bay.forward*sign+right*(distance==36 ? 0. : .21);
                const auto tip=p+dir*2.5;
                beam(p-dir*2.,tip,.058,.32,.02,0x73ebc2);
                for(int flank:{-1,1})
                    beam(tip,tip-dir*1.65+right*flank,.058,.34,.02,0x73ebc2);
            }
        }
    }

    // Cantilevered lane signs above the two motorway forks. The blue
    // arrow stays on the viaduct, the green one turns onto the loop.
    for(double direction:{-1.,1.})
    {
        const Point post=CityHub+Point{46,SharedDeckHalf}*direction;
        const double z=Surface(post,true);
        emit(Part{post.x,post.y,z+4.8,.37,.37,9.6,dark,1});
        emit(Part{post.x,post.y-12*direction,z+9.35,.36,24.6,.42,steel});
        for(int lane=0;lane<3;++lane)
        {
            const bool turn=lane==0;
            const double y=post.y-direction*(lane+.5)*SharedDeckHalf/3;
            emit(Part{post.x,y,z+8.1,.25,5.25,2.95,white});
            const double front=post.x-.15*direction;
            emit(Part{front,y,z+8.1,.09,5.04,2.76,turn?0x06734du:0x195499u});
            auto stroke=[&](Point a,Point b) {
                emit(Part{front-.065*direction,y+direction*(a.x+b.x)*.5,z+8.1+(a.y+b.y)*.5,
                    .07,.26,(b-a).length()+.13,white,0,0,0,direction*std::atan2(b.x-a.x,b.y-a.y)*180/Pi});
            };
            const Point tip=turn?Point{.92,.84}:Point{0,.94};
            stroke({turn?-.92:0.,-.91},tip);
            stroke(tip,turn?Point{-.24,.84}:Point{-.76,.15});
            stroke(tip,turn?Point{.92,-.32}:Point{.76,.15});
        }
    }
    // Pine groves extend into the valley, beyond the roadside tree line.
    for(int y=466;y<860;y+=9)
    for(int x=175;x<931;x+=9)
    {
        const Point p=MapPosition(x+random()*8,y+random()*8);
        const auto coast=Nearest(p,-1,true);
        if((p-coast.centre).dot(coast.dir.normal())>-55 || Nearest(p).distance<78 ||
            RiverDistance(p)<115 || (x>665 && y>622 && y<744)) continue;
        const double cover=std::sin(x/47.)+std::cos(y/28.)+.6*std::sin((x+y)/16.);
        if(cover<-.55) continue;
        for(int i=0;i<5;++i)
        {
            const Point q=p+Point{random()-.5,random()-.5}*55;
            tree(q,Ground(q),12+random()*15,true);
        }
    }

    // Roadside lamps around the village and the lighthouse approach.
    for(const auto& s:Roads())
    {
        const bool village=s.route==6;
        const bool harbour=s.route==0 && std::abs(s.a.x)<640 && s.a.y>-280;
        if(!village && !harbour) continue;
        if(std::floor(s.a.x/68)==std::floor(s.b.x/68)) continue;
        const Point n=s.dir.normal(),p=s.a-n*(s.startWidth+1.8);
        if(Nearest(p).distance<s.startWidth+1.) continue;
        const double yaw=s.dir.heading()*180/Pi,z=Elevation(s.a);
        emit(Part{p.x,p.y,z+3,.19,.19,8.5,dark,1});
        emit(Part{p.x,p.y,z+.5,.36,.36,2.9,steel,1});
        emit(Part{p.x+n.x,p.y+n.y,z+7.45,.17,2.25,.15,dark,0,yaw,0,-14});
        const Point lamp=p+n*2.35;
        emit(Part{lamp.x,lamp.y,z+7.68,.55,1.28,.22,dark,0,yaw});
        emit(Part{lamp.x,lamp.y,z+7.54,.45,1.16,.08,0xffedba,0,yaw});
    }

    // Low groves in the loop interiors give the piers a sense of scale.
    for(int i=0;i<155;++i)
    {
        const Point group=CityHub+Point{random()-.5,random()-.5}*890;
        if((group-CityHub).length()>427 || Nearest(group).distance<39) continue;
        for(int j=0;j<6;++j)
        {
            const Point p=group+Point{random()-.5,random()-.5}*45;
            if(Nearest(p).distance>20) tree(p,Ground(p)-.4,7+random()*8,false);
        }
    }
    // Leave the roadway and the sight lines between exits clear.
    for(Point centre:{MapPosition(671,138),MapPosition(975,389),MapPosition(956,610),MapPosition(504,256)})
    {
        const double radius=std::min(156.,Nearest(centre).distance-38);
        for(int i=0;i<65;i++)
        {
            const double a=random()*2*Pi;
            const Point p=centre+Point{std::cos(a),std::sin(a)}*(random()*radius);
            tree(p,Ground(p),9+random()*15,true);
        }
    }
    // Coastal landmarks.
    for(Point p:{MapPosition(156,818),MapPosition(217,879),MapPosition(455,889),MapPosition(1344,852)})
        outcrop(p,SeaLevel,24+random()*50,0x60737a);
    auto lighthouse=[&](Point p) {
        const double z=Ground(p);
        emit(Part{p.x,p.y,z+1,17,17,5,0x546570,1});
        for(int i=0;i<5;i++) emit(Part{p.x,p.y,z+6+i*5.,8-i*.4,8-i*.4,5,i%2?0xcc4836u:white,1});
        emit(Part{p.x,p.y,z+29,8,8,1,dark,1});
        emit(Part{p.x,p.y,z+31.5,5,5,4,0xffd278,1});
        emit(Part{p.x,p.y,z+35,7,7,3,0xb63f2b,2});
    };
    lighthouse(MapPosition(727,756));
    lighthouse(MapPosition(1388,735));
    for(int i=0;i<5;i++)
    {
        const Point p=MapPosition(1150.+11*i,577.+i*3);
        if(Nearest(p).distance<55) continue;
        const double z=Ground(p);
        emit(Part{p.x,p.y,z+32,3,3,68,white,1});
        for(int j=0;j<3;j++)
        {
            const double a=i+2*Pi*j/3;
            emit(Part{p.x-2,p.y+std::cos(a)*13,z+65+std::sin(a)*13,1.2,27,2.1,white,0,0,0,-a*180/Pi});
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
