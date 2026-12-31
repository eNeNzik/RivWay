#pragma once
#include "RoadEdges.h"
#include "VehicleHull.h"

// Physical surfaces, in metres. Each span has two real ends. A gap in a
// railing, an intersection, and the drive-through lane contain no spans.
namespace RivWay::RoadsideContact
{
enum class PartKind { Rail,End,Wall,Bank,Curb,Divider,Barrel,Island,Column,Pump,Post };
struct Solid
{
    Point middle,axis;
    double length,width,height; // Half-extents in plan, full height above road.
    bool upper;
    PartKind kind;
    // Placement of the pressed steel sheet. A fitted span can bridge
    // changes of grade, so sampling the pavement under a scratch would
    // make the mark float off the beam on the outside of a bend.
    float beamDatum=0.f,beamGrade=0.f;
    bool Round() const { return kind==PartKind::Barrel || kind==PartKind::Post; }
    double Radius(Point n) const
    {
        if(Round()) return width;
        return length*std::abs(axis.dot(n))+width*std::abs(axis.normal().dot(n));
    }
    Point First() const { return middle-axis*length; }
    Point Last() const { return middle+axis*length; }
};

struct Section { double front,back,height; };
constexpr Section CrossSection(Margin::Kind kind)
{
    // Local Y bounds from roadframes.py, measured at the contacting face.
    using enum Margin::Kind;
    switch(kind)
    {
    case Steel:    return {-.132,.112,.836};
    case Bore:     return {-.162,.224,.836};
    case Parapet:  return {-.288,.335,1.196};
    case Coast:    return {-.263,.263,.816};
    case Timber:   return {-.084,.076,1.028};
    case Walk:     return {-.047,.493,.671};
    case Stone:    return {-.233,.509,.974};
    default:       return {};
    }
}

// The front lip of the undertray sits around 13 cm above the tyres.
// Intersect its plane with the actual A0-B1 diagonal of the bank mesh.
// A high cliff meets the bumper nearer the road than a grassy bank does.
constexpr double Lip=.132;
template<class Emit>
void BankContour(const Segment& s,int side,Point a,Point b,Emit emit)
{
    const BankStrip strip(s,side);
    const Point road=strip.b-strip.a;
    const double length2=road.dot(road);
    if(length2<1.e-8) return;
    auto at=[&](Point p) { return (p-strip.a).dot(road)/length2; };
    const double start=std::max(0.,at(a)),end=std::min(1.,at(b));
    auto piece=[&](Point p,Point q,double low,double high)
    {
        if(end<=low || start>=high || high-low<1.e-6) return;
        const auto first=p+(q-p)*Limit((start-low)/(high-low),0.,1.);
        const auto last=p+(q-p)*Limit((end-low)/(high-low),0.,1.);
        const auto diff=last-first;
        const double length=diff.length();
        if(length<.001) return;
        const auto axis=diff*(1./length);
        // All of the thickness lies within the soil.
        emit(Solid{(first+last)*.5+axis.normal()*(.139*side),axis*side,length*.5,.139,.32,s.main(),PartKind::Bank});
    };
    strip.Each([&](int index,const BankStrip::Section& left,const BankStrip::Section& right) {
        // Every band uses the left-low to right-high diagonal. A rounded
        // toe may put the lip on different bands at the ends of one cell.
        // Clip both triangles against the bumper plane. Keep longitudinal
        // coordinates so a junction can trim the same contour in plan.
        struct Crossing { Point p; double u; };
        using Node=BankStrip::Node;
        auto triangle=[&](Node a0,Node b1,Node corner,double u)
        {
            Crossing hits[2];
            int count=0;
            auto edge=[&](Node l,Node r,double x,double y)
            {
                if((l.rise<Lip)==(r.rise<Lip)) return;
                const double f=(Lip-l.rise)/(r.rise-l.rise);
                hits[count++]={l.p+(r.p-l.p)*f,(index+x+(y-x)*f)/strip.count};
            };
            edge(a0,b1,0.,1.);
            edge(b1,corner,1.,u);
            edge(corner,a0,u,0.);
            if(count!=2) return;
            if(hits[0].u>hits[1].u) std::swap(hits[0],hits[1]);
            piece(hits[0].p,hits[1].p,hits[0].u,hits[1].u);
        };
        for(int k=0;k<BankStrip::Steps;++k)
        {
            const auto a0=left.row[k],a1=left.row[k+1],b0=right.row[k],b1=right.row[k+1];
            if(a0.rise>=Lip && b0.rise>=Lip) break;
            if(a1.rise<Lip && b1.rise<Lip) continue;
            triangle(a0,b1,a1,0.);
            triangle(a0,b1,b0,1.);
        }
    });
}

template<class Emit>
void Spans(const Segment& s,int side,Point a,Point b,Emit emit)
{
    const auto length=(b-a).length();
    if(length<.025) return;
    const auto& verge=EdgeOf(s,side);
    if(verge.Natural()) { BankContour(s,side,a,b,emit); return; }
    const auto f=(b-a)*(side/length),n=f.normal(),mid=(a+b)*.5;
    const auto size=CrossSection(verge.kind);
    const bool metal=verge.kind==Margin::Kind::Steel || verge.kind==Margin::Kind::Bore;
    // Project the ends of each sloping plank or coping into plan. They
    // rotate around 62.5 cm, at the height of a front bumper. Preserve the
    // exposed end profiles rather than extruding a barrier into a junction.
    const double za=BorderHeight(s,side,a),dz=BorderHeight(s,side,b)-za;
    const double tilt=std::abs(dz)/std::hypot(length,dz);
    if(const auto* gate=TownPlan::Settlements().Access(s,side); gate && gate->Split(a,b))
    {
        // Keep the contact at the front of the continuous rail. The
        // posts are wider, so use two short returns at their real depths.
        const double post=gate->model==Prefab::YardBarrier ? .246 : .317;
        emit(Solid{mid+n*.018,f,length*.5,.084,1.153,s.main(),PartKind::Wall});
        for(double sign:{-1.,1.})
        {
            const bool cabinet=sign<0. && gate->model==Prefab::YardBarrier;
            const double w=cabinet ? .503 : post;
            const double back=cabinet ? .378 : gate->model==Prefab::YardBarrier ? .153 : .273;
            emit(Solid{mid+f*(sign*(length-w)*.5)+n*((back-.068)*.5),f,
                       w*.5,(back+.068)*.5,1.364,s.main(),PartKind::Wall});
        }
        return;
    }
    const double reach=verge.kind==Margin::Kind::Timber ? .5073 :
        verge.kind==Margin::Kind::Stone || verge.kind==Margin::Kind::Coast ? .5057 : metal ? .5046 : .502;
    const double range=metal ? .235 : verge.kind==Margin::Kind::Timber ? .41 :
        verge.kind==Margin::Kind::Walk ? .133 : .424;
    if(verge.kind==Margin::Kind::Parapet)
    {
        // The foot of the cast barrier reaches further toward the road
        // than its crown. A sloped span projects each at a different end.
        const double pitch=side*dz/std::hypot(length,dz);
        auto ledge=[&](double low,double top,double front,double back,double half) {
            const double middle=(low+top)*.5;
            emit(Solid{mid+n*((front+back)*.5)+f*((.625-middle)*pitch),f,
                length*half+(top-low)*.5*tilt,(back-front)*.5,top,s.main(),PartKind::Wall});
        };
        ledge(.07,.396,-.304,.360,.5046);
        ledge(.396,.853,-.226,.302,.5046);
        ledge(.853,1.196,-.138,.266,.5064);
        return;
    }
    emit(Solid{mid+n*((size.front+size.back)*.5),f,length*reach+range*tilt,
               (size.back-size.front)*.5,size.height,s.main(),metal ? PartKind::Rail : PartKind::Wall,
               float(za+.5*dz),float(side*dz/length)});
    if(verge.kind==Margin::Kind::Coast && length>=FullPanelSpan)
        for(int j=-1;j<=1;++j)
            emit(Solid{mid+f*(length*.325*j),f,length*.02545,.316,.905,s.main(),PartKind::Wall});
    RailEnds(s,side,a,b,[&](Point p,Point inward) {
        emit(Solid{p-inward*.337,inward,.154,.221,.945,s.main(),PartKind::End});
        // The folded steel housing continues behind the bright end plate.
        emit(Solid{p+inward*.149,inward,.390,.156,.877,s.main(),PartKind::End});
    });
}
template<class Emit>
void Borders(const Segment& s,int side,Emit emit)
{
    BorderEdges(s,side,[&](Point a,Point b) {
        Spans(s,side,a,b,emit);
    },[&](Point a,Point b) {
        const double len=(b-a).length();
        if(len<.00001) return;
        emit(Solid{(a+b)*.5,(b-a)*(1./len),.5*len+.07,.135,.234,s.main(),PartKind::Curb});
    });
}

template<class Emit>
void Forecourt(const ServiceBay& bay,Emit emit)
{
    const Point f=bay.forward,n=f.normal();
    const bool upper=Nearest(bay.origin).main();
    // Same orthonormal X/Z frame as the actual facility. Sloping an
    // entire island moves its plinth, dispenser and canopy post by
    // different amounts. Resolve each at its own height in that frame.
    const auto frame=bay.PumpFrame(upper);
    const auto up=frame.up,across=frame.across;
    auto box=[&](double x,double y,double z,double length,double width,double reach,double height,PartKind kind) {
        // A long box projected on two slopes has empty corners. Subdivide
        // until the shorter diagonal displacement is at most 2.1 cm.
        const double skew=std::min(std::abs(up.dot(f)),std::abs(up.dot(n)));
        const int split=std::max(1,int(std::ceil(reach*skew/.021)));
        const double band=reach/split;
        for(int j=0;j<split;++j)
            emit(Solid{frame.Map(x,y,z-reach+(2*j+1)*band),f,
                length*frame.scale+std::abs(across.dot(f))*width+std::abs(up.dot(f))*band,
                width*across.dot(n)+std::abs(up.dot(n))*band,height,upper,kind});
    };
    const double run=ServiceBay::Divider-ServiceBay::Drums;
    // Real space between the end of the divider and the two approach
    // lines. A side-centred guard does not extend across either mouth.
    emit(Solid{bay.Fence(0),f,run+.07,.2365,.905,upper,PartKind::Divider});
    for(int i=-4;i<=4;++i)
        emit(Solid{bay.Fence(i*ServiceBay::Divider/5.),f,.15,.255,1.10,upper,PartKind::Divider});
    for(int side:{-1,1})
    {
        const double tip=(ServiceBay::Divider-ServiceBay::DrumOffset)*side;
        for(int j=-1;j<=1;++j)
            emit(Solid{bay.Fence(tip+.554*j),f,.267,.267,1.105,upper,PartKind::Barrel});
        // Local sockets of SM_Fuel. The canopy is five metres above
        // the through lane. Its footprint must never block that lane.
        const double y=ServiceBay::IslandOffset*side;
        box(0,ServiceBay::PlinthAxis*side,.126,ServiceBay::PlinthLength,ServiceBay::PlinthRadius,.184,.31,PartKind::Island);
        for(int end:{-1,1})
        {
            box(6.771*end,y,1.062,.3695,.275,.793,4.11,PartKind::Column);
            const double x=3.432*end;
            // The lower casing, screen and two hose sockets on the
            // forecourt face each have distinct projected footprints.
            box(x,y+.052*side,.472,.81,.357,.235,.707,PartKind::Pump);
            box(x,y+.052*side,1.274,.747,.3185,.668,2.53,PartKind::Pump);
            box(x,y-.297*side,1.772,.634,.054,.149,2.05,PartKind::Pump);
            for(double edge:{-.693,.693})
                box(x+edge,y-.312*side,1.74,.083,.0995,.269,1.99,PartKind::Pump);
            for(int k:{-1,1})
                emit(Solid{frame.Map(x+1.51*k,y,.55),f,.11,.11,1.06,upper,PartKind::Post});
        }
    }
}

inline Solid Corner(const Intersection::Seam& joint)
{
    const auto delta=joint.b-joint.a;
    const auto length=delta.length();
    const auto axis=delta*(1./length);
    const auto section=CrossSection(joint.bridge ? Margin::Kind::Parapet : Margin::Kind::Steel);
    return {(joint.a+joint.b)*.5+axis.normal()*((section.front+section.back)*.5),
            axis,length*.5046,(section.back-section.front)*.5,section.height,joint.main,PartKind::Wall};
}

template<class Emit> void Survey(Emit emit)
{
    for(const auto& s:Roads())
        for(int side:{-1,1}) Borders(s,side,emit);
    for(const auto& joint:Intersection::Layout().links) emit(Corner(joint));
    for(const auto& bay:ServiceBays()) Forecourt(bay,emit);
}
}
