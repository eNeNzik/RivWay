#pragma once
#include "ForestZone.h"

namespace RivWay::FirStand
{
inline bool Belt(Point p)
{
    const Ecology::Climate c(p);
    return c.peaks>.49 || (c.timber>.478 && c.arid<.48);
}

// Families can straddle the biome edge. Resolve the climate at the actual
// stem (including waterline trees and seedlings), before using the crown
// radius for road clearances. Avoid consuming any extra scatter samples.
inline Prefab Species(Point p,Prefab choice)
{
    using enum Prefab;
    if(choice<=Cypress || choice>Palm) return choice;
    const Ecology::Climate c(p);
    if(c.peaks<=.08 && (c.timber<=.083 || c.arid>=.916)) return choice;
    switch(choice)
    {
        case Oak: return Pine;
        case Birch: return Larch;
        case Maple: return Spruce;
        case Aspen: return Fir;
        case Beech: return c.peaks>.21 ? Spruce : Redwood;
        case Willow: return Cedar;
        case Alder: return Juniper;
        default: return Pine;
    }
}

// A 16 m parcel has four candidate trees in staggered loose rows. The
// widest spacing is reserved for mature specimens on every setting.
// Extra saplings and intermediate trees are part of the high ground cover.
template<class Emit> void Grove(Point centre,const LayoutSettings& settings,bool detail,Emit&& emit)
{
    if(settings.density<=0. || centre.x>430.) return;
    const Ecology::Climate c(centre);
    const double range=std::max(c.peaks,c.timber*(1.-c.arid));
    if(range<.085) return;
    const auto middle=SampleGround(centre);
    if(middle.height>1061. || middle.height<SeaLevel-6. || middle.grade.dot(middle.grade)>2.21) return;
    const auto road=Nearest(centre);
    const double grade=middle.grade.length();
    // Multi-scale gaps, with an irregular tree line above exposed scree.
    const double dapple=Relief::Noise(centre*(1./38.)+Point{.86,19.5});
    const double shelter=Relief::Noise(centre*(1./147.)+Point{-8.5,6.1});
    const double open=Relief::Noise(centre*(1./79.)+Point{42.3,-12.14});
    const double summit=1031.+42.*shelter-28.*open;
    const double cover=Smooth(.621+.543*dapple+.367*shelter-.277*open);
    const double curtain=Smooth((104.-road.distance)/62.);
    const double forest=.438+.423*cover+.136*curtain;
    const double coast=Smooth((middle.height-SeaLevel-.51)/9.);
    const double high=1.-.64*Smooth((middle.height-summit+123.)/124.);
    const double crags=1.-.48*Smooth((grade-.617)/.545);
    const double chance=settings.density*Smooth((range-.085)/.792)*high*crags*forest*coast;
    if(chance<.001) return;
    const int px=int(centre.x/Grid+640.),py=int(centre.y/Grid+640.);
    const unsigned parcel=unsigned(px+py*1280);
    Scatter salt(settings.seed+145499u,parcel);
    const int principal=int(salt.noise()*4.);
    const double warmer=Relief::Noise(centre*(1./176.)+Point{78.,6.});
    using enum Prefab;
    for(int k=0;k<4;++k)
    {
        if((k!=principal)!=detail) continue;
        Scatter r(11957u+settings.seed,parcel*4u+unsigned(k));
        if(r.noise()>chance*(detail ? .932 : 1.133)) continue;
        const auto q=centre+Point{(k&1 ? 4. : -4.)+r.between(-2.74,2.74),
                                  (k&2 ? 4. : -4.)+r.between(-2.74,2.74)};
        const auto soil=SampleGround(q);
        if(soil.height>summit || soil.height<SeaLevel+1.89 ||
           soil.grade.dot(soil.grade)>1.31 || !Belt(q)) continue;
        const bool stream=RiverDistance(q)<162.,lake=LakeDistance(q)<LakeRadius+169.;
        if(stream && soil.height<RiverLevel(q)+1.24) continue;
        if(lake && soil.height<LakeLevel+1.24) continue;
        if(!detail && !Botany::DryLand(q)) continue;
        // Large stands have a dominant species. Change secondary trees at
        // individual roots, and let younger trees flank the clearing.
        const bool ridge=soil.height>812. || c.peaks>.51;
        const auto main=ridge ? (warmer>.31 ? Larch : warmer<-.29 ? Spruce : Fir)
                              : (warmer>.33 ? Pine : warmer<-.31 ? Cedar : Redwood);
        const auto model=r.noise()<.453 ? main :
            ridge ? r.choose({Fir,Larch,Spruce,Spruce,Fir,Pine}) :
                    r.choose({Cedar,Fir,Fir,Redwood,Spruce,Pine});
        const double size=(.711+.289*high)*r.between(detail ? .53 : .869,detail ? 1.04 : 1.187);
        const double width=size*r.between(.719,1.017);
        const double height=size*r.between(.958,1.219);
        const double crown=Botany::Radius(model).leaves*width;
        const double margin=std::max(crown+.581,detail ? 4.03 : 6.22);
        if(WithinSite(q,margin+2.) || TownPlan::Settlements().Occupied(q,margin) ||
           Wayside::Layout().high.Blocked(q,margin) || Wayside::Occupied(q,margin) ||
           ((q-CityHub).length()<690. && Civic::District().Occupied(q,margin))) continue;
        const auto lane=Nearest(q);
        const auto& segment=*lane.segment;
        const double gap=lane.distance-lane.halfWidth-MarginAt(lane,q);
        if(gap<margin+3.87 || (lane.distance<107. && segment.tunnel()) ||
           (gap<margin+ServiceBay::Width+4. && (ServiceAt(segment) || DrivewayAt(segment)))) continue;
        if(lane.distance<69. && segment.kind==RoadKind::Pass && PassFace(lane.centre)>.03 &&
           HillsideGradient(lane.centre).dot(q-lane.centre)>-.04*lane.distance) continue;
        bool portal=false;
        if(lane.distance<50.)
            for(const auto& cut:TunnelHills())
                if((q-cut.entrance).length()<crown+33. || (q-cut.exit).length()<crown+33.) portal=true;
        if(portal) continue;
        const double drop=.102+.207*soil.grade.length();
        emit(Placement{model,q,soil.height-drop,r.noise()*2.*Pi,{},width,width,height});
    }
}

template<class Emit> void Silhouettes(const LayoutSettings& settings,Emit&& emit)
{
    if(settings.density<=0.) return;
    for(int j=-640;j<256;++j) for(int i=-640;i<=26;++i)
    {
        const Point p{(i+.5)*Grid,(j+.5)*Grid};
        if(TerrainSample(i,j)<SeaLevel-24.) continue;
        Grove(p,settings,false,emit);
    }
}
}
