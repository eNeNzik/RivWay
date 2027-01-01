#pragma once
#include "RoadSession.h"
#include "VehicleContact.h"
#include "Terrain.h"
#include "Wayside.h"
#include "ContactMaterial.h"

namespace RivWay::ImpactFX
{
// Presentation only. Read corrected poses and the same solids as the road
// solver, never apply an impulse or write to the replicated session.

struct Strike
{
    Material material=Material::None;
    Point origin{},normal{},travel{};
    double height=0.,speed=0.;
    bool upper=false,scrape=false;
    const RoadsideContact::Solid* rail=nullptr; // Stable entry in the immutable world grid.
    int owner=-1,peer=-1; // Same slots as Witnesses and the wheel observers.
    double wet=0.; // Local film at the impact for spray and sound.
    explicit operator bool() const { return material!=Material::None && speed>0.; }
};

inline Material Coating(const RoadsideContact::Solid& s)
{
    using enum RoadsideContact::PartKind;
    // A road crew can replace a complete row of steel or wooden rails
    // with concrete strips. Their collision lip stays in exactly the same
    // place. Read the installed surface when choosing the chips and sparks.
    using RoadsideContact::CrossSection;
    const bool wood=s.kind==Wall && s.height==CrossSection(Margin::Kind::Timber).height;
    if(wood || s.kind==Rail)
    {
        const auto road=DrivingRoad(s.middle,s.upper);
        const int side=(s.middle-road.centre).dot(road.dir.normal())>0 ? 1 : -1;
        if(Wayside::Layout().Replaced(*road.segment,side)) return Material::Masonry;
        return wood ? Material::Timber : Material::Steel;
    }
    switch(s.kind)
    {
        case Barrel: return Material::Polymer;
        case Island: case Curb: return Material::Masonry;
        case Bank:
        {
            const auto road=DrivingRoad(s.middle,s.upper);
            const auto edge=EdgeOf(*road.segment,(s.middle-road.centre).dot(road.dir.normal())>0 ? 1 : -1).kind;
            if(edge==Margin::Kind::Cliff) return Material::Masonry;
            if(Ecology::Climate(s.middle).arid>.51) return Material::Sand;
            return edge==Margin::Kind::Brush ? Material::Foliage : Material::Gravel;
        }
        case Wall:
        {
            // Fitted panels at a crossing and the returns of a factory
            // gate share the 'wall' physical shape with roadside masonry.
            if(s.height==CrossSection(Margin::Kind::Steel).height || s.height==1.153 || s.height==1.364)
                return Material::Steel;
            return Material::Masonry;
        }
        default: return Material::Steel;
    }
}

inline Point Unit(Point vector,Point fallback)
{
    const double size=vector.length();
    return size>1.e-8 ? vector*(1./size) : fallback;
}

// Find the actual edge of the fitted body at the height in question.
// Sampling both ends of a panel catches the nose of a service island even
// when its centre is several metres from the bumper.
inline Strike Road(const Car& car,Chassis model,Point prior,double energy,bool scrape)
{
    const Point here{car.x,car.y},axis{std::cos(car.heading),std::sin(car.heading)};
    const auto velocity=car.Direction()*car.speed;
    const auto impulse=Unit(prior-velocity,Unit(prior,axis));
    const RoadsideContact::Solid* nearest=nullptr;
    double score=scrape ? .108 : .917;
    Point bestAt{},bestNormal{};
    RoadsideContact::World().Visit(here,here,[&](const RoadsideContact::Solid& s)
    {
        if(car.mainRoad!=s.upper && DeckRise(here)>3.1) return;
        const Point d=s.middle-here,side=s.axis.normal();
        if(std::abs(d.dot(s.axis))>s.length+3.7 || std::abs(d.dot(side))>s.width+3.7) return;
        const auto& hull=Body::Outline(model,s.height);
        const auto nearestPoint=[&](Point from)
        {
            const Point offset=from-s.middle;
            if(s.Round()) return s.middle+Unit(offset,axis)*s.width;
            return s.middle+s.axis*Limit(offset.dot(s.axis),-s.length,s.length)+
                side*Limit(offset.dot(side),-s.width,s.width);
        };
        auto comparePoint=[&](Point body)
        {
            const Point at=nearestPoint(body),ray=at-body;
            const double gap=ray.length();
            if(gap>score+.025) return;
            const auto n=Unit(ray,Unit(at-here,impulse));
            const double penalty=scrape ? 0. : .091*(1.-n.dot(impulse));
            const double distance=gap+penalty;
            if(distance>=score) return;
            score=distance;
            bestAt=at;
            bestNormal=n;
            nearest=&s;
        };
        for(double sign:{-1.,1.})
        {
            Point previous=here+axis*hull.reach[0];
            for(const auto& node:hull.outline)
            {
                const Point next=here+axis*node.x+axis.normal()*(node.y*sign);
                const auto step=next-previous;
                const double area=step.dot(step);
                comparePoint(next);
                if(area>.000004)
                {
                    auto closest=[&](Point p)
                    {
                        return previous+step*Limit((p-previous).dot(step)/area,0.,1.);
                    };
                    comparePoint(closest(s.middle));
                    if(!s.Round() && (s.length<3. || std::abs(d.dot(s.axis))>s.length-3.))
                    {
                        comparePoint(closest(nearestPoint(closest(s.First()))));
                        comparePoint(closest(nearestPoint(closest(s.Last()))));
                    }
                }
                previous=next;
            }
            comparePoint(here-axis*hull.reach[8]);
        }
    });
    if(!nearest) return {};
    const auto material=Coating(*nearest);
    const bool beam=material==Material::Steel && nearest->kind==RoadsideContact::PartKind::Rail;
    return {material,bestAt,bestNormal,prior,Limit(nearest->height*.73,.13,.61),
            energy,car.mainRoad,scrape,beam ? nearest : nullptr};
}

// Creases and scraped galvanising on the two outward crowns of WBeam
// and BoreRail. Reproduce their pitched support frame from VergeKit.
// Keep the physical safety envelope intact when thin metal buckles.
struct RailScar
{
    Point centre,axis;
    double z=0.,grade=0.,pitch=0.,cosine=1.,start=0.,end=0.,depth=0.,seed=0.;
    bool Fit(const Strike& hit)
    {
        if(!hit.rail || hit.speed<1.5) return false;
        const auto& s=*hit.rail;
        axis=s.axis;
        if(hit.normal.dot(axis.normal())<.6) return false;
        const auto size=RoadsideContact::CrossSection(s.width>.16 ? Margin::Kind::Bore : Margin::Kind::Steel);
        centre=s.middle-axis.normal()*((size.front+size.back)*.5);
        z=s.beamDatum;
        grade=s.beamGrade;
        cosine=1./std::hypot(1.,grade);
        pitch=grade*cosine;
        const double span=s.length-.235*std::abs(pitch)-.009;
        const double at=(hit.origin-centre).dot(axis);
        const double velocity=hit.travel.dot(axis);
        const double severity=Smooth((hit.speed-2.)/33.);
        const double mark=.21+.56*severity;
        const double streak=Limit(velocity*.043,-2.25,2.25);
        start=std::max(-span,at-mark+std::min(0.,streak));
        end=std::min(span,at+mark+std::max(0.,streak));
        depth=hit.scrape ? .002 : .006+.028*severity;
        seed=std::remainder(at*13.+centre.x+3.*centre.y,2.*Pi);
        return end-start>.09;
    }
    struct Sample { Point p; double z; };
    Sample At(int crown,double run,double cross) const
    {
        const double x=start+(end-start)*run;
        const double w=std::sin(Pi*run);
        const double phase=seed+run*10.+crown*2.1;
        const double v=cross*(.15+.85*w)*(.88+.12*std::sin(phase*1.9));
        const double h=(crown ? .739 : .509)+.025*v+.005*std::sin(phase);
        const double crease=w*w*(.5+.5*std::cos(phase))*(1.-std::abs(v));
        const double y=-.127+.004*v*v-depth*crease;
        const double along=x+(.625-h)*pitch;
        return {centre+axis*along+axis.normal()*y,z+(x+.625*pitch)*grade+h*cosine};
    }
};

inline Strike Vehicles(const Car& car,Chassis model,Point incoming,const Car& peer,Chassis other,
                        Point approach,double dt)
{
    const Point d{peer.x-car.x,peer.y-car.y};
    if(d.dot(d)>46.24 || (car.mainRoad!=peer.mainRoad && DeckRise({car.x,car.y})>3.1)) return {};
    ContactBody a(car,model.model,model.police),b(peer,other.model,other.police);
    a.velocity=incoming;
    b.velocity=approach;
    // Already separated by the solver. Project a short section of the
    // incoming travel only when a visible change in momentum was observed.
    const auto rel=incoming-approach;
    const double rate=rel.length();
    if(rate<1.49) return {};
    const double span=Limit(.079+dt*rate*.42,.093,.931)/rate;
    const auto actual=a.centre;
    a.centre=a.centre+rel*span;
    const auto contact=Contact::Sweep(a,b,span);
    if(!contact || contact.closing<1.48) return {};
    const auto n=contact.normal,t=n.normal();
    const double start=std::max(-a.Project(t*(-1)),d.dot(t)-b.Project(t*(-1)));
    const double end=std::min(a.Project(t),d.dot(t)+b.Project(t));
    const auto impact=actual+n*((a.Project(n)+d.dot(n)-b.Project(n*(-1)))*.5)+t*((start+end)*.5);
    return {Material::Bodywork,impact,n,(incoming+approach)*.5,contact.mirror ? 1.01 : .571,
            contact.closing,car.mainRoad,false};
}

struct Frame
{
    const Car* car=nullptr;
    Chassis chassis{};
    Point incoming{};
    double change=0.;
    bool hit=false;
};

struct Observer
{
    Point last{},velocity{};
    int model=-1;
    double life=0.,flash=0.,wait=0.;
    Frame Track(const Car* car,Chassis shape,double health,double signal,double dt)
    {
        if(!car) { *this={}; return {}; }
        const Point here{car->x,car->y};
        const auto current=car->Direction()*car->speed;
        const auto shift=here-last;
        const double span=2.1+std::max(velocity.length(),current.length())*dt*1.8;
        const bool same=shape.model==model && shift.dot(shift)<span*span;
        if(!same) wait=0.;
        else wait=std::max(0.,wait-dt);
        const auto old=car->railSpeed>0. ? car->railIncoming : same ? velocity : current;
        const double delta=(current-old).length();
        const bool impact=same && (signal>flash+.002 || health<life-.001 || delta>3.3+dt*32.);
        last=here;
        velocity=current;
        model=shape.model;
        life=health;
        flash=signal;
        return {car,shape,old,delta,impact};
    }
};

struct Witnesses
{
    static constexpr int Slots=BotCount+2;
    Observer history[Slots]{};
    bool crash=false;

    template<class Emit> void Observe(const RoadSession& session,const Car& player,const Car* remote,
                                     int remoteModel,double dt,Emit emit)
    {
        if(dt<=0.) return;
        const bool start=session.crash.Sliding() && !crash;
        crash=session.crash.Sliding();
        Frame observed[Slots]{};
        observed[0]=history[0].Track(&player,{session.profile.selected,session.profile.police},
                                     session.health,session.hitFlash,dt);
        observed[1]=history[1].Track(remote,{remoteModel,session.profile.police},0.,0.,dt);
        if(start)
        {
            observed[0].incoming=session.crash.incoming;
            observed[0].hit=true;
            history[0].wait=0.;
        }
        for(int i=0;i<BotCount;++i)
        {
            const auto& bot=session.bots[i];
            const auto delta=bot.Pos()-Point{player.x,player.y};
            const bool active=(bot.active || bot.Retained()) && !session.Concealed(bot) && delta.dot(delta)<140.*140.;
            observed[i+2]=history[i+2].Track(active ? &bot.body : nullptr,{bot.model,bot.Cop()},
                                            bot.health,bot.impact,dt);
        }
        for(int i=0;i<Slots;++i)
        {
            auto& o=observed[i];
            if(!o.car || history[i].wait>0.) continue;
            const auto& car=*o.car;
            const auto normal=std::max(o.change,car.railSpeed);
            // A glancing rub is audible in both directions even below the
            // speed needed to chip paint. A parked car should stay quiet.
            const auto slide=std::abs(car.speed);
            const bool scrape=car.contact && normal<3.3 && slide>1.1;
            const bool solid=car.contact && (normal>2.2 || scrape || o.hit);
            if(!solid && !o.hit) continue;
            const auto force=std::max(normal,i==0 && start ? session.crash.force : 0.);
            Strike event;
            if(solid || (i==0 && start))
                event=Road(car,o.chassis,o.incoming,scrape ? slide*.137 : std::max(2.5,force),scrape);
            int peer=-1;
            if(o.hit && !solid) for(int j=0;j<Slots;++j)
            {
                const auto& b=observed[j];
                if(i==j || !b.car || history[j].wait>0.) continue;
                const auto hit=Vehicles(car,o.chassis,o.incoming,*b.car,b.chassis,b.incoming,dt);
                if(hit && (!event || hit.speed>event.speed)) { event=hit; peer=j; }
            }
            if(!event && o.hit && force>3.) event=Road(car,o.chassis,o.incoming,force,false);
            if(!event) continue;
            event.owner=i;
            event.peer=peer;
            emit(event);
            history[i].wait=event.scrape ? .083 : .169;
            if(peer>=0) history[peer].wait=.169;
        }
    }
};
}
