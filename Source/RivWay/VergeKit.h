#pragma once
#include "RoadFurniture.h"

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
        const double wide=(len+6.121)/(type>=Schist && type<=LavaRock ? 16.19 : 13.2);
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

template<class Emit> void Build(Emit& emit)
{
    const auto& roads=Roads();
    for(const auto& joint:Intersection::Layout().links)
    {
        const double length=(joint.b-joint.a).length();
        const auto f=(joint.b-joint.a)*(1./length);
        const auto za=Surface(joint.a,joint.main),zb=Surface(joint.b,joint.main);
        emit(Placement{joint.bridge ? Prefab::Parapet : Prefab::WBeam,(joint.a+joint.b)*.5,(za+zb)*.5,
                       f.heading(),f*((zb-za)/length),std::hypot(length,zb-za)*.1});
    }
    for(const auto& s:roads) for(int side:{-1,1})
    {
        const auto& form=EdgeOf(s,side);
        RoadEdges(s,side,[&](Point a,Point b)
        {
            const double span=(b-a).length();
            if(span<.025) return;
            if(form.Natural())
            {
                Landform(s,side,a,b,form,emit);
                return;
            }
            const auto centre=(a+b)*.5;
            const auto model=Material(form.kind,centre);
            const auto forward=(b-a)*(side/span);
            const double za=Surface(a,s.main()),zb=Surface(b,s.main());
            const Point tilt=forward*((zb-za)*side/span);
            const double longScale=std::hypot(span,zb-za)*.1;
            // Rotate around bumper height. Rotating around the root of
            // the post shifts the terminal along a steep grade.
            const auto shift=tilt*(.625/std::sqrt(1.+tilt.dot(tilt)));
            emit(Placement{model,centre+shift,(za+zb)*.5+shift.dot(tilt),forward.heading(),tilt,longScale,
                           1.,1.,centre,(za+zb)*.5});
            RailEnds(s,side,a,b,[&](Point tip,Point away) {
                emit(Placement{Prefab::RailCap,tip+shift,Surface(tip,s.main())+shift.dot(tilt),away.heading(),
                               tilt,1.,1.,1.,centre,(za+zb)*.5});
            });
        });
    }
}
}
