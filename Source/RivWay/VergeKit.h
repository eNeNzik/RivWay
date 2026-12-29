#pragma once
#include "Wayside.h"

namespace RivWay::VergeKit
{
inline Prefab Material(Margin::Kind kind,Point p)
{
    using enum Margin::Kind;
    switch(kind)
    {
    case Parapet:return Prefab::Parapet;
    case Bore:return Prefab::BoreRail;
    case Coast:return Prefab::SeaWall;
    case Timber:return Prefab::FieldFence;
    case Walk:return Prefab::Bollards;
    case Stone:return Relief::Noise(p*(1./310))>.0 ? Prefab::LimeWall : Prefab::SlateWall;
    default:return Prefab::WBeam;
    }
}

template<class Emit>
void Landform(const Segment& s,int side,Point a,Point b,const Margin::Profile& form,Emit& emit)
{
    const auto p=(a+b)*.5;
    const auto [x,y]=Plan(p);
    const bool sand=x>510 && x<998 && y<413;
    const bool alpine=s.kind==RoadKind::Pass || (x<487 && y<404);
    const double len=(b-a).length();
    const auto f=(b-a)*(side/len),n=f.normal();
    const double slope=(Surface(b,s.main())-Surface(a,s.main()))*side/len;
    const auto along=f*slope;
    const double signal=Relief::Noise(p*(1./56.));
    const double wall=Relief::Noise(p*(1./154.)+Point{19,76});
    const int index=int(&s-Roads().data());
    Scatter r(22591u,index*2+(side>0));
    const bool cliff=form.kind==Margin::Kind::Cliff;
    if(cliff && !WithinSite(p,16) && !TownPlan::Settlements().Occupied(p+n*9.,16.))
    {
        // A weathered lip in front of the high face. Keep the toe and the
        // loose stones on the outside of the collision surface even where
        // a tall rock would otherwise lean in on a banked curve.
        using enum Prefab;
        const auto type=sand ? r.choose({SandCut,Mesa,DuneRock,Banded,DuneRock,Mesa}) :
            alpine ? (wall<.253 ? r.choose({Schist,Fold,Schist,SlateCut,Gneiss}) :
                                  r.choose({Chalk,Gneiss,PaleCut,Chalk,Fold})) :
                     (wall<-.11 ? r.choose({LavaRock,BasaltCut,Schist,Fold}) :
                                  r.choose({Gneiss,Chalk,PaleCut,Fold}));
        const double offset=3.57+signal*.87+r.between(-.35,.76);
        const auto toe=p+n*offset+f*r.between(-1.84,1.84);
        const double height=(alpine ? 1.327 : 1.112)+.57*wall+.517*signal+r.between(-.272,.385);
        const double z=Surface(toe,s.main())+r.between(-1.452,.087);
        const double wide=(len+6.121)/RockSpan(type);
        const double angle=f.heading()+r.between(-.116,.116);
        emit(Placement{type,toe,z,angle,along*.648,
                       wide*r.between(.906,1.22),r.between(.752,1.29),std::max(.46,height)});
        // Occasional deeper buttresses and smaller fragments obscure the
        // join between neighbouring rock beds without changing the road lip.
        if(r.noise()<.412 && Nearest(toe+n*13.,s.route).distance>71. &&
           !TownPlan::Settlements().Occupied(toe+n*13.,22.))
        {
            const auto high=sand ? r.choose({Banded,Mesa}) : r.choose({Chalk,Schist,Fold,Gneiss});
            const auto rear=toe+n*r.between(8.6,13.1)+f*r.between(-4.7,4.7);
            emit(Placement{high,rear,z-1.61,angle+r.between(-.337,.326),along*.531,
                wide*r.between(1.231,2.068),1.412,std::max(1.312,height*r.between(1.24,1.91))});
        }
    }
    if((cliff && r.noise()<.78) || (form.kind==Margin::Kind::Slope && signal>.282 && wall<.136))
    {
        // A single instance cannot flex at a join. Skip the short tapers and
        // pitch to the actual bed where the gravel rests on its two ends.
        if(len>4. && form.riseA>.25 && form.riseB>.25)
        {
            const auto toe=p+n*.232;
            const auto a0=BankSurface(s,side,toe-f*(len*.418)+n*.47);
            const auto b0=BankSurface(s,side,toe+f*(len*.418)+n*.47);
            const auto type=sand ? Prefab::RedScree : wall<.062 ? Prefab::ShaleScree : Prefab::Scree;
            if(Street::CanPlant(s,toe,.54))
                emit(Placement{type,toe,(a0.height+b0.height)*.5-.259,f.heading(),
                               f*((b0.height-a0.height)/(len*.836)),len*.099,.947,r.between(.817,1.197)});
        }
    }
    if(!cliff && (r.noise()<.184 || (form.kind==Margin::Kind::Slope && signal<-.24)))
    {
        const auto type=sand ? Prefab::RedRock : alpine ? Prefab::Granite : Prefab::Limestone;
        const auto centre=p+f*r.between(-2.,2.)+n*2.62;
        const double size=r.between(.684,1.515);
        if(Street::CanPlant(s,centre,size*1.62))
            emit(Placement{type,centre,BankSurface(s,side,centre).height-.242,
                           f.heading()+r.between(-.43,.48),along,size,size*.79,size*.96});
    }
}

// The uninterrupted pressed face follows the exact road segment. Posts,
// retroreflectors and splices are rigid modules on the sloping centreline.
// Terminal boxes have their own breakaway supports over the last metre.
template<class Emit> void Steelwork(Emit& emit,const Placement& rail,bool capA=false,bool capB=false)
{
    emit(rail);
    if(rail.model!=Prefab::WBeam && rail.model!=Prefab::BoreRail) return;
    const Point f{std::cos(rail.heading),std::sin(rail.heading)};
    const double slope=f.dot(rail.grade),run=10.*rail.sx;
    const double start=-run*.5+(capA ? 1.04 : 0.);
    const double stop=run*.5-(capB ? 1.04 : 0.);
    const double reach=stop-start;
    if(reach<.61) return;
    const int posts=std::max(1,int(std::ceil(reach/2.49)));
    const double pitch=reach/posts;
    for(int i=0;i<posts;++i)
    {
        const auto along=(start+pitch*(i+.5))/std::hypot(1.,slope);
        const bool joint=reach>2.487 && (i==0 || i%4==0);
        emit(Placement{joint ? Prefab::RailTie : Prefab::RailPost,
             rail.position+f*along,rail.height+slope*along,rail.heading,rail.grade,
             1.,1.,1.,rail.anchor,rail.base});
    }
}

template<class Emit> void Dividers(Emit& emit)
{
    for(const auto& bay:ServiceBays())
    {
        const bool upper=Nearest(bay.origin).main();
        const auto f=bay.forward;
        bay.Panels([&](Point a,Point b) {
            const double za=Pavement::Height(a,upper),zb=Pavement::Height(b,upper);
            const double span=(b-a).dot(f);
            const auto grade=f*((zb-za)/span);
            const auto shift=grade*(.45/std::hypot(1.,grade.dot(f)));
            const double scale=std::hypot(span+.14,(span+.14)*grade.dot(f))/4.742;
            emit(Placement{Prefab::Median,(a+b)*.5+shift,(za+zb)*.5+shift.dot(grade),
                 f.heading(),grade,scale});
        },[&](Point p) {
            emit(Placement{Prefab::MedianCap,p,Pavement::Height(p,upper),f.heading()});
        });
    }
}

template<class Emit> void Build(Emit& emit)
{
    Dividers(emit);
    const auto& roads=Roads();
    for(const auto& joint:Intersection::Layout().links)
    {
        const double length=(joint.b-joint.a).length();
        const auto f=(joint.b-joint.a)*(1./length);
        const auto za=Surface(joint.a,joint.main),zb=Surface(joint.b,joint.main);
        const auto deck=length<FullPanelSpan ? Prefab::BridgeFill : Prefab::Parapet;
        Steelwork(emit,Placement{joint.bridge ? deck : Prefab::WBeam,(joint.a+joint.b)*.5,(za+zb)*.5,
                       f.heading(),f*((zb-za)/length),std::hypot(length,zb-za)*.1});
    }
    for(const auto& s:roads) for(int side:{-1,1})
    {
        const auto& form=EdgeOf(s,side);
        if(Wayside::Layout().Replaced(s,side)) continue;
        BarrierEdges(s,side,[&](Point a,Point b)
        {
            const double span=(b-a).length();
            if(span<.025) return;
            if(form.Natural())
            {
                Landform(s,side,a,b,form,emit);
                return;
            }
            const auto centre=(a+b)*.5;
            auto model=Material(form.kind,centre);
            if(span<FullPanelSpan && model==Prefab::Parapet) model=Prefab::BridgeFill;
            if(span<FullPanelSpan && model==Prefab::SeaWall) model=Prefab::CoastFill;
            const auto forward=(b-a)*(side/span);
            const double za=BorderHeight(s,side,a),zb=BorderHeight(s,side,b);
            const Point tilt=forward*((zb-za)*side/span);
            const double longScale=std::hypot(span,zb-za)*.1;
            // Rotate around bumper height. Rotating around the root of
            // the post shifts the terminal along a steep grade.
            const auto shift=tilt*(.625/std::sqrt(1.+tilt.dot(tilt)));
            if(const auto* gate=TownPlan::Settlements().Access(s,side); gate && gate->Split(a,b))
            {
                double datum=(za+zb)*.5;
                if(gate->model==Prefab::GardenGate || gate->model==Prefab::LodgeGate)
                {
                    // The pedestrian doors were modelled over a kerb.
                    // On an unpaved verge they follow the actual sill too.
                    const Threshold ramp(*gate,s,side);
                    datum=(ramp.rows[0][0].z+ramp.rows[0][1].z)*.5-.224;
                }
                emit(Placement{gate->model,centre+shift,datum+shift.dot(tilt),forward.heading(),
                               tilt,std::hypot(1.,(zb-za)/span),1.,1.,centre,(za+zb)*.5});
                return;
            }
            bool capA=false,capB=false;
            RailEnds(s,side,a,b,[&](Point tip,Point away) {
                (away.dot(forward)>0 ? capA : capB)=true;
                emit(Placement{Prefab::RailCap,tip+shift,Surface(tip,s.main())+shift.dot(tilt),away.heading(),
                               tilt,1.,1.,1.,centre,(za+zb)*.5});
            });
            Steelwork(emit,Placement{model,centre+shift,(za+zb)*.5+shift.dot(tilt),forward.heading(),tilt,
                      longScale,1.,1.,centre,(za+zb)*.5},capA,capB);
        });
    }
}
}
