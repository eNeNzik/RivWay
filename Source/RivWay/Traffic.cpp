#include "RoadSession.h"
#include "TrafficPlanner.h"

namespace RivWay
{
void RoadSession::Spawn(int i,Lane lane,double lateral,double speed,bool rival)
{
    auto& b=bots[i];
    b={};
    b.role=i<CivilCount ? Role::Civilian : i<CivilCount+RivalCount ? Role::Racer :
        i==BotCount-1 ? Role::Enforcer : i==BotCount-2 ? Role::Interceptor : Role::Patrol;
    b.lane=lane;
    b.active=true;
    b.competitor=rival;
    b.lateral=b.goal=b.preferred=lateral;
    b.model=b.Cop() ? (b.role==Role::Enforcer ? 2 : b.role==Role::Interceptor ? 6 : 3) : int(Random()%CarCount);
    b.paint=Fleet[b.model].paint;
    if(b.role==Role::Civilian)
    {
        constexpr int colours[]={5,8,4,9,6,10,3,11};
        b.model=CarCount+int(Random()%3);
        b.paint=colours[Random()%8];
    }
    else if(rival)
    {
        b.model=(profile.selected+1+i-CivilCount)%CarCount;
        b.paint=Fleet[b.model].paint;
    }
    const auto spec=b.Specs(profile);
    b.cruise=b.role==Role::Civilian ? (38+34*unit())/3.6 : b.Cop() ? 25+unit()*10 : spec.top/3.6*(.82+unit()*.17);
    if(rival)
    {
        const double skill=.875+.04*Mission().tier-.018*(i-CivilCount);
        b.cruise=spec.top/3.6*skill;
        if(RacePolice()) b.cruise*=.93;
    }
    b.health=spec.armour; b.nitro=spec.nitro;
    b.body.speed=std::min(speed,b.cruise);
    b.lane.Place(b.body,b.lateral);
}

void RoadSession::Arrival(const Car& player,double dt)
{
    // The surveyed start can be a junction. Traverse its incoming arm
    // backwards from the line so the approach and the course always meet.
    const auto& start=StartLine(event);
    const Point at{player.x,player.y};
    const double along=(at-start.Centre()).dot(start.Dir());
    const auto line=[&](double distance)
    {
        return distance<0 || !Mission().gates ? start.Ahead(distance) : route.At(distance);
    };
    // At a fork the incoming and outgoing arms can differ by 70 degrees.
    // Use the same continuous normal for measuring the player's position
    // and for passing. Keep the centre close to the road to clear barriers.
    const auto guide=[&](double distance)
    {
        Point middle{};
        for(double u:{-4.,-2.,0.,2.,4.}) middle=middle+line(distance+u).Centre();
        const auto tangent=line(distance+12.).Centre()-line(distance-12.).Centre();
        return std::pair{middle*.2,tangent.normal()*(1./std::max(1.,tangent.length()))};
    };
    const auto [centre,normal]=guide(along);
    const double side=(at-centre).dot(normal);
    const double outer=side<0 ? 1. : -1.;
    for(int i=CivilCount;i<BotCount;++i)
    {
        auto& b=bots[i];
        if(!Arriving(b)) continue;
        const bool cop=b.Cop();
        const int slot=i-CivilCount-(cop ? RivalCount : 0);
        const double end=cop ? along-(RacePolice() ? 23. : 48.)-17.*slot : b.progress;
        // Start beyond the camera and accelerate through the line.
        // The derivative of this path is also the initial driving speed.
        const double approachLength=cop ? 74. : (RacePolice() ? 123. : 88.)+std::max(0.,-along)*1.5;
        const double t=IntroDuration-countdown;
        const double ramp=std::max(0.,t-IntroDuration+2.6);
        const double acceleration=cop ? 2.4 : 4.1;
        const double base=(approachLength-.5*acceleration*2.6*2.6)/IntroDuration;
        const double speed=base+acceleration*ramp;
        const double s=end-approachLength+base*t+.5*acceleration*ramp*ramp;
        const auto lane=line(s);
        const Point before=b.Pos();
        const double angle=b.body.heading;
        b.lane=lane;
        // Leave a corridor around the player's actual pose and spread
        // out into the racing lanes only after passing the nose.
        if(!cop) b.preferred=outer*(slot%2 ? -2.4 : 2.4);
        const double passing=cop ? b.preferred : outer*(slot%2 ? (std::abs(side)<1.9 ? -5.15 : 2.1) : 5.15);
        auto path=[&](double distance)
        {
            const double lateral=passing+(b.preferred-passing)*Smooth((distance-along-9.)/36.);
            const auto [mid,right]=guide(distance);
            return mid+right*lateral;
        };
        const Point pos=path(s);
        b.body.x=pos.x; b.body.y=pos.y; b.body.mainRoad=lane.Road().main();
        b.body.heading=(path(s+1.)-path(s-1.)).heading();
        b.lateral=b.goal=(pos-lane.Centre()).dot(lane.Dir().normal());
        b.body.speed=b.held=speed;
        if(dt>0)
        {
            const double travel=(b.Pos()-before).length();
            b.body.wheelAngle=std::remainder(b.body.wheelAngle+travel/WheelRadius,2*Pi);
            const double yaw=std::remainder(b.body.heading-angle,2*Pi);
            b.body.steer=Limit(std::atan(Fleet[b.model].wheelbase*yaw/std::max(.05,travel)),-.45,.45);
        }
    }
}

void RoadSession::FillRoad(const Car& player,bool initial)
{
    const Point p{player.x,player.y};
    const auto here=Lane::Under(player);
    const int police=ActivePolice();
    for(int i=0;i<BotCount;++i)
    {
        auto& b=bots[i];
        if(b.competitor || b.retired>0) continue;
        const bool civil=i<CivilCount,unitCar=i>=CivilCount+RivalCount;
        if(b.active && (b.Pos()-p).length()<(b.chasing ? 780 : 930)) continue;
        b.active=false;
        if(Suspect(i)) suspects&=~(1<<(i-CivilCount));
        if(!civil && !unitCar && Kind()!=Event::Cruise) continue;
        // Ordinary races can attract a patrol, but full pursuit teams and
        // heavy interceptors are reserved for hot pursuits and the open road.
        const bool hot=Kind()==Event::Pursuit;
        const int capacity=hot ? UnitCount : Kind()==Event::Escape ? Mission().tier :
            Kind()==Event::Race ? (pursuit ? 2 : 1) : pursuit ? std::min(UnitCount,1+heat/2) : 2;
        if(unitCar && (Kind()==Event::Response || Kind()==Event::Trial || Kind()==Event::Duel ||
            i-CivilCount-RivalCount>=capacity)) continue;
        const int unitIndex=i-CivilCount-RivalCount;
        // Keep the approach clear of ambient traffic while the rolling
        // grid and its pursuing patrols pass through the start zone.
        const bool ambush=unitCar && hot && unitIndex>=2;
        const bool backup=unitCar && pursuit && !ambush && (initial || (police>0 && escape<=0) || hot);
        if(unitCar && pursuit && !backup && !ambush) continue;
        for(int attempt=0;attempt<7;++attempt)
        {
            const double sign=(i%4==2 || i%4==3) ? -1. : 1.;
            double distance=sign*(430+unit()*395);
            if(initial && civil)
                distance=sign*((phase==Phase::Intro ? 226 : 74)+(i/2)*83+(i%2)*38+unit()*22);
            if(initial && !civil && !unitCar)
                distance=i==CivilCount ? 32 : sign*(90+(i-CivilCount)*73);
            // Give the grid room to fan out before meeting an oncoming patrol.
            if(initial && unitCar) distance=(Racing() ? 360. : 142.)+(i-CivilCount-RivalCount)*180;
            if(backup) distance=initial ? -48-17*unitIndex :
                ((i%2==0) ? -210-unit()*90 : 310+unit()*110);
            if(initial && unitCar && RacePolice()) distance=-23-17*unitIndex;
            if(ambush) distance=370.+320.*(unitIndex-2);
            if(attempt) distance+=std::copysign(10+unit()*105,distance);
            Lane at=here;
            if(distance<0) at.Reverse();
            at.Advance(std::abs(distance),nullptr,civil ? i+1 : 0);
            if(distance<0) at.Reverse();
            if(ambush)
            {
                if(progress+distance>route.length) break;
                at=route.At(progress+distance);
            }
            const bool opposing=(civil && (i%2==1)) || ambush || (unitCar && !RacePolice() && !backup && (i%2==1));
            if(opposing) at.Reverse();
            const double offset=backup || (unitCar && RacePolice()) ? ((i%2) ? 2.4 : -2.4) :
                civil ? (at.Road().main() && !at.Road().carriageway() ? 5.6 : 3.) :
                unitCar ? 3.5 : 2.7;
            const Point place=at.At(offset);
            if((place-p).length()<(initial ? 13 : backup ? 160 : 312)) continue;
            bool clear=true;
            for(const auto& other:bots)
                if((other.active || other.Wreck()) && (other.Pos()-place).length()<11) { clear=false; break; }
            if(!clear) continue;
            Spawn(i,at,offset,initial && backup ? 0 : backup ? std::max(32.,player.speed) :
                (i==CivilCount && initial ? 12. : 55.));
            b.chasing=backup;
            if(unitCar && RacePolice() && grid>0) b.quarry=CivilCount+unitIndex%grid;
            if(backup && !initial) Say(Notice::Reinforced);
            break;
        }
    }
}

int RoadSession::NearbyRival(const Car& player,double range) const
{
    int selected=-1;
    const Point p{player.x,player.y};
    for(int i=CivilCount;i<CivilCount+RivalCount;++i)
    {
        const auto& b=bots[i];
        if(!b.active || b.finished || (b.body.mainRoad!=player.mainRoad && DeckRise(p)>4)) continue;
        const double d=(b.Pos()-p).length();
        if(d<range) { range=d; selected=i; }
    }
    return selected;
}

void RoadSession::Patrol(int i)
{
    auto& unitCar=bots[i];
    if(unitCar.chasing || (Kind()!=Event::Cruise && Kind()!=Event::Pursuit && !RacePolice()))
    {
        unitCar.quarry=-1;
        return;
    }
    if(unitCar.stun>0) return;
    if(unitCar.quarry>=0)
    {
        auto& target=bots[unitCar.quarry];
        if(!target.active || target.finished || (unitCar.memory<=0 && !Traffic::Visible(unitCar.body,target.body,true)))
        {
            unitCar.quarry=-1;
            unitCar.memory=unitCar.lock=0;
        }
        else return;
    }
    double nearest=150;
    for(int id=CivilCount;id<CivilCount+RivalCount;++id)
    {
        const auto& racer=bots[id];
        const bool racing=(Kind()==Event::Pursuit || RacePolice()) && racer.competitor;
        if(!racer.active || racer.finished || !Traffic::Visible(unitCar.body,racer.body,true) ||
           (!racing && !Suspect(id) && !Traffic::Violation(racer.body))) continue;
        const double range=(racer.Pos()-unitCar.Pos()).length();
        if(range>=nearest) continue;
        bool assigned=false;
        for(int k=CivilCount+RivalCount;k<BotCount;++k)
            if(k!=i && bots[k].active && bots[k].quarry==id) assigned=true;
        if(!assigned || (profile.police && (Suspect(id) || racing))) { unitCar.quarry=id; nearest=range; }
    }
}
void RoadSession::Think(int i,const Car& player,const Car* guest,int guestModel)
{
    auto& b=bots[i];
    if(b.Cop()) Patrol(i);
    const bool civil=b.role==Role::Civilian;
    const auto& target=b.quarry>=0 ? bots[b.quarry].body : player;
    const Point p=b.Pos(),axis=b.lane.Dir(),right=axis.normal();
    const bool visible=Traffic::Visible(b.body,target,b.Cop());
    if(b.Responding() && visible)
    {
        b.seen={target.x,target.y};
        b.seenVelocity=target.Direction()*target.speed;
        b.memory=Traffic::SearchTime();
    }
    const bool tracking=b.Responding() && b.memory>0;
    const auto quarry=tracking ? Traffic::SearchPoint(b) : Point{};
    const Point to=quarry-p;
    const auto spec=b.Specs(profile);
    b.grade=float(Limit(Gradient(p,b.body.mainRoad).dot(b.body.Direction()),-.6,.6));
    double desired=b.preferred;
    double pace=b.cruise;
    if(civil)
    {
        desired=b.lane.Road().main() && !b.lane.Road().carriageway() ? 7.45 : 3.25;
        pace=std::min(CivilMax,pace);
    }
    else if(tracking)
    {
        const double gap=to.dot(axis);
        const double flank=b.role==Role::Interceptor ? 2.85 : b.role==Role::Enforcer ? -.55 : (i%2 ? -2.75 : .55);
        const double pursuitSpeed=std::max(0.,b.seenVelocity.dot(axis));
        // Follow the road until the target is near. A vector straight to
        // a distant target points into the inside fence of a hairpin.
        if(std::abs(gap)<65 && std::abs(to.dot(right))<16)
            desired=b.lateral+to.dot(right)+flank;
        pace=Limit(pursuitSpeed+.76*gap+8.,1.,spec.top/3.6+8.);
        if(b.impact>0) pace=std::max(1.,pursuitSpeed-12);
        else if(visible && to.length()<44.)
        {
            // If we overshoot, drop back beside the target before steering
            // into its rear quarter. Close all the way to a parked suspect.
            const double across=to.dot(right);
            const double lead=Limit(gap/22.,.05,.58);
            const double aim=b.lateral+across+lead*b.seenVelocity.dot(right);
            if(b.chasing && arrest>.45 && pursuitSpeed<3.6 && to.length()<9.)
            {
                // Hold the block after the first strike. Repeated shoves
                // would keep rolling a stopped car out of arrest range.
                desired=aim;
                pace=Limit((gap-4.7)*.85,0.,2.5);
            }
            else if(gap<-.9 && pursuitSpeed>3.6)
            {
                pace=std::max(0.,pursuitSpeed-10.);
                desired=aim-std::copysign(2.65,across);
            }
            else
            {
                desired=aim+.15*flank;
                const double run=Limit(9.+.48*gap,6.,21.);
                pace=std::min(spec.top/3.6+8.,pursuitSpeed+run);
            }
        }
        if(!visible)
        {
            // Drive the search pattern instead of parking at an estimate.
            // A missed junction may still require a turn back to the trail.
            pace=gap< -32 && to.length()<180 ? 5.6 : std::max(pace,std::min(24.,b.cruise));
            desired=2.7;
        }
        if(gap<(visible && pursuitSpeed<3.6 ? -5. : -32.) && b.body.speed<8 && to.length()<180 && std::cos(b.body.heading-axis.heading())>.8)
        {
            b.lane.Reverse(); b.lateral=-b.lateral; b.goal=-b.goal;
            b.held=5.6; b.commit=0;
            return;
        }
    }
    else if(b.role==Role::Racer)
    {
        if(b.competitor && !b.finished && Racing())
            pace*=1+Limit((progress-b.progress)/2600,-.07,.06);
        bool fleeing=Suspect(i) || (RacePolice() && b.competitor && !b.finished);
        bool policeInSight=profile.police && visible;
        for(int k=CivilCount+RivalCount;k<BotCount;++k)
        {
            const auto& cop=bots[k];
            if(!cop.active || !Traffic::Visible(b.body,cop.body)) continue;
            policeInSight=true;
            if(cop.quarry==i) fleeing=true;
        }
        if(fleeing)
        {
            if(!b.competitor) pace=spec.top/3.6;
            if(policeInSight && b.commit<=0) desired=(std::sin(clock*.57+i)>.24 ? 1 : -1)*3.1;
        }
        else if(!b.competitor)
        {
            if(policeInSight) b.caution=3.;
            if(b.caution>0)
            {
                desired=3.1;
                pace=std::min(pace,SpeedLimit(b.body)*.94);
            }
        }
    }

    const bool rejoining=b.competitor && !b.finished && route.At(b.progress).edge!=b.lane.edge;
    const Point merge=rejoining ? route.At(std::max(0.,b.progress-55.)).Centre() : Point{};
    if(rejoining)
    {
        desired=0.;
        pace=std::min(pace,18.);
    }
    const Traffic::Preview road(b,spec,pace,rejoining ? &merge : tracking ? &quarry : nullptr,civil ? i+1 : 0);
    Traffic::Survey scan(b,road,spec,desired);
    // Only a pursuing unit can close on its intended target. The visitor
    // is a real occupied lane, just like the local car.
    if(!b.chasing || phase==Phase::Results) scan.Observe(player,profile.selected);
    if(guest) scan.Observe(*guest,guestModel);
    for(int k=0;k<BotCount;++k)
    {
        const auto& other=bots[k];
        if(k!=i && k!=b.quarry && (other.active || other.Wreck()))
            scan.Observe(other.body,other.model,&other);
    }
    const auto choice=scan.Choose();
    if(std::abs(choice.offset-b.goal)>1.2)
        b.commit=civil ? 4.5f : 1.16f;
    b.goal=choice.offset;
    b.held=choice.speed;
    // A stopped car facing a barrier needs room to steer back in.
    // Reverse only when the rear is clear, then retry the merge.
    if(!civil && std::abs(b.lateral)>road.margin && scan.backRoom>6. &&
       b.waiting>.85f && b.waiting<2.35f && !scan.stopNow)
        b.held=-TrafficReverse;
    b.queued=scan.stopped || choice.speed<0 ||
        (!civil && b.body.contact && std::abs(b.lateral)>road.margin) || b.held<0;
    b.emergency=scan.stopNow;
}

namespace
{
// Advance the route coordinate to match the tyres' actual travel. The lane
// guides steering and race ranking, it never drives the transform. At a turn
// a car on the inside can cross the next leg before passing the centre node.
void Project(Motorist& b,const RaceRoute& route,Point p,const Point* target,int variant,double dt=0.)
{
    // Evaluate the body before advancing the navigation coordinate. A lane
    // is a guide. No radial clamp against an unseen lane edge, including
    // through a real opening at a junction or a service road.
    auto& car=b.body;
    const auto motion=p-b.Pos();
    car.x=p.x; car.y=p.y; car.mainRoad=b.lane.Road().main();
    if(dt>0.) car.contact=false;
    const bool offLine=std::abs(b.lateral)>b.lane.Road().startWidth-3.3;
    car.Confine(dt,{b.model,b.Cop()},motion,offLine);
    p=b.Pos();
    // A rival rammed onto another arm must physically drive back. The
    // race distance stays frozen until its tyres reach the original course.
    // The navigation and race spans are both in the existing save state.
    const bool rejoining=b.competitor && !b.finished && route.At(b.progress).edge!=b.lane.edge;
    if(rejoining)
    {
        const auto anchor=route.At(b.progress);
        const auto near=Nearest(p,-1,false,DeckRise(p)>4. ? int(car.mainRoad) : -1);
        const auto preview=route.At(std::max(0.,b.progress-55.)).Centre();
        const auto returning=Lane::From(near,(preview-p).heading());
        b.lane=returning;
        const double along=Limit((p-anchor.Centre()).dot(anchor.Dir()),-240.,0.);
        const double s=std::max(0.,b.progress+along);
        const auto course=route.At(s);
        if((course.Centre()-p).length()<course.Road().startWidth-1.6 &&
           (course.Road().main()==returning.Road().main() || DeckRise(p)<3.1))
        {
            b.progress=s;
            b.lane=course;
            b.commit=0; b.decision=0;
            b.goal=b.preferred;
        }
        car.mainRoad=b.lane.Road().main();
        b.lateral=(p-b.lane.Centre()).dot(b.lane.Dir().normal());
        return;
    }
    const Point dir=b.lane.Dir();
    const double remaining=b.lane.Road().length-b.lane.offset;
    double advance=(p-b.lane.Centre()).dot(dir);
    if(remaining<12 && advance<remaining && advance>=0)
    {
        Lane next=b.lane;
        next.Advance(remaining+.00001,target,variant);
        const double beyond=(p-next.Centre()).dot(next.Dir());
        if(beyond>remaining-advance && dir.dot(next.Dir())>-.45)
            advance=remaining+.00001+beyond;
    }
    if(b.competitor && !b.finished)
    {
        b.progress=Limit(b.progress+advance,0.,route.length+200);
        b.lane=route.At(b.progress);
    }
    else b.lane.Advance(advance,target,variant);
    // An impact or a missed turn can leave the tyres on another legal
    // arm of a T. Reacquire its centreline, never move the body to it.
    // Ranked competitors keep their prescribed sequence of race gates.
    const auto error=p-b.lane.Centre();
    const double width=std::max(b.lane.Road().startWidth,b.lane.Road().endWidth);
    if(error.dot(error)>(width+2.1)*(width+2.1) || std::abs(error.dot(b.lane.Dir()))>5.3)
    {
        // On the shared overpass there are two independent navigation
        // lines even though the asphalt and physical clearance are shared.
        const auto hit=Nearest(p,-1,false,DeckRise(p)>4. ? int(car.mainRoad) : -1);
        if(hit.distance*hit.distance+3.8<error.dot(error))
        {
            const auto heading=b.competitor && !b.finished ? (route.At(std::max(0.,b.progress-55.)).Centre()-p).heading() : car.heading;
            const Lane actual=Lane::From(hit,heading);
            if(actual.edge!=b.lane.edge)
            {
                b.lane=actual;
                b.commit=0;
                b.decision=0;
                b.goal=b.preferred;
            }
        }
    }
    car.mainRoad=b.lane.Road().main();
    b.lateral=(p-b.lane.Centre()).dot(b.lane.Dir().normal());
}
}

void RoadSession::MoveTraffic(double dt,const Car& player,const Car* guest,int guestModel)
{
    spawnDelay-=dt;
    if(phase!=Phase::Intro && spawnDelay<=0) { FillRoad(player,false); spawnDelay=.55; }
    for(int i=0;i<BotCount;++i)
    {
        auto& b=bots[i];
        if(phase==Phase::Intro && !b.intervening) continue;
        if(b.Wreck() && (b.Pos()-Point{player.x,player.y}).length()<510.) continue;
        b.retired=std::max(0.,b.retired-dt);
        if(!b.active) continue;
        b.impact=std::max(0.,b.impact-dt);
        b.stun=std::max(0.,b.stun-dt);
        b.memory=std::max(0.,b.memory-dt);
        b.caution=std::max(0.,b.caution-dt);
        b.decision-=dt;
        b.commit=float(std::max(0.,b.commit-dt));
        b.waiting=b.queued && b.body.speed<.5 ? float(std::min(45.,b.waiting+dt)) : 0.f;
        if(b.decision<=0) { Think(i,player,guest,guestModel); b.decision=.095+.028*unit(); }
        const bool civil=b.role==Role::Civilian;
        auto& car=b.body;
        const bool sliding=car.driftSide!=0;
        const Point forward=sliding ? car.Direction() : Point{std::cos(car.heading),std::sin(car.heading)};
        const double alignment=forward.dot(b.lane.Dir());
        const double turnSpeed=civil ? 4.5 : 5.6;
        const bool rejoining=b.competitor && !b.finished && route.At(b.progress).edge!=b.lane.edge;
        const bool tightTurn=(b.Responding() || rejoining) && std::abs(car.steer)>.50 && alignment<.90;
        const double desired=b.stun>0 ? 0 : (alignment<.48 || tightTurn) ? turnSpeed : b.held;
        const bool reverse=desired<0 || car.speed<0;
        const auto spec=b.Specs(profile);
        Tuning tune=spec.tune;
        const double velocity=car.speed;
        const double error=desired-velocity;
        const bool sprinting=b.Responding() || (b.competitor && !b.finished) || Suspect(i) || (b.role==Role::Racer && b.caution<=0);
        const bool clear=alignment>.994 && std::abs(car.steer)<.018 && std::abs(b.lateral-b.goal)<1.5;
        b.boosting=!civil && sprinting && clear && velocity>16 && error>3 && b.stun<=0 &&
                   b.impact<=0 && b.nitro>0 && (b.boosting || b.nitro>.55);
        if(b.boosting)
        {
            tune.boost=7.5;
            b.nitro=std::max(0.,b.nitro-dt);
            b.recharge=1.6f;
        }
        else if(b.recharge>0) b.recharge=float(std::max(0.,b.recharge-dt));
        else if(error>0 && b.stun<=0) b.nitro=std::min(spec.nitro,b.nitro+.18*dt);
        // A proportional pedal blends into engine braking. Only an emergency
        // uses full brake pressure. No artificial catch-up acceleration.
        const double gravity=-9.81*b.grade/std::sqrt(1.+b.grade*b.grade);
        const double coast=tune.coast+.0012*velocity*velocity;
        const double request=Limit(error*(civil ? 1.32 : 2.45),-tune.brake,civil ? 2.45 : 25.)-gravity;
        const double drive=std::max(.25,tune.Thrust(velocity));
        const double drag=tune.coast*Smooth(velocity/4.)+.0012*velocity*velocity;
        const bool braking=request< -coast || b.stun>0 || desired<.07;
        const double pedal=braking ? Limit((-request-coast)/std::max(.1,tune.brake-coast),0.,1.) :
            Limit((request+drag)/(drive+drag),0.,1.);
        const int steps=std::max(1,int(std::ceil(dt*120)));
        for(int j=0;j<steps;++j)
        {
            if(reverse)
            {
                const bool stop=desired>=0 || car.speed>0;
                const double throttle=Limit((2.6+gravity)/drive,.1,1.);
                car.speed=tune.Roll(car.speed,dt/steps,-1,stop,throttle,gravity);
                car.speed=std::max(-TrafficReverse,car.speed);
                continue;
            }
            const int gas=braking ? -1 : pedal>0 ? 1 : 0;
            const bool stop=b.stun>0 || b.emergency || (braking && (pedal>.997 || car.speed<.5));
            car.speed=tune.Roll(car.speed,dt/steps,gas,stop,pedal,gravity);
            car.speed=Limit(car.speed,0.,civil ? CivilMax : 142.);
        }

        // Pure pursuit on the chosen branch. Look farther ahead at speed and
        // throttle the steering rack so changes of mind cannot move a parked car.
        const bool tracking=b.Responding() && b.memory>0;
        const Point target=rejoining ? route.At(std::max(0.,b.progress-55.)).Centre() :
            tracking ? Traffic::SearchPoint(b) : Point{};
        const Point* follow=(tracking || rejoining) ? &target : nullptr;
        const int variant=civil ? i+1 : 0;
        const double look=civil && b.queued && b.goal<1.4 ? 3.7+.43*car.speed : Limit(4.8+car.speed*(civil ? .63 : .48),5.,40.);
        Lane aim=b.lane;
        aim.Advance(look,follow,variant);
        const double margin=std::min(aim.Road().startWidth,aim.Road().endWidth)-
            (civil ? .01*HalfWidthCm[b.model]+.48 : 2.1);
        const Point ray=aim.At(Limit(b.goal,-margin,margin))-b.Pos();
        const double axle=tune.axle;
        const double side=ray.dot(forward.normal());
        double angle=std::atan(2*axle*side/(tune.turnFactor*std::max(4.,ray.dot(ray))));
        if(reverse)
            angle=Limit(.75*std::remainder(car.heading-b.lane.Dir().heading(),2*Pi),-.32,.32);
        else if(alignment<-.94 || ray.dot(forward)<0 || tightTurn)
        {
            // Commit to one lock for the first half of a U-turn, even as
            // the target crosses from one side of the windscreen to the other.
            const double sign=alignment<-.94 ? b.lateral : std::abs(car.steer)>.31 ? car.steer : side;
            angle=std::copysign(.64,sign);
        }
        const double speed=(velocity+car.speed)*.5;
        const double grip=civil ? 5.6*tune.turnFactor : tune.CornerGrip(speed);
        const double rack=tune.SteeringLock(std::abs(speed));
        // The same steering gain and grip as the player, with a minimum
        // radius for the AI so full lock cannot pivot around one wheel.
        const double lock=std::min(rack,std::atan(axle/tune.turnFactor*
            std::min(1./3.35,grip/std::max(1.,speed*speed))));
        const double response=std::min({tune.response*Pi/180,civil ? 1.05 : 1.95,
                                       (civil ? 22. : 57.)*axle/std::max(1.,speed*speed)});
        // Limit outward velocity before reaching the far side of a pass.
        // Reserve room for the steering rack to unwind before the tyres
        // can generate full lateral acceleration in the opposite direction.
        if(!civil && speed>30. && alignment>.82 && !reverse && std::abs(car.slip)<.015)
        {
            const double across=speed*forward.dot(b.lane.Dir().normal());
            const double outward=std::abs(across);
            const double direction=std::copysign(1.,across);
            const double available=std::max(0.,margin-direction*b.lateral);
            const double delay=.16+.17*Limit(direction*car.steer/lock,0.,1.);
            const double excess=outward*delay+outward*outward/(2.*grip)-available;
            if(excess>0. && outward>2.8)
                angle=direction*std::min(direction*angle,-lock*Smooth(excess/1.65));
        }
        const double requested=Limit(angle,-lock,lock);
        const double correction=(requested-car.steer)*(1-std::exp(-(civil ? 11 : 14)*dt));
        car.steer+=Limit(correction,-response*dt,response*dt);
        const double spin=car.yawRate*Smooth(std::abs(speed)/4.);
        const double shock=Limit((sliding ? 0. : std::abs(car.slip)*7)+std::abs(spin),0,1);
        const double rolling=speed*dt;
        const double yaw=(tune.TurnRate(speed,Limit(car.steer,-lock,lock))*(1-.87*shock)+spin)*dt;
        const double motion=car.heading+yaw*.5+car.slip;
        const Point moved=b.Pos()+Point{std::cos(motion),std::sin(motion)}*rolling;
        car.heading=std::remainder(car.heading+yaw,2*Pi);
        // Rear slip rotates the body about its course. Keep the driver's
        // steering limited by the same axle, lock and grip as the player.
        const double effort=Limit(car.steer/std::max(.001,lock),-1.,1.);
        const bool initiateSlide=!civil && sprinting && speed>19 && b.impact<=0 && b.stun<=0 &&
            alignment>.80 && std::abs(effort)>.63 && shock<.1 && (sliding || std::sin(.83*clock+2*i)>.08);
        if(initiateSlide || sliding)
        {
            const double course=car.Course();
            car.driftSide=Approach(car.driftSide,initiateSlide ? effort : 0.,dt*(initiateSlide ? 2.9 : 4.8));
            car.slip=-.32*car.driftSide;
            car.heading=std::remainder(course-car.slip,2*Pi);
            car.speed=Approach(car.speed,0.,1.9*std::abs(car.driftSide)*dt);
        }
        else car.slip=std::abs(car.slip)>.0005 ? car.slip*std::exp(-4.9*dt) : 0;
        car.yawRate=std::abs(spin)>.003 ? spin*std::exp(-4.5*dt) : 0;
        car.railSpeed=0;
        Project(b,route,moved,follow,variant,dt);
        if(car.railSpeed>4 && b.impact<=0)
        {
            Hit(i,Contact::Damage(car.railSpeed),.12,false);
            b.impact=.6;
        }
        if(b.competitor && !b.finished && b.progress>=route.length)
        {
            b.finished=true;
            b.preferred=3.1;
        }
        if(b.finished && (b.Pos()-Point{player.x,player.y}).length()>930.) b.active=false;
        car.lateralG+=(Limit(yaw*speed/(9.81*dt),-1.25,1.25)-car.lateralG)*(1-std::exp(-9*dt));
        car.wheelAngle=std::remainder(car.wheelAngle+rolling/WheelRadius,2*Pi);
        car.longitudinalG=Limit((car.speed-velocity)/(9.81*dt),-1,1);
    }
    if(phase!=Phase::Intro) SeparateTraffic(dt);
}

// Keep the bot's path coordinate and its body together. Correcting just
// the visible transform would put the cars back inside each other next tick.
void RoadSession::Shift(Motorist& b,Point separation,Point impulse,double rotation)
{
    const Point dir{std::cos(b.body.heading),std::sin(b.body.heading)};
    const double change=impulse.dot(dir);
    const double old=b.body.speed;
    const double lateral=impulse.dot(dir.normal());
    if(std::abs(lateral)>.18 || rotation!=0)
    {
        b.body.driftSide=0;
        b.body.slip=Limit(b.body.slip+lateral/std::max(13.,old),-.48,.48);
        b.body.yawRate=Limit(b.body.yawRate+rotation,-2,2);
    }
    // Do not cancel a reverse manoeuvre when a bumper still touches the
    // car being backed away from or a contact is purely lateral.
    const double reverse=old<0 || b.held<0 ? -TrafficReverse : 0.;
    b.body.speed=Limit(old+change,reverse,b.role==Role::Civilian ? CivilMax : std::min(old+7.,115.));
    Project(b,route,b.Pos()+separation,nullptr,0);
    if(change< -1.)
    {
        b.body.longitudinalG=Limit(change*.14,-1.6,0);
        b.decision=0;
    }
}

void RoadSession::SeparateTraffic(double dt)
{
    // Broad phase first. Most pairs are hundreds of metres apart.
    for(int pass=0;pass<5;++pass)
    {
        bool any=false;
        for(int i=0;i<BotCount-1;++i)
        {
            auto& a=bots[i];
            if(!a.active && !a.Wreck()) continue;
            for(int j=i+1;j<BotCount;++j)
            {
                auto& b=bots[j];
                if((!b.active && (!a.active || !b.Wreck())) || std::abs(a.body.x-b.body.x)>10 || std::abs(a.body.y-b.body.y)>10) continue;
                const ContactBody first(a.body,a.model,a.Cop()),second(b.body,b.model,b.Cop());
                const auto hit=Contact::Sweep(first,second,pass ? 0. : dt);
                if(!hit || hit.depth<.001) continue;
                any=true;
                const double split=!a.active ? 0. : !b.active ? 1. : second.mass/(first.mass+second.mass);
                const auto push=hit.normal*(hit.depth+.008);
                const auto impulse=hit.normal*(hit.closing*(1+Contact::Restitution(hit.closing)));
                if(a.active) Shift(a,push*(-split),impulse*(-split),hit.Rotation(first,second,impulse*(-split)));
                if(b.active) Shift(b,push*(1-split),impulse*(1-split),hit.Rotation(second,first,impulse*(1-split)));
                if(hit.closing>1.5)
                {
                    const bool civilian=a.role==Role::Civilian || b.role==Role::Civilian;
                    const int ram=(!a.active || !b.active || civilian) ?
                        0 : hit.Rammer(first,second);
                    if(a.active && a.impact<=0 && ram!=1)
                    {
                        // Racer slots precede all patrol slots. A takedown
                        // by the player's supporting officer counts for the team.
                        const bool assist=phase!=Phase::Results && profile.police && b.active && b.Cop() && b.quarry==i;
                        Hit(i,Contact::VehicleDamage(hit.closing,split,ram,civilian),.18,assist);
                        a.impact=.9;
                    }
                    if(b.active && b.impact<=0 && ram!=-1) { Hit(j,Contact::VehicleDamage(hit.closing,1.-split,ram,civilian),.18,false); b.impact=.9; }
                    if(!a.active) break;
                }
                if(first.axis.dot(second.axis)<-.5)
                {
                    // Oncoming traffic steers right on its own side of the road.
                    a.goal=std::max(a.lateral,2.7); b.goal=std::max(b.lateral,2.7);
                    a.decision=b.decision=0;
                }
            }
        }
        if(!any) break;
    }
}
}
