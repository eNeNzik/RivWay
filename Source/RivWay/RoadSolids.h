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
    const auto& bank=EdgeOf(s,side);
    const Point left=MarginEdge(s,side,false),right=MarginEdge(s,side,true);
    const Point road=right-left;
    auto climb=[&](double t) {
        const double z=bank.Bed(t,0.);
        return Limit((Lip-z)/(bank.Bed(t,.81)-z),0.,1.);
    };
    const double lo=climb(0.),hi=climb(1.);
    const Point u=left+s.leftJoin*(side*.81*lo),v=right+s.rightJoin*(side*.81*hi);
    const Point seam=left+(right+s.rightJoin*(side*.81)-left)*hi;
    auto t=[&](Point p) { return (p-left).dot(road)/road.dot(road); };
    const double start=std::max(0.,t(a)),end=std::min(1.,t(b));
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
        emit(Solid{(first+last)*.5+axis.normal()*(.139*side),axis,length*.5,.139,.32,s.main(),PartKind::Bank});
    };
    piece(u,seam,0,hi);
    piece(seam,v,hi,1.);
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
    // The prefabs overlap by 4.6 cm at the ends of a ten-metre bay.
    emit(Solid{mid+n*((size.front+size.back)*.5),f,length*.5046,
               (size.back-size.front)*.5,size.height,s.main(),metal ? PartKind::Rail : PartKind::Wall});
    if(verge.kind==Margin::Kind::Coast)
        for(int j=-1;j<=1;++j)
            emit(Solid{mid+f*(length*.325*j),f,length*.02545,.316,.905,s.main(),PartKind::Wall});
    RailEnds(s,side,a,b,[&](Point p,Point inward) {
        emit(Solid{p-inward*.337,inward,.154,.221,.945,s.main(),PartKind::End});
    });
}
template<class Emit>
void Borders(const Segment& s,int side,Emit emit)
{
    SiteEdges(s,side,[&](Point a,Point b) {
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
    const double run=ServiceBay::Divider-ServiceBay::Drums;
    // Real space between the end of the divider and the two approach
    // lines. A side-centred guard does not extend across either mouth.
    emit(Solid{bay.Fence(0),f,run+.07,.2365,.905,upper,PartKind::Divider});
    for(int i=-4;i<=4;++i)
        emit(Solid{bay.Fence(i*ServiceBay::Divider/5.),f,.15,.255,1.10,upper,PartKind::Divider});
    for(int side:{-1,1})
    {
        const double x=(ServiceBay::Divider-ServiceBay::DrumOffset)*side;
        for(int j=-1;j<=1;++j)
            emit(Solid{bay.Fence(x+.554*j),f,.267,.267,1.105,upper,PartKind::Barrel});
        // Local sockets of SM_Fuel. The canopy is five metres above
        // the through lane. Its footprint must never block that lane.
        const auto p=bay.Pump()+n*(5.157*side);
        emit(Solid{p,f,8.30,.4295,.31,upper,PartKind::Island});
        for(int end:{-1,1})
        {
            emit(Solid{p+f*(6.771*end),f,.37,.275,4.11,upper,PartKind::Column});
            const auto pump=p+f*(3.432*end);
            emit(Solid{pump,f,.81,.358,2.53,upper,PartKind::Pump});
            for(int k:{-1,1})
                emit(Solid{pump+f*(1.51*k),f,.11,.11,1.06,upper,PartKind::Post});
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
