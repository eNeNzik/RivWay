#pragma once
#include "Terrain.h"
#include "IslandTowns.h"
#include "TownZones.h"
#include <array>

namespace RivWay::Margin
{
// Metres beyond the pavement. A verge ends at the first hard object (a
// barrier, a curb, or the foot of a raised bank). Contact, shoulder mesh,
// rocks, street furniture and plants read the same two endpoints.
enum class Kind { Steel,Parapet,Bore,Coast,Timber,Walk,Stone,Slope,Cliff,Brush,Count };
struct Profile
{
    Kind kind=Kind::Steel;
    double start=0,end=0;
    double riseA=0,riseB=0;
    double Run(double t) const { return start+(end-start)*t; }
    double Rise(double t) const { return riseA+(riseB-riseA)*t; }
    bool Natural() const { return kind==Kind::Slope || kind==Kind::Cliff || kind==Kind::Brush; }
    bool Loose() const { return start>0 || end>0; }
    bool Raised() const { return riseA>0 || riseB>0; }
    // At the crest the slope of the lift tends to zero, joining the
    // crossfall of the fill. Keep the toe within a quarter metre of an
    // approaching bumper, including at a taper into a safety barrier.
    double Bed(double t,double distance) const
    {
        const double d=std::max(0.,distance);
        const double v=std::max(0.,1.-d/3.5);
        const double rise=Rise(t);
        const double bank=-.045-.505*d/3.5+1.14*(1.-v*v*v)*rise;
        if(rise<=0. || d>=.361) return bank;
        // Start tangent to the loose gravel. The eased foot joins the
        // original incline with zero derivative of the correction.
        const double length=.207+.154*Smooth((rise-1.)/1.5);
        const double q=std::max(0.,1.-d/length);
        const double change=(3.*1.14*rise-.505)/3.5+.019;
        return bank-change*d*q*q;
    }
    double Height(double t,double distance) const
    {
        if(kind==Kind::Walk && distance<3.25) return .196;
        return Bed(t,distance);
    }
};
struct Target
{
    Kind kind;
    double room=0,rise=0;
};
inline double Curvature(const Segment& s,int side)
{
    return (s.rightJoin-s.leftJoin).dot(s.dir)*side/std::max(s.length,.1);
}
// Keep even the furthest tyre and the planting strip on the graded
// platform. A field or dune never consumes an existing front yard.
inline double ClearWidth(const Segment& s,int side,double metres)
{
    const double half=std::max(s.startWidth,s.endWidth);
    const double room=std::min(metres,RecoveryDistance-3.5-half);
    const Point edge=(s.edge(side,true)+s.edge(side,false))*.5;
    const double reach=room*.5;
    const Point middle=edge+s.dir.normal()*(side*reach);
    const double margin=std::hypot(reach,s.length*.55)+2.2;
    if(TownPlan::Settlements().Occupied(middle,margin) || WithinSite(middle,margin)) return 0.;
    return room;
}
inline Target Choose(const Segment& s,Point p,int side,double separation,bool reserved)
{
    using enum Kind;
    const Point toward=s.dir.normal()*side;
    const auto [x,y]=Plan(p);
    const bool shore=!s.route && side==1;
    if(s.bridge()) return {Parapet};
    if(s.tunnel()) return {Bore};
    if(shore) return {Coast};
    const bool town=TownPlan::BuiltUp(p);
    if(reserved || s.carriageway() || s.kind==RoadKind::Ramp || s.kind==RoadKind::Circle)
        return {Steel};
    const auto beyond=p+toward*52.;
    const double bend=Curvature(s,side);
    const double gradient=(Elevation(beyond)-Elevation(p))/52.;
    const bool pass=s.kind==RoadKind::Pass;
    const bool steep=gradient<-.12;
    const bool water=(RiverDistance(beyond)<71 || LakeDistance(beyond)<LakeRadius+32);
    const bool outside=std::abs(bend)>.00174 && bend>0;
    const bool drop=(water || steep || (pass && gradient<-.025) || (outside && gradient<-.035));
    // Extend the recovery area on the outside of a turn, easing back
    // towards full-width straights. Narrow streets, overpasses and
    // junctions retain their surveyed footprint.
    if(bend>.0017 && separation>52. && !town)
    {
        const double width=1.14+3.38*Smooth((bend-.0017)/.0056);
        return {Steel,ClearWidth(s,side,width)};
    }
    if(drop || bend>.0054 || separation<29.) return {Steel};
    if(town) return {Walk};
    // Use a coherent field over many road pieces. Favour the uphill face
    // on a contour and retain long views over the other side of the valley.
    const double grain=Relief::Noise(p*(1./231.)+Point{side*13.,19.});
    const double zone=Relief::Noise(beyond*(1./492.)+Point{31.,side*51.});
    const bool highland=(x<572 && y<552) || (x<993 && y<416);
    const bool canyon=x>521 && x<941 && y<408;
    const bool farm=(x>986 && y>440) || (x>199 && x<680 && y>648);
    const double shoulder=2.58+.47*grain+.182*zone;
    if(outside && (s.main() || grain<.16)) return {Steel};
    if(separation<50.) return {grain<0 ? Steel : Stone};
    if(!pass && separation>69. && std::abs(bend)<.0039 && gradient>-.079 && gradient<.102)
    {
        // Wide, gently rolling sand and dirt run-outs. The far boundary
        // is a planted mound, a rocky bank or the actual paddock fence.
        const Ecology::Climate soil(p);
        const auto* area=TownPlan::Neighbourhood(p);
        const bool fields=soil.crops>.53 || (area && (area->kind==TownPlan::Kind::Vineyard ||
                                                      area->kind==TownPlan::Kind::Fields));
        const bool sand=soil.arid>.52 && (soil.dunes>.34 || zone>-.012);
        if(sand || fields)
        {
            const double width=ClearWidth(s,side,(sand ? 14.6 : 12.45)+3.15*grain+1.55*zone);
            if(width>0.)
            {
                if(!sand && zone>.055) return {Timber,width};
                return {sand || grain<-.18 ? Slope : Brush,width,1.26+.18*zone+.19*grain};
            }
        }
    }
    if((pass && gradient>=-.016) || gradient>.127 ||
       (highland && gradient>.021 && zone>-.439) ||
       (canyon && gradient>.005 && grain>-.28))
        return {Cliff,shoulder-.42,1.81+.31*grain};
    if(farm && zone>.114) return {Timber,.89};
    if(gradient>.038 || (zone>.09 && grain<.514))
        return {Slope,shoulder,1.253+.327*grain};
    if(grain<-.437 || (outside && grain<.264))
        return {zone>.038 || highland ? Stone : Steel};
    if(gradient<-.057 && zone<-.21) return {Steel};
    if(grain>.21 && !canyon) return {Brush,shoulder-.19,1.071+.237*zone};
    if(gradient<-.019 && zone<-.002) return {Stone,.76};
    return {Slope,shoulder,1.218+.337*zone};
}

using Row=std::array<Profile,2>;
using TargetRow=std::array<Target,2>;
template<class Reserved> std::vector<Row> Survey(Reserved reserved)
{
    const auto& roads=Roads();
    std::vector<Row> profiles(roads.size());
    std::vector<TargetRow> desired(roads.size());
    for(size_t i=0;i<roads.size();++i)
    {
        const auto& s=roads[i];
        const Point p=(s.a+s.b)*.5;
        const double dist=Nearest(p,s.route).distance;
        const bool entry=reserved(s);
        for(int k=0;k<2;++k)
        {
            const int side=2*k-1;
            auto aim=Choose(s,p,side,dist,entry);
            // Keep the ramp and its shared endpoints free of high banks.
            const auto& lots=TownPlan::Settlements();
            if(!s.bridge() && !s.tunnel() && !entry)
            {
                const auto* gate=lots.Access(s,side);
                auto neighbour=[&](size_t j) {
                    return j<roads.size() && roads[j].route==s.route && lots.Access(roads[j],side);
                };
                if(gate || neighbour(i-1) || neighbour(i+1))
                {
                    if(gate) aim.room=0.;
                    if(gate && TownPlan::BuiltUp(p)) aim={Kind::Walk};
                    else if(aim.rise>0. || aim.kind==Kind::Brush || aim.kind==Kind::Slope || aim.kind==Kind::Cliff)
                        aim={Kind::Timber,aim.room};
                }
            }
            desired[i][k]=aim;
            profiles[i][k].kind=aim.kind;
        }
    }
    // Match both ends, also at the last -> first joint of a closed ring.
    // Limit widening to 12 cm per metre. A car cannot hit a square end
    // when a gravel strip narrows to a bridge wall or a station approach.
    for(size_t first=0;first<roads.size();)
    {
        size_t end=first+1;
        while(end<roads.size() && roads[end].route==roads[first].route) ++end;
        const bool loop=(roads[first].a-roads[end-1].b).length()<.001;
        for(int k=0;k<2;++k)
        {
            for(size_t i=first;i<end;++i)
            {
                if(i==first && !loop) continue;
                const size_t j=i==first ? end-1 : i-1;
                const auto prior=desired[j][k],next=desired[i][k];
                profiles[j][k].end=profiles[i][k].start=std::min(prior.room,next.room);
                const auto v=roads[i].a+roads[i].leftJoin*(k ? 14. : -14.);
                const double change=.991+.429*Relief::Noise(v*(1./21.34))+.187*Relief::Noise(v*(1./8.781));
                profiles[j][k].riseB=profiles[i][k].riseA=std::min(prior.rise,next.rise)*Limit(change,.683,1.36);
            }
            for(int pass=0;pass<(loop ? 2 : 1);++pass)
            {
                for(size_t i=first;i<end;++i)
                {
                    auto& v=profiles[i][k];
                    v.end=std::min(v.end,v.start+roads[i].length*.12);
                    if(i+1<end || loop) profiles[i+1==end ? first : i+1][k].start=v.end;
                }
                for(size_t i=end;i>first;)
                {
                    --i;
                    auto& v=profiles[i][k];
                    v.start=std::min(v.start,v.end+roads[i].length*.12);
                    if(i>first || loop) profiles[i==first ? end-1 : i-1][k].end=v.start;
                }
            }
            // A short symmetric filter rounds the start and finish of
            // each widening. Clip to the original envelope, leaving all
            // constrained joints exactly on their surveyed line.
            for(int pass=0;pass<3;++pass)
            {
                double prev=loop ? profiles[end-1][k].start : 0.;
                const double head=profiles[first][k].start;
                for(size_t i=first;i<end;++i)
                {
                    auto& v=profiles[i][k];
                    const size_t j=i==first ? end-1 : i-1;
                    const double u=roads[j].length/(roads[j].length+roads[i].length);
                    const double next=i+1==end && loop ? head : v.end;
                    const double filtered=.5*v.start+.5*(prev+u*(next-prev));
                    prev=v.start;
                    v.start=std::min(v.start,filtered);
                    if(i!=first || loop) profiles[j][k].end=v.start;
                }
            }
        }
        first=end;
    }
    // Do not leave an isolated, flat 10 m strip with an invisible edge
    // when both neighbours require a closed barrier at the fog line.
    for(auto& row:profiles) for(auto& p:row)
        if(p.Natural() && p.Rise(.5)<.25) p.kind=Kind::Stone;
    // Keep a real cross-section where an embankment meets a guard.
    // A taper to bare earth would leave the gap between two rail ends
    // entirely open. Share the end elevation with the adjacent soil mesh.
    for(size_t i=0;i<roads.size();++i)
    for(int side:{0,1})
    {
        auto& rim=profiles[i][side];
        if(!rim.Natural()) continue;
        rim.riseA=std::max(rim.riseA,1.025);
        rim.riseB=std::max(rim.riseB,1.025);
        if(i>0 && roads[i-1].route==roads[i].route) profiles[i-1][side].riseB=rim.riseA;
        if(i+1<roads.size() && roads[i+1].route==roads[i].route) profiles[i+1][side].riseA=rim.riseB;
    }
    for(size_t first=0;first<roads.size();)
    {
        size_t end=first+1;
        while(end<roads.size() && roads[end].route==roads[first].route) ++end;
        if((roads[first].a-roads[end-1].b).length()<.001)
            for(int side:{0,1})
            {
                auto& start=profiles[first][side].riseA;
                auto& last=profiles[end-1][side].riseB;
                start=last=std::max(start,last);
            }
        first=end;
    }
    return profiles;
}
}
