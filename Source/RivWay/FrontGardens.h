#pragma once
#include "IslandPlants.h"

namespace RivWay::Gardens
{
// The terrain mesh lies below the shoulder. A path may be raised by
// metres relative to it but only centimetres above the visible roadside.
inline double PathLevel(Point p)
{
    const auto hit=Nearest(p);
    const auto& s=*hit.segment;
    if(!OuterSlope::Drawn(s)) return Ground(p);
    const int side=(p-hit.centre).dot(s.dir.normal())>0 ? 1 : -1;
    const double offset=hit.distance-hit.halfWidth-MarginAt(hit,p);
    if(offset<=3.5) return std::max(Ground(p),BankSurface(s,side,p).height);
    if(offset>26.) return Ground(p);
    // Points on the outside of a bend can project to the shared
    // centreline vertex of two panels. Pick by the mitered cross
    // section too, otherwise a sample can pass between the two toes.
    double bed=Botany::FillBed(OuterSlope(s,side),p);
    const auto& pieces=Roads();
    const int slot=int(&s-pieces.data());
    for(int step:{-1,1})
    {
        const double across=step<0 ? (p-s.a).dot(s.leftJoin.normal()) : -(p-s.b).dot(s.rightJoin.normal());
        const int next=slot+step;
        if(across<-.001 || next<0 || next>=int(pieces.size())) continue;
        const auto& neighbor=pieces[next];
        if(neighbor.route==s.route && OuterSlope::Drawn(neighbor))
            bed=std::max(bed,Botany::FillBed(OuterSlope(neighbor,side),p));
    }
    return bed;
}

// A bed follows one street edge. Reuse its triangulated fill for all
// samples in that bay. Follow the adjacent panel if a root crosses a join.
struct PlotBed
{
    const Segment& road;
    const OuterSlope fill;
    explicit PlotBed(const TownPlan::Frontage& gate)
        : road(Roads()[gate.link/2]),fill(road,gate.link%2 ? 1 : -1) {}

    double operator()(Point p) const
    {
        if((p-road.a).dot(road.leftJoin.normal())>0. || (p-road.b).dot(road.rightJoin.normal())<0.)
            return PathLevel(p);
        return Botany::FillBed(fill,p);
    }
};

template<class Emit> void Fronts(const LayoutSettings& layout,Emit& emit)
{
    using enum Prefab;
    if(layout.density<=0.) return;
    const auto& town=TownPlan::Settlements();
    const auto& mask=GroundPlans::Map();
    size_t index=0;
    for(const auto& path:town.Details())
    {
        const bool farm=path.model==YardLane;
        if(!farm && path.model!=Walkway) continue;
        const auto& gate=town.Entrances()[index++];
        const auto outward=gate.across;
        const auto in=outward.normal();
        const double run=2.*(path.position-gate.toe).length();
        const auto& zone=Botany::Zone(path.position);
        const bool desert=zone.canopy<.1;
        const PlotBed soil(gate);
        Scatter r(layout.seed+3151u,unsigned(gate.link));
        const auto bush=desert || farm ? r.choose(zone.shrubs) :
                        r.choose({Boxwood,Spirea,RockRose,JuniperBush});
        const auto bloom=r.choose(zone.flowers);
        const auto herb=r.choose(zone.grasses);
        // Plant in drifts. Rural paths have longer breaks, different
        // flowers and fewer tended borders than the terraces in town.
        for(int side:{-1,1})
        {
            const double spacing=r.between(1.58,2.27)*(farm ? 1.33 : 1.);
            const double phase=r.noise()*2.*Pi;
            const double end=run-r.between(.69,1.34);
            auto sprout=[&](Prefab type,double t,double offset,double width,double size) {
                const double yaw=r.noise()*2.*Pi;
                if(r.noise()>layout.density || t<.64 || t>run-.36) return;
                const Point q=gate.toe+in*t+outward*(side*(gate.innerWidth+offset));
                const double crown=Botany::CrownSpread(type)*width;
                if(mask.Covers(q,crown+.082) || WithinSite(q,crown+1.8) || Civic::District().Occupied(q,crown) ||
                   Rural::Occupied(q,crown) || Wayside::Occupied(q,crown)) return;
                const auto road=Nearest(q);
                if(road.distance<road.halfWidth+MarginAt(road,q)+3.73+crown ||
                   road.segment->tunnel() || !OuterSlope::Drawn(*road.segment)) return;
                // A second street can share this cut at a fork. Leave
                // the overlap to the verge scatter on the actual road.
                if(road.segment->route!=soil.road.route ||
                   Nearest(q,soil.road.route).distance<road.distance+2.*crown+.24) return;
                Placement p{type,q,0.,yaw,{},width,width,size,path.anchor,path.base};
                PlantScale(p);
                if(Botany::Fit(p,soil))
                {
                    p.base=path.base;
                    emit(p);
                }
            };
            for(double t=r.between(.86,1.79);t<end;t+=spacing)
            {
                const double curve=.5+.5*std::sin(phase+t*.93);
                if(r.noise()<.14+(farm ? .19 : .061)*curve) continue;
                const auto type=r.noise()<.71 ? bush : r.choose(zone.shrubs);
                const double w=r.between(.53,.77);
                const double offset=.29+Botany::CrownSpread(type)*w+.31*curve;
                sprout(type,t,offset,w,.76+.28*curve);
                const double tuft=.45+.17*curve;
                sprout(herb,t+.68,offset+.44,tuft,.67+.29*curve);
                if(r.noise()<.68 && !desert)
                {
                    sprout(bloom,t-.64,offset+.31,.55,.88);
                    sprout(bloom,t-.25,offset+.92,.47,.72);
                }
            }
        }
    }
}
}
