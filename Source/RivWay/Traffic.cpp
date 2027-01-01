#include "RoadSession.h"
#include "TrafficPlanner.h"
#include "Pavement.h"

namespace RivWay
{
void RoadSession::Spawn(int i,Lane lane,double lateral,double speed,bool rival,int reserve)
{
    auto& b=bots[i];
    b={};
    const int patrolIndex=reserve>=0 ? reserve : i-CivilCount-RivalCount;
    b.role=reserve>=0 ? Role::Interceptor : i<CivilCount ? Role::Civilian : i<CivilCount+RivalCount ? Role::Racer :
        i==BotCount-1 ? Role::Enforcer : i==BotCount-2 ? Role::Interceptor : Role::Patrol;
    b.lane=lane;
    b.active=true;
    b.competitor=rival;
    b.lateral=b.goal=b.preferred=lateral;
    b.model=b.Cop() ? FirstCar(true)+(b.role==Role::Enforcer ? 3 :
        b.role==Role::Interceptor ? 6+int((unsigned(profile.selected+i))%4) : i%6) : int(Random()%ModelsPerCareer);
    if(rival || b.Cop())
    {
        b.upgradeFloor=Mission().tier==3 ? 3 : Mission().tier==2 ? 1 : 0;
        if(b.Cop() && Mission().tier==3)
            b.model=FirstCar(true)+ModelsPerCareer-UnitCount+patrolIndex;
        else if(b.Cop() && Mission().tier==2)
            b.model=std::max(b.model,FirstCar(true)+2+patrolIndex);
    }
    // Ambient units rotate through the full patrol garage. Mission
    // interceptors retain the tier-specific performance floor above.
    if(b.Cop() && Kind()==Event::Cruise) b.model=FirstCar(true)+int((seed/256u+7u*unsigned(i))%ModelsPerCareer);
    b.paint=Fleet[b.model].paint;
    if(b.role==Role::Civilian)
    {
        constexpr int colours[]={5,8,4,9,6,10,3,11};
        b.model=CarCount+int(Random()%CivilModels);
        const int tone=int(Random()%16);
        b.paint=tone<8 ? colours[tone] : CivilFleet[b.model-CarCount].paint;
    }
    else if(rival)
    {
        const int slot=i-CivilCount;
        // Grid opponents always come from the racer roster, including
        // when the driver is in the police garage's corresponding slot.
        const int selected=profile.selected%ModelsPerCareer;
        if(Kind()==Event::Intercept)
        {
            constexpr int models[]={0,4,9};
            b.model=models[Mission().tier-1];
        }
        else if(Mission().tier>=2)
        {
            // Raise the garage floor with difficulty. Never wrap from the
            // fastest car to the starter class or repeat the player's model.
            const int first=Mission().tier==3 ? ModelsPerCareer-RivalCount-1 : 2;
            const int lead=std::max(first,selected+1);
            b.model=lead+slot;
            if(b.model>=ModelsPerCareer) b.model=selected-1-(b.model-ModelsPerCareer);
        }
        else b.model=(selected+1+slot)%ModelsPerCareer;
        b.paint=Fleet[b.model].paint;
    }
    const auto spec=b.Specs(profile);
    b.cruise=b.role==Role::Civilian ? (38+34*unit())/3.6 : b.Cop() ? 25+unit()*10 : spec.top/3.6*(.82+unit()*.17);
    if(rival)
    {
        double pace=.875+.04*Mission().tier-.018*(i-CivilCount);
        // New drivers see a rolling field, often in a much faster class.
        // Leave room to catch it without altering the engine or the tyres.
        if(Kind()==Event::Race && Mission().tier==1) pace*=.85;
        if(Kind()==Event::Intercept) pace=.73+.079*Mission().tier;
        else if(RacePolice()) pace*=.93;
        b.cruise=spec.top/3.6*(Mission().tier==3 ? 1. : pace);
    }
    b.health=spec.armour; b.nitro=spec.nitro;
    b.body.speed=std::min({speed,b.cruise,spec.top/3.6});
    b.lane.Place(b.body,b.lateral);
}

void RoadSession::Arrival(Car& player,double dt,const Car* guest)
{
    // The surveyed start can be a junction. Traverse its incoming arm
    // backwards from the line so the approach and the course always meet.
    const auto& start=StartLine(event);
    const double initial=(previous-start.Centre()).dot(start.Dir());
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
    // Reserve the passing lanes from the entry pose. Reclassifying the
    // player's side while rolling would swap the pack across the road.
    const auto [centre,normal]=guide(initial);
    const double side=(previous-centre).dot(normal);
    if(dt>0. && !crash.Active())
    {
        // Unwind the rack before slowing down. Reapplying the held steering
        // lock at low speed used to tighten the turn into the passing lane.
        const double entry=IntroDuration-countdown;
        const double rack=profile.Specs().tune.TurnRate(player.speed,player.steer);
        const double response=std::exp(-10.*entry);
        const double yawRate=Limit(rack,-.56,.56)*response;
        player.yawRate+=(yawRate-player.yawRate)*(1.-std::exp(-11.*dt));
        const double yaw=Limit(player.yawRate,-1.5,1.5)*dt*Smooth(std::abs(player.speed)/2.);
        // Ease into a walking pace while the camera pans. A stationary
        // driver stays parked, and patrol impacts still change the motion.
        const double old=player.speed;
        const double crawl=Limit(old,0.,1.6);
        player.speed=crawl+(old-crawl)*std::exp(-1.35*dt);
        player.heading=std::remainder(player.heading+yaw,2.*Pi);
        player.slip*=std::exp(-5.*dt);
        player.steer=Approach(player.steer*std::exp(-7.*dt),0.,dt*.18);
        player.driftSide=Approach(player.driftSide,0.,dt*4.);
        player.lateralG*=std::exp(-8.*dt);
        player.longitudinalG*=std::exp(-8.*dt);
        player.brakeWindow=player.coastWindow=player.spinOut=0.;
        player.burnout=player.contact=false;
        player.railSpeed=player.scrapeWear=0.;
        const double ds=.5*(old+player.speed)*dt;
        const Point movement=player.Direction()*ds;
        player.x+=movement.x; player.y+=movement.y;
        player.RollWheels(ds,RollingRadius(profile.selected));
        if(ds!=0.) player.Confine(dt,{profile.selected,profile.police},movement);
    }
    const double along=(Point{player.x,player.y}-start.Centre()).dot(start.Dir());
    const double outer=side<0 ? 1. : -1.;
    for(int i=CivilCount;i<BotCount;++i)
    {
        auto& b=bots[i];
        if(!Arriving(b)) continue;
        const bool cop=b.Cop();
        const int slot=i-CivilCount-(cop ? RivalCount : 0);
        // Release the controls when the lead nose reaches the driver.
        // Blend in any rolling displacement over the shot, so a moving
        // player is never teleported to the surveyed starting line.
        const double roll=Limit(along-initial,-6.,36.)*Smooth(1.-countdown/IntroDuration);
        const double end=initial+roll+(cop ?
            (grid>0 ? -44. : -11.)-16.*slot : -.5-1.6*(slot%2)-11.5*(slot/2));
        // Integrate backwards from the hand-off. Every row is already
        // moving at road speed, even when still behind the starting line.
        const double exit=cop ? 36. : 37.;
        const double acceleration=(exit-(cop ? 15. : 18.))/IntroDuration;
        double speed=exit-acceleration*countdown;
        double s=end-.5*(speed+exit)*countdown;
        if(cop && !grid)
        {
            // A patrol arriving directly behind a suspect needs stopping
            // room. Accelerate into frame and brake over the final 42 m
            // rather than rear-ending a stationary player at 130 km/h.
            const double braking=std::min(2.,countdown);
            const double approach=countdown-braking;
            speed=10.+11.*braking-approach*14./(IntroDuration-2.);
            s=end-(10.+5.5*braking)*braking-.5*(speed+32.)*approach;
        }
        const auto lane=line(s);
        const Point before=b.Pos();
        const double angle=b.body.heading;
        // Leave a corridor around the player's actual pose and spread
        // out into the racing lanes only after passing the nose.
        if(!cop) b.preferred=outer*(slot%2 ? -2.4 : 2.4);
        double passing=cop ? b.preferred : outer*(slot%2 ? (std::abs(side)<1.9 ? -5.15 : 2.1) : 5.15);
        // A visiting driver may already occupy the passing lane. Predict
        // the crossing on the curved approach, including lateral motion.
        const bool brakingUnit=cop && !grid;
        if(guest && dt>0.)
        {
            const Point other{guest->x,guest->y};
            const auto delta=other-lane.Centre();
            const double gap=delta.dot(lane.Dir());
            if(gap>(brakingUnit ? -7. : 0.) && gap<(brakingUnit ? 74. : speed*2.1) &&
               delta.dot(delta)<80.*80. && (guest->mainRoad==lane.Road().main() || DeckRise(other)<3.1))
            {
                const auto motion=guest->Direction()*guest->speed;
                const double closure=speed-motion.dot(lane.Dir());
                const double time=Limit(gap/std::max(1.,closure),0.,.8);
                const auto future=other+motion*time;
                const auto [mid,right]=guide(s+(future-lane.Centre()).dot(lane.Dir()));
                const double sideOfRoad=(future-mid).dot(right);
                const double bend=std::abs(guest->Direction().dot(right));
                if(brakingUnit)
                {
                    // Patrols keep their braking point behind the leader.
                    if(std::abs(sideOfRoad-passing)<3.1)
                        passing=std::abs(sideOfRoad)<.6 ? std::copysign(3.8,passing) : -std::copysign(3.6,sideOfRoad);
                }
                else if(closure>0. && std::abs(sideOfRoad-passing)<2.85+1.7*bend)
                {
                    // Give control to the regular driving AI early instead
                    // of forcing a second car through a blocked lane.
                    b.intervening=true;
                    b.decision=0.;
                    continue;
                }
            }
        }
        if(brakingUnit && dt>0.) passing=Approach(b.goal,passing,dt*4.8);
        auto path=[&](double distance)
        {
            const double lateral=passing+(b.preferred-passing)*Smooth((distance-along-9.)/36.);
            const auto [mid,right]=guide(distance);
            return mid+right*lateral;
        };
        const Point pos=path(s);
        b.lane=lane;
        if(!cop) b.progress=s;
        b.body.x=pos.x; b.body.y=pos.y; b.body.mainRoad=lane.Road().main();
        b.body.heading=(path(s+1.)-path(s-1.)).heading();
        b.lateral=b.goal=(pos-lane.Centre()).dot(lane.Dir().normal());
        if(brakingUnit)
        {
            if(dt>0. && guest)
            {
                const double turn=std::remainder((pos-before).heading()-angle,2.*Pi);
                b.body.heading=std::remainder(angle+Limit(turn,-1.1*dt,1.1*dt),2.*Pi);
            }
            b.goal=passing;
        }
        b.body.speed=speed;
        b.held=speed+4.;
        b.decision=.13+.01*slot;
        if(dt>0)
        {
            const double travel=(b.Pos()-before).length();
            b.body.RollWheels(travel,RollingRadius(b.model));
            const double yaw=std::remainder(b.body.heading-angle,2*Pi);
            b.body.steer=Limit(std::atan(Fleet[b.model].wheelbase*yaw/std::max(.05,travel)),-.45,.45);
        }
    }
}

void RoadSession::FillRoad(const Car& player,bool initial,const Car* guest)
{
    const Point owner{player.x,player.y};
    const Point visitor=guest ? Point{guest->x,guest->y} : owner;
    // The host owns one pool. When the drivers split, distribute ambient
    // traffic over both roads without recycling a car in either view.
    const bool split=guest && (visitor-owner).length()>(apart ? 570. : 710.);
    const auto here=Lane::Under(player);
    const auto there=split ? Lane::Under(*guest) : here;
    const int police=ActivePolice();
    for(int i=0;i<BotCount;++i)
    {
        auto& b=bots[i];
        if(b.competitor || b.retired>0 || Guarding(b) || (b.active && Suspect(i))) continue;
        const bool extraGuest=i%2==1;
        const int extraSlot=2+(i-(CivilCount-UnitCount))/2;
        const bool reserve=split && Motorist::Reserve(i) && (extraGuest ? remotePursuit : Pursuing()) &&
            Units(DistrictHeat(extraGuest))>extraSlot;
        const bool civil=i<CivilCount && !reserve,unitCar=i>=CivilCount+RivalCount || reserve;
        const bool guestRoad=split && (civil ? (i/4)%2==1 :
            unitCar ? (reserve ? extraGuest : (i-CivilCount-RivalCount)%2==1) :
            i==CivilCount+1 || i==CivilCount+2);
        const auto p=guestRoad ? visitor : owner;
        const auto second=guestRoad ? owner : visitor;
        if(b.active && ((b.Pos()-p).length()<(b.chasing ? 780 : 930) ||
            (guest && (b.Pos()-second).length()<(split ? 620. : 930.)))) continue;
        b.active=false;
        // Leave a dispatch slot free when all other officers are occupied.
        if(Motorist::Reserve(i) && i>=CivilCount-(split?2:1) &&
           (Pursuing() || remotePursuit) && std::max(heat,remoteHeat)>=4 &&
           !traps[(split && extraGuest ? Trap::Area : 0)+3].remaining) continue;
        if(Suspect(i)) suspects&=~(1<<(i-CivilCount));
        if(!civil && !unitCar && Kind()!=Event::Cruise) continue;
        // Ordinary races can attract a patrol, but full pursuit teams and
        // heavy interceptors are reserved for hot pursuits and the open road.
        const bool hot=Kind()==Event::Pursuit;
        const bool wanted=guestRoad ? remotePursuit : (Pursuing() || (!split && remotePursuit));
        const int level=DistrictHeat(guestRoad);
        const int slot=reserve ? extraSlot : (i-CivilCount-RivalCount)/(split?2:1);
        const int opening=hot ? UnitCount : Kind()==Event::Escape ? Mission().tier : RacePolice() ? 2 : 1;
        const int capacity=SoloIntercept() ? 0 : wanted ? std::max(opening,Units(level)) : split ? 1 : 2;
        if(unitCar && (Kind()==Event::Response || Kind()==Event::Trial || Kind()==Event::Duel ||
            slot>=capacity)) continue;
        const int unitIndex=reserve ? extraSlot : i-CivilCount-RivalCount;
        // Keep the approach clear of ambient traffic while the rolling
        // grid and its pursuing patrols pass through the start zone.
        const bool ambush=unitCar && hot && !guestRoad && unitIndex>=2;
        const bool backup=unitCar && !profile.police && wanted && !ambush &&
            (guestRoad || initial || (police>0 && escape<=0) || hot || remotePursuit);
        if(unitCar && !profile.police && wanted && !backup && !ambush) continue;
        for(int attempt=0;attempt<7;++attempt)
        {
            // The distance travelled around a small circuit can be 800 m
            // while the proposed spawn is still in view. Try another arm
            // and the opposite direction before dropping a traffic slot.
            const bool retry=civil && !initial && attempt>=4;
            const double sign=((i%4>=2)!=retry) ? -1. : 1.;
            double distance=sign*(430+unit()*395);
            if(initial && civil)
                distance=sign*((phase==Phase::Intro ? 355 : 74)+(i/2)*83+(i%2)*38+unit()*22);
            if(initial && !civil && !unitCar)
                distance=i==CivilCount ? 32 : sign*(90+(i-CivilCount)*73);
            // Give the grid room to fan out before meeting an oncoming patrol.
            if(initial && unitCar) distance=(Racing() ? 360. : 142.)+(i-CivilCount-RivalCount)*180;
            if(backup) distance=initial ? -48-17*unitIndex :
                ((i%2==0) ? -210-unit()*90 : 310+unit()*110);
            if(initial && unitCar && RacePolice()) distance=-23-17*unitIndex;
            if(ambush) distance=370.+320.*(unitIndex-2);
            if(attempt) distance+=std::copysign(10+unit()*105,distance);
            Lane at=guestRoad ? there : here;
            if(distance<0) at.Reverse();
            at.Advance(std::abs(distance),nullptr,civil ? i+1+(retry ? attempt-3 : 0) : 0);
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
            if((place-p).length()<(initial ? 13 : backup ? 160 : 312) ||
               (guest && (place-second).length()<312.)) continue;
            bool clear=true;
            for(const auto& other:bots)
                if((other.active || other.Retained()) && (other.Pos()-place).length()<11) { clear=false; break; }
            if(!clear) continue;
            Spawn(i,at,offset,initial && backup ? 0 : backup ? std::max(32.,player.speed) :
                (i==CivilCount && initial ? 12. : 55.),false,reserve ? extraSlot : -1);
            b.chasing=backup;
            b.guestTarget=guestRoad && backup;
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
    if(SoloIntercept() || unitCar.chasing || (Kind()!=Event::Cruise && Kind()!=Event::Pursuit && !RacePolice()))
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
        for(int k=CivilCount-UnitCount;k<BotCount;++k)
            if(k!=i && bots[k].active && bots[k].quarry==id) assigned=true;
        if(!assigned || (profile.police && (Suspect(id) || racing))) { unitCar.quarry=id; nearest=range; }
    }
}
namespace
{
Point ReturnTarget(const RaceRoute& route,double progress)
{
    const auto anchor=route.At(progress);
    const auto point=anchor.Centre();
    // A crossing is still drivable when the road centrelines do not
    // share a vertex. A ramp diverging from the same road instead
    // needs a target before the split, back on the shared approach.
    const auto cross=Nearest(point,anchor.Road().route,false,DeckRise(point)>3.1 ? int(anchor.Road().main()) : -1);
    if(cross.segment && cross.distance<cross.halfWidth && std::abs(cross.dir.dot(anchor.Dir()))<.85)
        return point;
    return route.At(std::max(0.,progress-55.)).Centre();
}
}
void RoadSession::Think(int i,const Car& player,const Car* guest,int guestModel,bool reacted)
{
    auto& b=bots[i];
    if(b.Cop()) Patrol(i);
    const bool civil=b.role==Role::Civilian;
    const auto& target=b.quarry>=0 ? bots[b.quarry].body : b.guestTarget && guest ? *guest : player;
    const Point p=b.Pos(),axis=b.lane.Dir(),right=axis.normal();
    b.freePursuit=false;
    const bool visible=Traffic::Visible(b.body,target,b.Cop()) ||
        (b.Responding() && Traffic::WithinReach(b.body,target,55.));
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
        // Approach a stopped suspect fast enough to make contact, then
        // pin the vehicle. Budget for the next scan and brake response so
        // even the second unit can stop instead of launching the suspect.
        if(visible && b.chasing && std::abs(target.speed)<3.6 && gap>0.)
        {
            const double room=std::max(0.,gap-5.-.25*b.body.speed);
            pace=std::min(pace,std::sqrt(8.*8.+1.7*spec.tune.brake*room));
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
        if(b.competitor && !b.finished && Racing() && Mission().tier<3)
            pace=std::min(spec.top/3.6,pace*(1+Limit((progress-b.progress)/2600,-.07,.06)));
        bool fleeing=Suspect(i) || (RacePolice() && b.competitor && !b.finished);
        const Car* threat=profile.police && visible ? &player : nullptr;
        for(int k=CivilCount-UnitCount;k<BotCount;++k)
        {
            const auto& cop=bots[k];
            if(!cop.active || !cop.Cop() || !Traffic::Visible(b.body,cop.body)) continue;
            if(!threat || (cop.Pos()-p).length()<(Point{threat->x,threat->y}-p).length()) threat=&cop.body;
            if(cop.quarry==i) fleeing=true;
        }
        if(fleeing)
        {
            if(!b.competitor) pace=spec.top/3.6;
            if(threat && b.commit<=0)
            {
                const auto relative=Point{threat->x,threat->y}-p;
                const auto approach=threat->Direction()*threat->speed-b.body.Direction()*b.body.speed;
                const double closest=Limit(-relative.dot(approach)/std::max(1.,approach.dot(approach)),0.,1.45);
                const auto near=relative+approach*closest;
                if(std::abs(near.dot(axis))<21. && std::abs(near.dot(right))<4.5)
                    desired=near.dot(right)>0. ? -3.4 : 3.4;
            }
        }
        else if(!b.competitor)
        {
            if(threat) b.caution=3.;
            if(b.caution>0)
            {
                desired=3.1;
                pace=std::min(pace,SpeedLimit(b.body)*.94);
            }
        }
    }

    const bool rejoining=b.competitor && !b.finished && route.At(b.progress).edge!=b.lane.edge;
    const Point merge=rejoining ? ReturnTarget(route,b.progress) : Point{};
    if(rejoining)
    {
        desired=0.;
        pace=std::min(pace,18.);
    }
    const bool racing=b.competitor && !b.finished && !rejoining;
    const int tier=(racing || tracking) && phase==Phase::Running ? Mission().tier : 0;
    // A hard rival may request the same higher limiter as the player.
    // Actual wheel torque and top speed still come from the fuelled car.
    if(tier==3 && racing && b.nitro>0)
        pace=(spec.top+4*Nitrous::Power())/3.6;
    const Traffic::Preview road(b,spec,pace,rejoining ? &merge : tracking ? &quarry : nullptr,civil || b.role==Role::Racer ? i+1 : 0,tier,
                                racing ? &route : nullptr);
    if(racing && tier>=2 && desired==b.preferred) desired=road.RacingLine(desired);
    if(b.backOut<0.) desired=b.exitLine;
    Traffic::Survey scan(b,road,spec,desired);
    // Only a pursuing unit can close on its intended target. The visitor
    // is a real occupied lane, just like the local car.
    if(!b.chasing || b.guestTarget || phase==Phase::Results) scan.Observe(player,profile.selected);
    if(guest && !(b.chasing && b.guestTarget))
    {
        // The visiting driver still has live controls during the pan.
        // Leave a reaction interval for movement within the rolling grid.
        const double room=phase==Phase::Intro && b.competitor ? std::min(.75,.14*std::abs(guest->speed)) : 0.;
        scan.Observe(*guest,guestModel,nullptr,room);
    }
    for(int k=0;k<BotCount;++k)
    {
        const auto& other=bots[k];
        if(k!=i && k!=b.quarry && (other.active || other.Retained()))
            scan.Observe(other.body,other.model,&other);
    }
    // Respect the driver's sightline and reaction distance. A strip
    // immediately around a blind bend must not trigger an early swerve.
    for(int j=0;j<Trap::Count;++j)
    {
        const auto& t=traps[j];
        if(t.remaining<=0 || (!t.spikes && !Trap::Cruiser(j))) continue;
        const auto delta=t.pos-b.Pos();
        const double d=delta.length();
        if(d>164. || d<.1 || delta.dot(b.body.Direction())<.76*d) continue;
        if(t.spikes)
        {
            // A commuter needs longer to recognise a low strip. React only
            // inside a plausible sight range and with room left to steer.
            if(civil && (d>42. || d<7.+b.body.speed*1.05)) continue;
            if(!t.Armed() || d<6.+b.body.speed*.56 || (t.main!=b.body.mainRoad && DeckRise(t.pos)>3.1)) continue;
            bool blind=false;
            const double eye=Pavement::Height(b.Pos(),b.body.mainRoad)+1.12;
            const double ground=Pavement::Height(t.pos,t.main)+.18;
            for(double u=5./d;u<1.;u+=5./d)
            {
                const auto sample=b.Pos()+delta*u;
                const auto span=DrivingRoad(sample,t.main);
                if(span.distance>span.halfWidth+.3 || Pavement::Height(sample,t.main)>eye+(ground-eye)*u+.1)
                { blind=true; break; }
            }
            if(blind) continue;
        }
        scan.Observe(t.Parked(),Trap::ParkedModel,nullptr,t.spikes ? t.Radius()-2.5 : 0.);
    }
    // A police blockade can be perpendicular to the lane and therefore
    // invisible to the ordinary same-lane queuing test. Check in body space.
    if(!b.finished && b.stun<=0 && b.body.speed<2.4)
    {
        const Point nose{std::cos(b.body.heading),std::sin(b.body.heading)};
        // At a fork the car can be pinned nose-first to a bank while
        // the lane survey sees an empty road. Check clearance along
        // the actual chassis, including stopped traffic of either role.
        const bool wedged=b.waiting>1.2 && (b.body.contact || std::abs(b.lateral)>road.margin ||
            nose.dot(b.lane.Dir())<.3);
        bool blocked=wedged,rearClear=wedged || scan.backRoom>2.1;
        double bias=0.;
        auto probe=[&](const Car& other,bool officer)
        {
            if(!Traffic::WithinReach(b.body,other,14.)) return;
            const auto delta=Point{other.x,other.y}-p;
            const double x=delta.dot(nose),y=delta.dot(nose.normal());
            const double width=2.15+1.45*std::abs(std::sin(other.heading-b.body.heading));
            if(std::abs(y)>width+.35) return;
            if(x<0. && -x<7.2+std::max(0.,other.speed*other.Direction().dot(nose))*.7) rearClear=false;
            if((wedged || (officer && b.role==Role::Racer)) && x>1. && x<8.3 && std::abs(other.speed)<6.)
            {
                blocked=true;
                bias+=y;
            }
        };
        probe(player,profile.police);
        if(guest) probe(*guest,profile.police);
        for(const auto& other:bots)
            if(&other!=&b && (other.active || other.Retained())) probe(other.body,other.active && other.Cop());
        if(blocked && b.backOut==0. && (wedged || Suspect(i) || b.competitor || Traffic::Visible(b.body,player)) &&
           (b.waiting>.21 || b.impact>0. || b.body.speed<.4))
        {
            b.exitLine=(std::abs(bias)>.45 ? -std::copysign(1.,bias) : b.lateral>0 ? -1. : 1.)*
                std::min(3.85,road.margin);
            b.backOut=1.96;
        }
        if(b.backOut>0.)
        {
            if(rearClear && !RoadsideContact::Find(p,p-nose*2.2,nose,{b.model,b.Cop()},b.body.mainRoad))
            {
                b.held=-TrafficReverse;
                b.queued=true;
                b.emergency=b.boosting=false;
                b.goal=b.exitLine;
                return;
            }
            b.backOut=-1.1;
            b.held=0.; b.emergency=b.queued=true;
            return;
        }
    }
    const auto choice=scan.Choose();
    // Keep the previous pedals and line during the perception interval.
    // Re-scan when it ends so a car that already cleared our lane won't
    // provoke a late swerve. Negative decision times persist in saves.
    if(!reacted && (scan.hazard || scan.stopNow || scan.yielding) && b.body.speed>4. &&
       b.impact<=0 && !b.emergency && !b.queued && b.commit<=0 &&
       (std::abs(choice.offset-b.goal)>1.2 || choice.speed<b.body.speed-2.))
    {
        b.decision=-(.13+.04*unit());
        if(b.held<=0) b.held=b.body.speed;
        return;
    }
    if(std::abs(choice.offset-b.goal)>1.2)
        b.commit=civil ? 4.5f : tier==3 ? .78f : 1.16f;
    b.goal=choice.offset;
    b.held=choice.speed;
    // A stopped car facing a barrier needs room to steer back in.
    // Reverse only when the rear is clear, then retry the merge.
    if(!civil && std::abs(b.lateral)>road.margin && scan.backRoom>6. &&
       b.waiting>.85f && b.waiting<2.35f && !scan.stopNow)
        b.held=-TrafficReverse;
    b.queued=scan.stopped || (scan.holdRight && choice.speed<.25) || choice.speed<0 ||
        (!civil && b.body.contact && std::abs(b.lateral)>road.margin) || b.held<0;
    b.emergency=scan.stopNow;
    if(!tracking || !b.Cop() || !visible || b.backOut>0. || b.stun>0.) return;
    const double distance=to.length();
    const auto ground=DrivingRoad(quarry,target.mainRoad);
    const bool outside=ground.distance>ground.halfWidth-2. || std::abs(b.lateral)>road.margin;
    if(distance> (outside ? 175. : 36.) || distance<.2) return;
    // Chase in world coordinates through open shoulders, fields and service
    // lanes. Sweep the same chassis as the player before taking a shortcut.
    const auto intercept=quarry+b.seenVelocity*Limit(distance/55.,0.,.6);
    const auto direct=intercept-p;
    const double length=direct.length();
    if(length<.2) return;
    const auto heading=direct.heading();
    const auto clearance=std::min(length,Limit(12.+std::abs(b.body.speed)*1.45,16.,72.));
    for(double offset:{0.,.33,-.33,.68,-.68,1.1,-1.1})
    {
        if(!outside && offset!=0.) break;
        const Point dir{std::cos(heading+offset),std::sin(heading+offset)};
        if(RoadsideContact::Find(p,p+dir*clearance,dir,{b.model,true},b.body.mainRoad)) continue;
        bool blocked=false;
        for(int j=0;j<BotCount;++j)
        {
            const auto& other=bots[j];
            if(j==i || j==b.quarry || (!other.active && !other.Retained())) continue;
            const auto d=other.Pos()-p;
            if(d.dot(dir)>0. && d.dot(dir)<clearance && std::abs(d.dot(dir.normal()))<2.45)
            { blocked=true; break; }
        }
        if(blocked) continue;
        b.freePursuit=true;
        b.pursuitAim=p+dir*length;
        const double closing=std::max(0.,b.seenVelocity.dot(dir));
        const double room=std::max(0.,distance-4.3);
        b.held=std::min(spec.top/3.6,closing+std::min(room*1.7,std::sqrt(1.45*spec.tune.brake*room)));
        if(offset!=0.) b.held=std::min(b.held,13.);
        b.queued=b.emergency=false;
        break;
    }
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
    if(b.Retained())
    {
        // Keep a world-space resting point without advancing a race gate.
        const auto road=Nearest(p,-1,false,DeckRise(p)>4. ? int(car.mainRoad) : -1);
        b.lane=Lane::From(road,car.heading);
        car.mainRoad=b.lane.Road().main();
        b.lateral=(p-b.lane.Centre()).dot(b.lane.Dir().normal());
        return;
    }
    // A rival rammed onto another arm must physically drive back. The
    // race distance stays frozen until its tyres reach the original course.
    // The navigation and race spans are both in the existing save state.
    const bool rejoining=b.competitor && !b.finished && route.At(b.progress).edge!=b.lane.edge;
    if(rejoining)
    {
        const auto anchor=route.At(b.progress);
        const auto near=Nearest(p,-1,false,DeckRise(p)>4. ? int(car.mainRoad) : -1);
        const auto preview=ReturnTarget(route,b.progress);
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
    if(remaining<12 && advance<remaining)
    {
        Lane next=b.lane;
        if(b.competitor && !b.finished) next=route.At(b.progress+remaining+.00001);
        else next.Advance(remaining+.00001,target,variant);
        const double beyond=(p-next.Centre()).dot(next.Dir());
        const auto nose=Point{std::cos(car.heading),std::sin(car.heading)};
        const double turn=dir.dot(next.Dir());
        const bool committed=turn<.45 && beyond>-.5 && remaining-advance<8. &&
            nose.dot(next.Dir())>nose.dot(dir)+.045;
        // A turning car cuts the vertex. Once its front points down the
        // exit, project there even when the turn is sharper than 117°.
        if(committed || (advance>=0 && beyond>remaining-advance && turn>-.45))
            advance=remaining+.00001+std::max(0.,beyond);
    }
    if(b.competitor && !b.finished)
    {
        b.progress=Limit(b.progress+advance,std::min(0.,b.progress),route.length+200);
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
            const auto heading=b.competitor && !b.finished ? (ReturnTarget(route,b.progress)-p).heading() : car.heading;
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
    if(phase!=Phase::Intro && spawnDelay<=0) { FillRoad(player,false,guest); spawnDelay=.55; }
    const auto nearby=[&](Point p,double range)
    {
        return (p-Point{player.x,player.y}).length()<range ||
            (guest && (p-Point{guest->x,guest->y}).length()<range);
    };
    for(int i=0;i<BotCount;++i)
    {
        auto& b=bots[i];
        if((phase==Phase::Intro && !b.intervening) || Guarding(b)) continue;
        if(b.Retained())
        {
            b.retired=nearby(b.Pos(),525.) ? std::max(1.,b.retired-dt) : 0.;
            if(!b.retired) continue;
            b.impact=std::max(0.,b.impact-dt);
            auto& shell=b.body;
            if(shell.speed!=0. || shell.yawRate!=0. || shell.blast.dot(shell.blast)>0.)
            {
                // Locked, damaged wheels resist both sliding and rotation.
                // Keep the velocity in world space while the shell rotates.
                const double before=shell.speed;
                const Point course=shell.Direction();
                const double yaw=shell.yawRate*dt;
                shell.heading=std::remainder(shell.heading+yaw,2.*Pi);
                shell.slip=std::remainder(shell.slip-yaw,2.*Pi);
                shell.yawRate=Approach(shell.yawRate,0.,dt*(2.3+3.*std::abs(shell.yawRate)));
                // Scrub on the locked wheels. At speed the wreck glides on
                // its incoming vector, independently of the direction it faces.
                const double drag=6.2+2.1*std::min(5.,std::abs(before))+.003*before*before;
                shell.speed=Approach(before,0.,dt*drag);
                shell.railSpeed=shell.scrapeWear=0.;
                Project(b,route,b.Pos()+course*((before+shell.speed)*.5*dt)+shell.BlastStep(dt),nullptr,0,dt);
                if(!shell.speed) shell.slip=0.;
            }
            continue;
        }
        b.retired=std::max(0.,b.retired-dt);
        if(!b.active) continue;
        b.impact=std::max(0.,b.impact-dt);
        b.body.RollTyres(dt);
        b.stun=std::max(0.,b.stun-dt);
        b.memory=std::max(0.,b.memory-dt);
        b.caution=std::max(0.,b.caution-dt);
        const bool reacting=b.decision<0.;
        b.decision=Approach(b.decision,0.,dt);
        b.commit=float(std::max(0.,b.commit-dt));
        if(b.backOut>0. && (b.backOut-=dt)<=0.)
        {
            // Unwind the rack into a different line before another attempt.
            b.backOut=-2.1;
            b.goal=b.exitLine;
            b.decision=0.;
        }
        else if(b.backOut<0.) b.backOut=std::min(0.,b.backOut+dt);
        const bool pinned=b.held>1. && b.stun<=0 &&
            (b.body.contact || std::abs(b.lateral)>5. || b.body.Direction().dot(b.lane.Dir())<.3);
        b.waiting=(b.queued || pinned) && b.body.speed<.5 ? float(std::min(45.,b.waiting+dt)) : 0.f;
        const bool expert=phase==Phase::Running && Mission().tier==3 &&
            ((b.competitor && !b.finished) || b.Responding());
        if(b.decision==0)
        {
            Think(i,player,guest,guestModel,reacting);
            if(b.decision==0) b.decision=(expert ? .055 : .095)+.028*unit();
        }
        const bool civil=b.role==Role::Civilian;
        auto& car=b.body;
        const bool sliding=car.driftSide!=0;
        // A glancing contact leaves velocity tangent to the rail but the
        // nose still pointing into it. Keep steering authority to pull away.
        const bool gliding=!sliding && car.contact && car.speed>0 && std::abs(car.slip)>.001;
        const Point forward=sliding ? car.Direction() : Point{std::cos(car.heading),std::sin(car.heading)};
        const bool pursue=b.freePursuit && b.Responding() && b.memory>0 && !civil && b.stun<=0 && b.backOut<=0.;
        const Point intercept=b.pursuitAim-b.Pos();
        const double alignment=pursue ? forward.dot(intercept)/std::max(.1,intercept.length()) : forward.dot(b.lane.Dir());
        const double turnSpeed=civil ? 4.5 : 5.6;
        const bool rejoining=b.competitor && !b.finished && route.At(b.progress).edge!=b.lane.edge;
        const bool tightTurn=(b.Responding() || rejoining || b.role==Role::Racer) && std::abs(car.steer)>.50 && alignment<.90;
        // The moment the centre passes the intersection the preview sees
        // a straight exit. Wait for the tyres to point down it before
        // rolling back on the throttle.
        const double corner=b.competitor && !b.finished && alignment<.95 && !rejoining ?
            std::min(b.held,7.+10.*Smooth((alignment-.67)/.28)) : b.held;
        double desired=b.stun>0 ? 0 : (alignment<.48 || tightTurn) ? turnSpeed : corner;
        // A car released early for an evasive manoeuvre keeps the pace
        // of the rolling pack until the players get control.
        if(phase==Phase::Intro && b.competitor)
            desired=std::min(desired,38.-19.*countdown/IntroDuration);
        // After a side impact the target may be far ahead while our
        // tyres are sliding towards the shoulder. Scrub that motion
        // before trying to catch up or fire the nitro again.
        if(!pursue && !civil && car.speed>4. && desired>turnSpeed)
        {
            const double room=std::min(b.lane.Road().startWidth,b.lane.Road().endWidth)-1.8;
            const double outward=car.speed*car.Direction().dot(b.lane.Dir().normal())*
                std::copysign(1.,b.lateral);
            const bool shaken=car.impactTime>0. || b.impact>0. || std::abs(b.lateral)>room;
            if(shaken && outward>2. && std::abs(b.lateral)+.67*outward>room)
                desired=turnSpeed;
        }
        if(b.backOut>0. && b.stun<=0. && b.held<0.) desired=-TrafficReverse;
        const bool reverse=desired<0 || car.speed<0;
        const auto spec=b.Specs(profile);
        Tuning tune=car.TyreTune(spec.tune);
        const double velocity=car.speed;
        const double error=desired-velocity;
        const bool sprinting=b.Responding() || (b.competitor && !b.finished) || Suspect(i) || (b.role==Role::Racer && b.caution<=0);
        const bool tracking=b.Responding() && b.memory>0;
        const Point target=rejoining ? ReturnTarget(route,b.progress) :
            tracking ? Traffic::SearchPoint(b) : Point{};
        const Point* follow=(tracking || rejoining) ? &target : nullptr;
        // Measure the turn over two chords, independent of the steering
        // correction used for passing or a single survey segment.
        const int variant=civil || b.role==Role::Racer ? i+1 : 0;
        const bool shortcut=b.competitor && !b.finished && !rejoining;
        double bend=0.,load=0.;
        if(sprinting && velocity>12.)
        {
            const double span=Limit(velocity*.43,13.,38.);
            auto path=b.lane;
            if(shortcut) path=route.At(b.progress+span);
            else path.Advance(span,follow,variant);
            const auto mid=path.Centre();
            if(shortcut) path=route.At(b.progress+span*2.);
            else path.Advance(span,follow,variant);
            bend=(mid-b.lane.Centre()).normal().dot(path.Centre()-mid)/(span*span);
            load=bend*velocity*velocity/(span*std::max(.1,tune.CornerGrip(velocity)));
        }
        // Save a useful charge for the exit. The speed request already
        // includes the next braking point and any slower traffic ahead.
        const bool clear=!pursue && alignment>.991 && std::abs(car.steer)<.022 && std::abs(b.lateral-b.goal)<(b.boosting ? 3. : 1.85) &&
            std::abs(load)<(b.boosting ? .76 : .48) &&
            !sliding && !b.emergency && !b.queued && !rejoining;
        const bool reserve=b.nitro>=(expert ? .95 : 1.3) || (b.competitor && route.length-b.progress<160. && b.nitro>.2);
        b.boosting=!civil && car.flatTime<=0 && sprinting && clear && velocity>(expert ? 12. : 16.) && b.stun<=0 &&
                   b.impact<=0 && b.nitro>0 && balance.boost>0 &&
                   (b.boosting ? error>1.2 : reserve && b.recharge<1.1 && error>std::max(5.,tune.Thrust(velocity)*.52));
        if(b.boosting)
        {
            tune.boost=Nitrous::Power()*(b.Cop() ? 2. : 1.);
            b.nitro=std::max(0.,b.nitro-dt);
            b.recharge=float(Nitrous::Delay);
        }
        // A proportional pedal blends into engine braking. Only an emergency
        // uses full brake pressure. No artificial catch-up acceleration.
        // Sample grade at the physics tick, not the slower navigation tick.
        // Otherwise the previous downhill can keep driving us up a crest.
        const double grade=Gradient(b.Pos(),car.mainRoad).dot(car.Direction());
        b.grade=float(Limit(grade,-.6,.6));
        const double incline=1./std::sqrt(1.+grade*grade);
        const double gravity=-9.81*grade*incline;
        const double coast=tune.coast+.0012*velocity*velocity;
        const double drive=std::max(.25,tune.Thrust(velocity));
        // The ordinary pedal ceiling clips patrol nitrous at mid-speed.
        // Allow full wheel thrust on a clear straight, still lifting as
        // the speed plan approaches a curve or slower traffic.
        const double ceiling=b.boosting ? std::max(25.,drive+gravity) : civil ? 2.45 : 25.;
        const double request=Limit(error*(civil ? 1.32 : 2.45),-tune.brake,ceiling)-gravity;
        const double drag=tune.coast*Smooth(velocity/4.)+.0012*velocity*velocity;
        const bool braking=request< -coast || b.stun>0 || desired<.07;
        const double pedal=braking ? Limit((-request-coast)/std::max(.1,tune.brake-coast),0.,1.) :
            Limit((request+drag)/(drive+drag),0.,1.);
        if(!civil && !b.boosting)
        {
            if(b.recharge>0) b.recharge=float(std::max(0.,b.recharge-dt));
            else if(!braking && !reverse && pedal>0 && b.stun<=0)
                b.nitro=std::min(spec.nitro,b.nitro+Nitrous::Refill*dt);
        }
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
            if(car.impactTime<=0.)
                car.speed=Approach(car.speed,0.,Tuning::SideLoss(car.speed,car.slip)*dt/steps);
            car.speed=Limit(car.speed,0.,std::min(tune.top/3.6,civil ? CivilMax : spec.top/3.6));
        }

        // Pure pursuit on the chosen branch. Look farther ahead at speed and
        // throttle the steering rack so changes of mind cannot move a parked car.
        // A short steering target saturates the rack during fast passes.
        // Look through the bend so an expert can unwind before the far rail.
        const double evasive=!civil && b.queued ? Smooth((std::abs(b.lateral-b.goal)-.6)/2.8) : 0.;
        const double look=civil && b.queued && b.goal<1.4 ? 3.7+.43*car.speed :
            Limit(4.8+car.speed*((civil ? .63 : expert ? .59 : .48)-.135*evasive),5.,expert ? 60. : 40.);
        Lane aim=b.lane;
        if(shortcut || (b.competitor && !b.finished && !rejoining && b.progress<0.))
            aim=route.At(b.progress+look);
        else aim.Advance(look,follow,variant);
        if(!civil && car.speed>8. && !rejoining && b.progress>=0. &&
            aim.Dir().dot(b.lane.Dir())<.87)
        {
            // A target beyond a sharp junction can point at the inside
            // wall. Keep the front axle on the entry until we can turn.
            aim=b.lane;
            if(shortcut) aim=route.At(b.progress+look*.69);
            else aim.Advance(look*.69,follow,variant);
        }
        // Reserve space for the outside bumper and steering overshoot
        // when passing a wreck beside a bridge parapet.
        const double margin=std::min(aim.Road().startWidth,aim.Road().endWidth)-
            (civil ? .01*HalfWidthCm[b.model]+.62 : 2.1);
        // Leave room for the tail while steering out of a scrape, including
        // just before a widening where the target is already on a wider lane.
        const double here=std::min(b.lane.Road().startWidth,b.lane.Road().endWidth)-2.1;
        const double room=gliding ? std::max(0.,std::min(margin,here)-.85) : margin;
        const double targetLine=Limit(b.goal,-room,room);
        // At an acute fork, first use the outside of the entry, then
        // aim through the turn. The old short look would alternate between
        // the two arms as the projected position fell back from the vertex.
        Point ray=pursue ? intercept*(std::min(1.,look/std::max(.01,intercept.length()))) : aim.At(targetLine)-b.Pos();
        double hairpin=0.;
        const double end=b.lane.Road().length-b.lane.offset;
        if(!pursue && !reverse && end<12. && b.lane.Options().size()>1)
        {
            Lane exit=b.lane;
            if(shortcut) exit=route.At(b.progress+end+.0001);
            else exit.Advance(end+.0001,follow,variant);
            const double turn=b.lane.Dir().dot(exit.Dir());
            if(turn<.22)
            {
                const double sideOfTurn=std::copysign(1.,b.lane.Dir().normal().dot(exit.Dir()));
                if(b.lane.Road().carriageway() && turn<-.91 && end<8.2) hairpin=sideOfTurn;
                const auto cornerPoint=exit.Centre();
                const double blend=Smooth((12.-end)/8.);
                const auto opening=cornerPoint+exit.Dir()*6.8+exit.Dir().normal()*(sideOfTurn*1.);
                ray=(cornerPoint-b.lane.Dir().normal()*(sideOfTurn*2.8))*(1.-blend)+opening*blend-b.Pos();
            }
        }
        const double axle=tune.axle;
        const double side=ray.dot(forward.normal());
        const double gain=tune.RackGain(car.speed);
        double angle=std::atan(2*axle*side/(gain*std::max(4.,ray.dot(ray))));
        if(b.backOut>0. && reverse)
            angle=-std::copysign(.42,b.exitLine);
        else if(reverse)
            angle=Limit(.75*std::remainder(car.heading-b.lane.Dir().heading(),2*Pi),-.32,.32);
        else if(pursue)
        {
            if(alignment<.15) angle=std::copysign(.64,std::abs(side)<.15 ? car.steer : side);
        }
        else if(hairpin && !gliding)
            angle=.64*hairpin;
        else if(!civil && alignment<-.15 && std::abs(b.lateral)>1.3)
        {
            // With the nose pointing back up the lane the steering sign is
            // reversed. Turn into open road, even if wall contact makes
            // the measured slip change sign on alternating frames.
            angle=std::copysign(.64,b.lateral);
        }
        else if(alignment<-.94 || ray.dot(forward)<0 || tightTurn)
        {
            // Commit to one lock for the first half of a U-turn, even as
            // the target crosses from one side of the windscreen to the other.
            // On contact, turn toward the wheel path instead of continuing
            // to force the nose into the rail to complete the U-turn.
            const double sign=gliding ? car.slip : alignment<-.94 ? b.lateral : std::abs(car.steer)>.31 ? car.steer : side;
            angle=std::copysign(.64,sign);
        }
        const double speed=(velocity+car.speed)*.5;
        const double grip=civil ? 5.6*tune.turnFactor :
            tune.LoadedGrip(speed,std::abs(car.driftSide),car.longitudinalG,car.looseLoad);
        const double rack=tune.SteeringLock(std::abs(speed));
        // The same steering gain and grip as the player, with a minimum
        // radius for the AI so full lock cannot pivot around one wheel.
        const double lock=std::min(rack,std::atan(axle/gain*
            std::min(1./3.35,grip/std::max(1.,speed*speed))));
        const double response=std::min({tune.response*Pi/180,civil ? 1.05 : 1.95,
                                       (civil ? 22. : 57.)*axle/std::max(1.,speed*speed)});
        // Limit outward velocity before reaching the far side of a pass.
        // Reserve room for the steering rack to unwind before the tyres
        // can generate full lateral acceleration in the opposite direction.
        if(!pursue && !civil && speed>30. && alignment>.82 && !reverse && std::abs(car.slip)<.015)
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
        const double shock=Limit((sliding || gliding ? 0. : std::abs(car.slip)*7)+std::abs(spin),0,1);
        const double rolling=speed*dt;
        const bool recovering=car.impactTime>0.;
        if(recovering)
        {
            car.driftSide=0.;
            car.Scrub(dt,axle,144.);
            car.speed=Limit(car.speed,-TrafficReverse,civil ? CivilMax : spec.top/3.6);
        }
        const double yaw=recovering ? 0. : (tune.TurnRate(speed,Limit(car.steer,-lock,lock))*(1-.87*shock)+spin+car.FlatYaw())*dt;
        const double motion=car.heading+yaw*.5+car.slip;
        // Speed and wheel travel follow the road surface. Only the distance
        // projected into the map plane advances the car, as for Car::Update.
        const Point moved=b.Pos()+Point{std::cos(motion),std::sin(motion)}*(rolling*incline)+car.BlastStep(dt);
        car.heading=std::remainder(car.heading+yaw,2*Pi);
        // Only slide through a real bend, never to change lanes. Match
        // steering to the road and unwind before the exit or a reversal.
        const double effort=Limit(car.steer/std::max(.001,lock),-1.,1.);
        const bool counter=car.driftSide*effort<0 || std::abs(car.slip)>.43;
        const bool initiateSlide=!pursue && !civil && sprinting && !rejoining && !b.boosting && !b.emergency &&
            !b.queued && speed>18 && tune.drift>0 && b.impact<=0 && b.stun<=0 && !counter &&
            alignment>.91 && shock<.1 && std::abs(b.lateral)<margin-.4 &&
            std::abs(bend)>(sliding ? .050 : .091) && effort*load>0 &&
            std::abs(effort)>(sliding ? .25 : .50) && std::abs(load)>(sliding ? .36 : expert ? .62 : .70);
        if(!recovering && (initiateSlide || sliding))
        {
            const double course=car.Course();
            if(initiateSlide) car.driftSide=Approach(car.driftSide,Limit(effort,-.72,.72),dt*5.8);
            else car.driftSide*=std::exp(-dt*(counter ? 16. : 11.));
            if(std::abs(car.driftSide)<.016 && !initiateSlide) car.driftSide=0.;
            car.RearSlip(dt,speed,yaw/dt,tune,false,!initiateSlide);
            if(!car.driftSide) car.slip=0.;
            car.heading=std::remainder(course-car.slip,2*Pi);
            const double loss=tune.SlideLoss(speed,braking ? 0. : pedal);
            car.speed=Approach(car.speed,0.,loss*std::abs(car.driftSide)*dt);
        }
        else if(!recovering && gliding)
        {
            // Bring the body back in line with the tyres. Preserve the
            // course: damping slip alone steers back into the same rail.
            const double unwind=Limit(car.slip*(1.-std::exp(-7.*dt)),-dt*1.6,dt*1.6);
            car.heading=std::remainder(car.heading+unwind,2*Pi);
            car.slip-=unwind;
        }
        else if(!recovering) car.slip=std::abs(car.slip)>.0005 ? car.slip*std::exp(-4.9*dt) : 0;
        if(!recovering) car.yawRate=std::abs(spin)>.003 ? spin*std::exp(-4.5*dt) : 0;
        car.railSpeed=car.scrapeWear=0;
        Project(b,route,moved,follow,variant,dt);
        if(!civil && car.Drifting() && !car.contact)
            b.nitro=std::min(spec.nitro,b.nitro+Nitrous::DriftRefill*dt);
        if(car.railSpeed>4 && b.impact<=0)
        {
            car.Dent(car.railNormal,Contact::SheetLoad(car.railSpeed,Contact::Damage(car.railSpeed)*balance.damage/spec.armour),car.railLocal);
            Hit(i,Contact::Damage(car.railSpeed),.12,false);
            b.impact=.6;
        }
        else if(car.scrapeWear>0.)
            Hit(i,car.scrapeWear*balance.damage,0.,false);
        if(b.competitor && !b.finished && b.progress>=route.length)
        {
            // Keep the order of earlier finishers even once they have
            // driven away from the finish and left the streaming radius.
            b.progress=FinishProgress();
            b.finished=true;
            b.preferred=3.1;
        }
        if(b.finished && !nearby(b.Pos(),930.)) b.active=false;
        car.lateralG+=(Limit(yaw*speed/(9.81*dt),-1.25,1.25)-car.lateralG)*(1-std::exp(-9*dt));
        car.RollWheels(rolling,RollingRadius(b.model));
        const double acceleration=Limit((car.speed-velocity)/(9.81*dt),-1.5,1.35);
        car.longitudinalG+=(acceleration-car.longitudinalG)*(1.-std::exp(-9.*dt));
    }
    SeparateTraffic(dt);
}

// Keep the bot's path coordinate and its body together. Correcting just
// the visible transform would put the cars back inside each other next tick.
void RoadSession::Shift(Motorist& b,Point separation,Point impulse,double rotation)
{
    // A collision takes the actor off the cinematic spline immediately.
    // Replaying the scripted pose next frame would push through the blocker.
    if(b.active && Arriving(b))
    {
        if(b.competitor && b.progress>=0.) b.progress=route.Progress(b.body,0);
        b.intervening=true;
        b.decision=0;
    }
    if(impulse.dot(impulse)>0.)
    {
        // Resolve the full velocity vector, including a sideways shove
        // from rest. Never rotate a stopped body onto its navigation lane.
        const double old=b.body.speed;
        Contact::ApplyImpulse(b.body,impulse,rotation,144.);
        if(impulse.dot(impulse)>1.) b.body.driftSide=0;
        if(b.Retained())
        {
            const double maxSlide=b.Wreck() ? Motorist::WreckSpeed : 8.;
            b.body.speed=Limit(b.body.speed,-maxSlide,maxSlide);
            b.body.yawRate=Limit(b.body.yawRate,-1.6,1.6);
        }
        else b.body.speed=Limit(b.body.speed,-TrafficReverse,b.role==Role::Civilian ? CivilMax : b.Specs(profile).top/3.6);
        if(std::abs(b.body.speed-old)>1.) b.decision=0;
    }
    Project(b,route,b.Pos()+separation,nullptr,0);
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
            if((!a.active && !a.Retained()) || Guarding(a)) continue;
            for(int j=i+1;j<BotCount;++j)
            {
                auto& b=bots[j];
                if((!b.active && !b.Retained()) || std::abs(a.body.x-b.body.x)>10 || std::abs(a.body.y-b.body.y)>10) continue;
                if(Guarding(b)) continue;
                const ContactBody first(a.body,a.model,a.Cop()),second(b.body,b.model,b.Cop());
                const auto hit=Contact::Sweep(first,second,pass ? 0. : dt);
                if(!hit || hit.depth<.001) continue;
                any=true;
                if(hit.mirror && pass) continue;
                const double split=Contact::Split(first,second,a.Retained(),b.Retained());
                const double share=second.mass/(first.mass+second.mass);
                const auto push=hit.Correction();
                const auto response=hit.Resolve(first,second,split,a.active && b.active);
                Shift(a,push*(-split),response.first,response.turnA);
                Shift(b,push*(1-split),response.second,response.turnB);
                if(hit.closing>1.5)
                {
                    const bool civilian=a.role==Role::Civilian || b.role==Role::Civilian;
                    const int ram=(!a.active || !b.active || civilian) ?
                        0 : hit.Rammer(first,second);
                    if(a.Retained() && a.impact<=0)
                    {
                        a.body.Dent(hit.normal,hit.Crush(),Contact::Patch(first,second,hit.normal));
                        a.impact=.45;
                    }
                    if(b.Retained() && b.impact<=0)
                    {
                        b.body.Dent(hit.normal*(-1.),hit.Crush(),Contact::Patch(second,first,hit.normal*(-1.)));
                        b.impact=.45;
                    }
                    if(a.active && a.impact<=0)
                    {
                        // Racer slots precede all patrol slots. A takedown
                        // by the player's supporting officer counts for the team.
                        const bool assist=phase!=Phase::Results && profile.police && b.active && b.Cop() && b.quarry==i;
                        const auto before=a.health;
                        if(ram!=1) Hit(i,hit.Force(first,second,ram)*Contact::VehicleDamage(hit.closing,share,ram,civilian,hit.Broadside(first,second,ram)),.18,assist);
                        a.body.Dent(hit.normal,hit.Crush((before-a.health)/a.Specs(profile).armour,ram==1),Contact::Patch(first,second,hit.normal));
                        if(ram!=1) a.impact=.9;
                    }
                    if(b.active && b.impact<=0)
                    {
                        const auto before=b.health;
                        if(ram!=-1) Hit(j,hit.Force(first,second,ram)*Contact::VehicleDamage(hit.closing,1.-share,ram,civilian,hit.Broadside(first,second,ram)),.18,false);
                        b.body.Dent(hit.normal*(-1.),hit.Crush((before-b.health)/b.Specs(profile).armour,ram==-1),Contact::Patch(second,first,hit.normal*(-1.)));
                        if(ram!=-1) b.impact=.9;
                    }
                    if(!a.active) break;
                }
                if(a.active && b.active && first.axis.dot(second.axis)<-.5)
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
