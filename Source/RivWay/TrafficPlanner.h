#pragma once
#include "RoadSession.h"
#include "VehicleContact.h"
#include "RoadPaint.h"

namespace RivWay::Traffic
{
inline bool WithinReach(const Car& a,const Car& b,double range)
{
    const Point p{a.x,a.y},q{b.x,b.y};
    const auto d=q-p;
    return d.dot(d)<=range*range && (a.mainRoad==b.mainRoad || std::max(DeckRise(p),DeckRise(q))<=4.);
}

// The windscreen covers ~100 degrees. Mirrors give a much shorter and
// narrower view. Drivers can also notice a vehicle alongside the door.
inline bool Visible(const Car& observer,const Car& target,bool police=false)
{
    const Point p{observer.x,observer.y},q{target.x,target.y};
    const Point d=q-p;
    const double r2=d.dot(d);
    if(r2>225*225 || (observer.mainRoad!=target.mainRoad && std::max(DeckRise(p),DeckRise(q))>4.)) return false;
    const double forward=d.dot({std::cos(observer.heading),std::sin(observer.heading)});
    const double rear=police ? 76. : 48.;
    const double distance=std::sqrt(r2);
    return r2<10*10 || forward>.64*distance || (r2<rear*rear && forward<-(police ? .70 : .82)*distance);
}

// Continue down the last observed road when a target drops out of sight.
// The estimate follows bends, and moves beyond the last sighting even
// when the suspect had slowed to a crawl just before disappearing.
inline double SearchTime() { return std::min(60.,std::max(5.,balance.escapeTime+.5)); }
inline Point SearchPoint(const Motorist& unit)
{
    const double age=SearchTime()-unit.memory;
    if(age<=.15) return unit.seen+unit.seenVelocity*std::max(0.,age);
    const Point direction=unit.seenVelocity.length()>1. ? unit.seenVelocity : unit.lane.Dir();
    const auto road=Nearest(unit.seen,-1,false,DeckRise(unit.seen)>4. ? int(unit.body.mainRoad) : -1);
    const auto lane=Lane::From(road,direction.heading());
    const double distance=std::max(14.,unit.seenVelocity.length())*age;
    return lane.Ahead(distance).At(2.6);
}

inline bool Violation(const Car& car)
{
    if(std::abs(car.speed)>RoadSession::SpeedLimit(car)+.15) return true;
    if(std::abs(car.speed)<2.8) return false;
    const Lane lane=Lane::Under(car);
    const auto& mark=RoadPaint::Survey()[lane.edge/2];
    if(mark.flags&RoadPaint::NoCentre || mark.pattern==RoadPaint::Lines::OneWay ||
       mark.pattern==RoadPaint::Lines::Circle) return false;
    // Use the shared bridge's painted median rather than a navigation path.
    const auto offset=Point{car.x,car.y}-DrivingRoad({car.x,car.y},car.mainRoad).centre;
    return offset.dot(lane.Dir().normal())<-.8;
}

inline bool SolidMedian(const Lane& lane)
{
    const auto& mark=RoadPaint::Survey()[lane.edge/2];
    using enum RoadPaint::Lines;
    return mark.pattern==Express || mark.pattern==Shared ||
        (mark.pattern==Local && (mark.flags&RoadPaint::NoPassing));
}

// A short strip along the actual branch the driver will take. A bend can
// hide a stationary car from a straight ray and a bridge can look blocked
// from above. Work in metres along and across the chosen road.
struct Preview
{
    struct Sample { Point pos,axis; bool deck; };
    static constexpr int Count=33;
    static constexpr double Step=16.;
    Sample track[Count];
    int count=1;
    double pace,margin;
    double leftLimit=-10.,apex=0.,entry=0.,cut=0.;
    int tier;
    Preview(const Motorist& b,const Performance& spec,double requested,const Point* target,int variant,int difficulty=0,
            const RaceRoute* shortcut=nullptr)
        :pace(requested),margin(8.6),tier(difficulty)
    {
        Lane l=b.lane;
        const bool civil=b.role==Role::Civilian;
        const double v=b.body.speed;
        const double lateral=spec.tune.turnFactor*(civil ? 3.6 : 9.81*spec.handling*(b.Responding() ? .96 : .88));
        const double braking=spec.tune.brake*(civil ? .50 : tier==3 ? .88 : .79);
        const double range=civil ? 128 : Limit(160+v*3.8,208.,512.);
        track[0]={l.Centre(),l.Dir(),l.Road().main()};
        // Examine every segment for the whole pull-out and return. The
        // wider spacing used by braking samples could miss a short bend.
        if(civil)
        {
            Lane test=l;
            for(double d=0;d<45+std::max(0.,v)*2.5;)
            {
                if(SolidMedian(test))
                {
                    leftLimit=.01*HalfWidthCm[b.model]+.9;
                    break;
                }
                const double step=test.Road().length-test.offset+.001;
                d+=step;
                test.Advance(step,target,variant);
            }
        }
        Point previous=l.Dir();
        for(int j=1;j<Count;++j)
        {
            const auto& segment=l.Road();
            const double d=(j-1)*Step;
            if(d<40+v*.92)
                margin=std::min(margin,std::min(segment.startWidth,segment.endWidth)-
                    (civil && leftLimit>0 ? .01*HalfWidthCm[b.model]+.43 : 1.96));
            if(shortcut) l=shortcut->At(b.progress+Step*j);
            else l.Advance(Step,target,variant);
            track[j]={l.Centre(),l.Dir(),l.Road().main()};
            ++count;
            double bend=(track[j].axis-track[j-1].axis).length()/Step;
            if(tier)
            {
                // Successive chords average out the 10 m survey joints.
                // Keep the raw limit for abrupt turns at intersections.
                const Point delta=track[j].pos-track[j-1].pos;
                const Point chord=delta*(1./std::max(.001,delta.length()));
                const double turn=previous.normal().dot(chord);
                if(bend<.012) bend=(chord-previous).length()/Step;
                if(bend>.038)
                {
                    // At an abrupt junction the heading changes at one
                    // point, not over the full 16 m. Fit a tangent arc in
                    // the space available between the two kerbs.
                    const double cosine=track[j].axis.dot(track[j-1].axis);
                    const double tangent=std::sqrt((1.-cosine)/std::max(.01,1.+cosine));
                    const double width=std::min(segment.endWidth,l.Road().startWidth);
                    bend=std::max(bend,std::min(.26,tangent/std::max(4.6,width-1.7)));
                }
                previous=chord;
                const double lead=std::max(28.,v*.85);
                if(d<=lead) apex+=turn;
                else if(d<=lead*2.) entry+=turn;
            }
            if(bend>.00028)
            {
                const bool junction=b.role==Role::Racer && bend>.038;
                const double room=std::max(0.,d-v*(junction ? .48 : tier==3 ? .24 : .30));
                if(junction && !tier) bend=std::max(bend,std::min(.23,bend*1.65));
                double speed2=lateral/bend;
                if(tier)
                {
                    // Grip depends on speed. Estimate corner speed before
                    // planning the braking point, including downhill runs.
                    const double use=tier==3 ? .92 : tier==2 ? .81 : .69;
                    for(int step=0;step<2;++step)
                        speed2=spec.tune.CornerGrip(std::sqrt(speed2))*use/bend;
                }
                const double decel=tier ? std::max(braking*.5,braking+9.81*std::min(0.f,b.grade)) : braking;
                pace=std::min(pace,std::sqrt(speed2+2*decel*room));
            }
            if(j*Step>=range) break;
        }
        // Shorten a strip of the course between entry and exit. Each
        // control point can slide across the usable width of its own
        // section. A sequence of opposing bends is solved together, so the
        // driver can straighten an S instead of aiming at each apex in turn.
        if(tier>=2 && b.competitor && v>10. && std::abs(b.lateral)<margin+.25)
        {
            const int last=std::min(count-1,int(Limit(4.+v/13.,5.,11.)));
            Point line[12];
            for(int k=0;k<=last;++k) line[k]=track[k].pos;
            line[0]=b.Pos();
            const double room=margin*(tier==3 ? .77 : .62);
            for(int pass=0;pass<7;++pass)
                for(int k=last-1;k>0;--k)
                {
                    const Point right=track[k].axis.normal();
                    const Point middle=(line[k-1]+line[k+1])*.5;
                    const double slide=(middle-track[k].pos).dot(right);
                    line[k]=track[k].pos+right*Limit(slide,-room,room);
                }
            const int pick=std::min(last-1,int(1.5+v*.038));
            cut=(line[pick]-track[pick].pos).dot(track[pick].axis.normal());
        }
    }

    double RacingLine(double home) const
    {
        // Set up on the outside, clip the apex, then unwind. This is a
        // preference only: the obstacle survey can reject the entire line.
        const double inside=Limit(apex/.19,-1.,1.);
        const double outside=Limit(entry/.24,-1.,1.)*(1.-std::abs(inside));
        const double strength=tier==3 ? 1. : .55;
        const double bias=strength*(inside-.60*outside);
        const double base=home*(1.-std::abs(bias))+bias*std::min(3.1,margin*.52);
        return base+(cut-base)*Smooth(std::abs(cut)/2.7)*(tier==3 ? .78 : .52);
    }

    struct Relative { double along,across; Point axis; bool deck; };
    Relative Project(Point p) const
    {
        const Point origin=track[0].pos;
        const double first=(p-origin).dot(track[0].axis);
        if(first<8) return {first,(p-origin).dot(track[0].axis.normal()),track[0].axis,track[0].deck};
        int at=0;
        double best=1.e12;
        for(int i=0;i<count;++i)
        {
            const Point d=p-track[i].pos;
            const double distance=d.dot(d);
            if(distance<best) { best=distance; at=i; }
        }
        const auto& sample=track[at];
        const Point delta=p-sample.pos;
        return {Step*at+delta.dot(sample.axis),delta.dot(sample.axis.normal()),sample.axis,sample.deck};
    }
};

struct Obstacle
{
    double ahead,side,forward,drift,halfLength,halfWidth;
    // Predicted lateral offset includes both actual movement and the next
    // occupied lane of a merging vehicle. Do not extrapolate a turn forever.
    double destination;
    bool cross,opposing;
    double Lateral(double seconds) const
    {
        return side+Limit(drift*std::min(1.,seconds),-3.,3.);
    }
};

struct Survey
{
    const Motorist& self;
    const Preview& road;
    bool civil;
    double v,desired,pace,brake;
    Obstacle seen[BotCount+2+Trap::Count]{};
    int n=0;
    bool yielding=false,stopped=false,holdRight=false,stopNow=false,makeRoom=false,hazard=false;
    bool letPass=false;
    double frontRoom=1.e5,backRoom=1.e5;
    double yieldTo=0;
    Survey(const Motorist& b,const Preview& r,const Performance& spec,double offset)
        :self(b),road(r),civil(b.role==Role::Civilian),v(b.body.speed),desired(offset),
         pace(r.pace),brake(spec.tune.brake*(civil ? .48 : .80)) {}

    void Observe(const Car& body,int model,const Motorist* other=nullptr,double buffer=0.)
    {
        const Point pos{body.x,body.y},delta=pos-self.Pos();
        const double horizon=civil ? 315. : Limit(155+v*3.1,215.,415.);
        if(delta.dot(delta)>horizon*horizon) return;
        if(!civil && !Visible(self.body,body,self.Cop()))
        {
            // A stopped or oncoming car on an open straight is visible
            // before it is close enough to recognise the other driver.
            const auto axis=self.body.Direction();
            if(body.Direction().dot(axis)*body.speed>2. || delta.dot(axis)<.96*delta.length()) return;
        }
        const auto [x,y,axis,deck]=road.Project(pos);
        if((deck!=body.mainRoad && DeckRise(pos)>3.1) || x< -170 || x>horizon) return;
        const Point right=axis.normal();
        const double side=y-self.lateral;
        const Point forward=body.Direction();
        const double dot=axis.dot(forward),sine=right.dot(forward);
        double vx=body.speed*dot,vy=body.speed*sine;
        // A wreck occupies its full footprint but has no driver to yield,
        // reverse or negotiate a queue. Inactive driving timers are transient.
        if(other && other->Retained()) other=nullptr;
        double intent=y;
        if(other && std::abs(dot)>.68 && other->body.speed>1.5)
            intent=y+Limit((other->goal-other->lateral)*dot,-4.5,4.5);
        // During a drift the velocity follows the road while the rear
        // swings into the adjacent lane. Reserve the body's true width.
        const Point nose{std::cos(body.heading),std::sin(body.heading)};
        const double along=std::abs(nose.dot(axis)),across=std::abs(nose.dot(right));
        const double tail=std::abs(std::sin(self.body.slip))*HalfLengthCm[self.model];
        const double width=buffer+.01*(HalfWidthCm[self.model]+tail+HalfWidthCm[model]*along+HalfLengthCm[model]*across);
        const double length=buffer+.01*(HalfLengthCm[self.model]+HalfLengthCm[model]*along+HalfWidthCm[model]*across);
        const bool crossing=std::abs(dot)<.70 && std::abs(vy)>1.5;
        // Predict the gap when we reach the other car. A merging driver
        // can be outside our lane now and inside it by the time we react.
        const double closingSpeed=v-vx;
        if(x>0 && closingSpeed>1. && x<length+5.+closingSpeed*3.8)
        {
            const double seconds=Limit((x-length)/closingSpeed,0.,1.2);
            const double projected=y+Limit(vy*seconds,-3.,3.);
            hazard|=std::abs(side)<width+.8 || std::abs(projected-self.goal)<width+.8 ||
                    std::abs(intent-self.goal)<width+.8;
        }
        // A car boxed in at its bumper needs room to turn. Check the rear
        // corridor as well as the lane a normal overtake would use.
        if(x<0 && std::abs(side)<width+(std::abs(vx)<1. ? .65 : 1.25))
            backRoom=std::min(backRoom,-x-length-std::max(0.,vx)*1.6);
        if(x>0 && std::abs(side)<width+.3 && !crossing)
        {
            const double closing=v-vx;
            const double room=x-length;
            // A last-second obstruction cannot be dodged by simply choosing
            // another lane. Brake first if the front wheels cannot clear it.
            const double collisionTime=Limit(room/std::max(.5,closing),0.,1.);
            const double separation=side+(vy-v*self.body.Direction().dot(right))*collisionTime;
            if(v>1. && closing>2. && std::abs(separation)<width+.2 &&
               ((vx< -1 && room<closing*.97) ||
                (!civil && v>5.25 && std::abs(vx)<1 && room<closing*.85 && room<1.5+.5*v*v/brake+.14*v)))
                stopNow=true;
            if(other && dot>.6 && x<16)
            {
                // A tightly packed queue must release from its tail. Leave
                // a reversing driver room before attempting an overtake.
                if(other->held<0) holdRight=true;
                if(other->queued && other->waiting>2. && std::abs(vx)<2.8 && room<7.)
                    makeRoom=true;
            }
        }
        // Give the approaching driver room for the last part of a
        // three-point manoeuvre. Moving off as soon as they select first
        // gear closes the gap they just made by reversing.
        if(other && dot<-.68 && x>0. && x<22. && v>=0. && v<1.5 && vx<-.3 && vx> -12. &&
           self.lateral>.5 && other->lateral<1. && other->goal>other->lateral+.45 &&
           std::abs(side)<width+1.1)
            letPass=true;
        const bool noseToNose=dot<-.68 && x<21. && v<.55 && ((self.lateral<-.3 && side>0.) ||
            (other && other->lateral<-.3 && side<0.));
        if(x>=0 && std::abs(side)<width+(noseToNose ? 1.65 : .35) && std::abs(vx)<2.8 && !crossing)
        {
            // A bumper can clear in a straight line but clip the other
            // car once the front wheels turn back towards the home lane.
            if(noseToNose) stopped=true;
            frontRoom=std::min(frontRoom,x-length);
            // In a stand-off the driver on the wrong side retreats first.
            if(other && dot<-.68 && self.lateral>.3 && other->lateral<-.3 &&
               x<32 && (other->held<0 || other->waiting<6.5 || vx>0))
                holdRight=true;
        }
        if(crossing)
        {
            const double when=-side/vy,at=x+vx*when;
            if(when>0 && when<3.6 && at>0 && at<std::max(20.,v*4.2) &&
               std::abs(at-v*when)<length+v*(civil ? 1.2 : .62))
            {
                // Yield before the conflict point, never swerve across the
                // path of an approaching car to race it to the intersection.
                const double safe=std::sqrt(2*brake*std::max(0.,at-length-4));
                pace=std::min(pace,std::min(safe,std::max(0.,at-length-3)/(when+1.1)));
            }
        }
        if(std::abs(y)>road.margin+width+3.5) return;
        if(!civil && v>25. && x>0. && x<v*4. && !crossing && vx>=-1. && vx<v*.6 &&
           std::abs(y)<road.margin+width)
        {
            // At the grip limit there is no capacity to change lanes.
            // Leave a reserve *before* entering a bend with slower traffic,
            // even if the chosen side currently looks clear.
            const double curvature=std::abs(axis.normal().dot(road.track[0].axis))/std::max(16.,x);
            const double load=Smooth((curvature*v*v-2.)/14.);
            const double required=Smooth((width+2.6-std::abs(side))/3.5);
            const double demand=load*(.16+.84*required)*Smooth((v*3.1-x)/(v*1.3));
            pace=std::min(pace,road.pace*(1.-.19*demand));
        }
        if(civil && !crossing)
        {
            const bool behind=x< -length && vx>v+4 && -x<std::max(24.,(vx-v)*3.6);
            const bool incoming=x>0 && vx< -1 && x<std::max(36.,(v-vx)*3.2);
            if((behind || incoming) && std::abs(side)<width+1.8)
            {
                // An approaching emergency vehicle or a faster driver gets
                // a clear line. Move away from their path, favouring right.
                const double moveRight=y+width+.95;
                yieldTo=(incoming && other) || moveRight<road.margin+.12 ? road.margin : std::max(.45,y-width-1.1);
                yielding=true;
            }
        }
        if(x>0 && x<std::max(32.,v*2.8) && std::abs(side)<width+.56 && std::abs(vx)<1.75 && !crossing)
            stopped=true;
        if(n<BotCount+2) seen[n++]={x,y,vx,vy,length,width,intent,crossing,axis.dot(nose)<-.64};
    }

    struct Choice { double offset,speed,score; };
    // Estimate the position of our body, not just the selected lane,
    // from bumper entry until the tail has cleared. The closed-form
    // critically damped response includes the current lateral momentum.
    double PassRisk(const Obstacle& car,double offset,double closure) const
    {
        // Civilian queues have a separate stop, yield and return strategy.
        if((civil && car.forward<1.75) || v<9. || closure<2. || car.cross ||
           car.ahead<0.) return 0.;
        const double enter=std::max(0.,(car.ahead-car.halfLength)/closure);
        if(enter>3.6) return 0.;
        const auto& sample=road.track[0];
        const double across=Limit(v*self.body.Direction().dot(sample.axis.normal()),-9.,9.);
        const double response=civil ? 2.05 : 3.55-.85*Smooth((v-30.)/55.);
        const double shift=offset-self.lateral;
        const double reserve=car.halfWidth+.82+.34*Smooth(v/55.);
        const double span=std::min(.84,2.*car.halfLength/closure);
        double clearance=1.e6;
        for(double t:{enter,enter+.5*span,enter+span})
        {
            const double lag=std::min(.125,t);
            const double h=t-lag;
            const double initial=across*lag-shift;
            const double lateral=offset+(initial+(across+response*initial)*h)*std::exp(-response*h);
            const double other=car.Lateral(t);
            clearance=std::min(clearance,std::abs(lateral-other));
        }
        const double cost=Smooth((reserve-clearance)/1.25);
        // Deciding to pass on the other side while close is a second lane
        // change. Don't abandon an open escape for a shorter racing line.
        const bool switchSide=(self.goal-car.side)*(offset-car.side)<0. &&
            std::abs(self.goal-car.side)>car.halfWidth;
        return (cost*(civil ? 9. : 32.)+(switchSide ? 14.*Smooth((2.3-enter)/1.35) : 0.))*
            Smooth((3.6-enter)/1.45);
    }
    Choice Choose() const
    {
        // A wrong-way driver may be boxed in by a third car. Give them
        // priority to reverse first, then make space ourselves if safe.
        if(letPass || (stopNow && civil) || (holdRight && !makeRoom && v<3. && self.waiting<5.)) return {self.lateral,0,0};
        // An impact can push a reversing civilian forward and break its
        // queue. Do not reapply the old reverse throttle before it has
        // stopped and checked the space behind it again.
        const bool retreat=self.held<0 && (!civil || self.waiting>=1.);
        const double stopDistance=std::max(0.,-v)*.18+v*v/(2*brake);
        if((retreat || (self.waiting>(civil ? 1.65 : .8) && v>=0 && v<.25)) &&
           frontRoom<(retreat ? (civil ? 7.4 : 11.8) : makeRoom ? 6.9 : 4.65) && backRoom>stopDistance+1.25 &&
           self.body.Direction().dot(self.lane.Dir())>.77)
            return {self.lateral,-TrafficReverse,0};
        if((frontRoom<4.65 || holdRight) && v<.55) return {self.lateral,0,0};
        const double home=Limit(yielding ? yieldTo : desired,-road.margin,road.margin);
        Choice best{self.lateral,0,-1.e9};
        // A stationary queue gets a chance to move. Only a driver who has
        // actually waited may pull out, and only after checking the return.
        const bool passing=civil && stopped && (self.waiting>=1.15 || (v>5. && frontRoom>v*1.35) || (self.commit>0 && self.goal<1.4));
        const double paceLimit=yielding ? std::min(pace,std::max(6.,v*.82)) : pace;
        auto tryLine=[&](double offset)
        {
            offset=Limit(offset,std::max(road.leftLimit,-road.margin),road.margin);
            const double shift=offset-self.lateral,travel=std::abs(shift);
            const bool changing=travel>.90;
            const double time=Limit(std::sqrt(travel*(civil ? .92 : .44)),.45,3.);
            double speed=paceLimit;
            double risk=0;
            // Probe the same culverts, barriers and service islands used
            // by contact resolution along the proposed line of travel.
            {
                Point prev=self.Pos();
                for(int k=1;k<road.count && (k-1)*Preview::Step<26+v*1.9;++k)
                {
                    const auto& sample=road.track[k];
                    const double blend=Smooth(k*Preview::Step/std::max(6.,v*time));
                    const Point next=sample.pos+sample.axis.normal()*(self.lateral+shift*blend);
                    if(RoadsideContact::Find(prev,next,sample.axis,{self.model,self.Cop()},sample.deck))
                    {
                        // If a collision pushed us onto the shoulder the
                        // 16 m chord can cross a barrier before the car has
                        // steered back. Creep along the actual tyre path,
                        // checking body clearance each physics step.
                        if(k==1 && !civil && std::abs(self.lateral)>road.margin && std::abs(v)<4.)
                        {
                            speed=std::min(speed,3.5);
                            risk+=18;
                            break;
                        }
                        const double room=std::max(0.,(k-1)*Preview::Step-4.);
                        speed=std::min(speed,std::sqrt(2*brake*room));
                        risk+=38;
                        break;
                    }
                    prev=next;
                }
            }
            for(int j=0;j<n;++j)
            {
                const auto& car=seen[j];
                const double gap=car.ahead;
                const double clearance=car.halfWidth+(civil ? .56 : .45);
                const double closure=v-car.forward;
                const double until=closure>.1 ? Limit(gap/closure,0.,5.) : 2.5;
                const double predicted=car.Lateral(until);
                const double approach=PassRisk(car,offset,closure);
                risk+=approach;
                // If there is not enough time to reach this gap with
                // steering alone, lift before the hard braking threshold.
                if(!civil && v>23. && approach>0. && closure>5. && !car.cross)
                {
                    const double demand=Smooth(approach/25.)*Smooth((2.45-until)/1.12);
                    speed=std::min(speed,v*(1.-.30*demand)+9.*(1.-demand));
                }
                const bool line=std::abs(offset-car.side)<clearance || std::abs(offset-predicted)<clearance;
                const bool here=std::abs(self.lateral-car.side)<clearance;
                const bool sweeps=(car.side-offset)*(car.side-self.lateral)<0;
                const bool crosses=sweeps || line || std::abs(offset-car.destination)<clearance;
                if(gap<0)
                {
                    // Include fast vehicles approaching in the blind spot.
                    if(changing && crosses && !here &&
                       -gap<car.halfLength+2.+std::max(0.,-closure)*(time+.9)) return;
                    if(changing && line && gap> -car.halfLength-2.5 && !here) return;
                    continue;
                }
                if(car.cross && std::abs(car.side-self.lateral)>clearance && until>1.) continue;
                if(changing && !here && crosses && gap<car.halfLength+2.4) return;
                const double room=gap-car.halfLength;
                if(!civil && car.opposing && gap<22.+std::max(0.,closure)*3.35)
                {
                    // Two drivers steering toward the same gap meet twice.
                    // Prefer the right of an oncoming car and leave room to
                    // steer away after backing out of a nose-to-nose stop.
                    const double safeSide=car.side+clearance+.78;
                    if(offset<safeSide && self.lateral>car.side-clearance-.5 && safeSide<=road.margin)
                        risk+=34.*Smooth((safeSide-offset)/.86);
                    if(v>16. && car.side<-.5 && offset<.5)
                        risk+=7.*Smooth((3.2-until)/1.55)*Smooth((.5-offset)/2.);
                    if(room<18. && v<12. && std::abs(self.lateral-car.side)<clearance+1.1)
                    {
                        if(self.lateral<1. && car.side<0.) risk+=4.*std::max(0.,std::min(road.margin,3.25)-offset);
                        speed=std::min(speed,5.8);
                    }
                }
                if(car.forward< -1.)
                {
                    // Reserve enough time for an entire pass, including the
                    // merge back in front of the stationary convoy.
                    const double exposure=passing ? 6.5 : civil ? 3.9 : 2.0;
                    if(passing && offset<1.4 && car.side<1. && gap<10+std::max(closure,8.-car.forward)*exposure) return;
                    if(crosses && !here && gap<9+std::max(closure,8.-car.forward)*exposure && changing) return;
                    if(line && gap<10+closure*3.3)
                    {
                        risk+=125;
                        speed=std::min(speed,std::max(0.,(room-2)*.44));
                    }
                    if(sweeps && !here && gap<closure*(time+.32)+8) return;
                    continue;
                }
                if(changing && !here && sweeps && gap<car.halfLength+3+std::max(0.,closure)*time) return;
                // Plan now if the other driver's braking distance fits within
                // ours, even when the road curves around the obstruction.
                const double lead=std::max(0.,car.forward);
                const double buffer=civil ? (lead<1.75 ? 9.3 : 4.5) : 2.55;
                const double headway=civil ? .86 : road.tier==3 ? .36 : .43;
                const double safe=std::sqrt(lead*lead+2*brake*std::max(0.,room-buffer-v*.20));
                const double follow=std::max(0.,lead+(room-buffer-v*headway)*(civil ? .84 : 1.12));
                if(line || (std::abs(offset-car.destination)<clearance && until<1.55 && !here))
                {
                    speed=std::min({speed,safe,follow});
                    if(civil && lead<.5 && room<buffer+1.3) speed=0;
                    if(gap<std::max(12.,closure*1.65) && closure>1) risk+=8;
                    // Start an overtake before the following-speed clamp
                    // forces a lift. A blocked adjacent lane still loses.
                    if(!civil && closure>2. && !car.cross)
                        risk+=(road.tier==3 ? 13. : 9.)*Smooth((v*.57+closure*3.65-room)/std::max(10.,closure*1.7));
                    if(changing && !here && gap<car.halfLength+v*.56 && lead<v+1.) return;
                }
                else if(here && passing && room>1.1)
                    speed=std::min(speed,5.);
                else if(here && closure>0 && room<closure*(time+.30)+2)
                {
                    // Leave braking room until the front bumper actually clears.
                    const double needed=std::max(.28,time*.74);
                    speed=std::min(speed,std::max(0.,lead+(room-.5)/needed));
                    if(room<1.1 && std::abs(self.lateral-car.side)<car.halfWidth) speed=0;
                }
                if(!line && gap<20+v*1.4 && std::abs(offset-predicted)<clearance+.5) risk+=2.;
                if(!civil && changing && !here && closure>1. && until<time+.2)
                {
                    const double at=self.lateral+shift*Smooth(until/time);
                    if(std::abs(at-predicted)<clearance+.25) risk+=18.;
                }
            }
            // Hysteresis discourages weaving between equally open gaps.
            const double homeCost=std::abs(offset-home)*(yielding ? 6.5 : passing ? .52 : civil ? 1.8 : .74);
            const double commitment=std::abs(offset-self.goal)>.9 && self.commit>0 ? (civil ? 10. : 4.5) : 0.;
            const double wrongSide=offset<0 && home>=0 ? (civil ? 2.2 : .65) : 0.;
            const double value=speed-risk-homeCost-.27*travel-commitment-wrongSide;
            if(value>best.score) best={offset,speed,value};
        };
        tryLine(home);
        tryLine(self.goal);
        tryLine(self.lateral);
        if(!civil || passing || (self.commit>0 && self.goal<1.) || best.score< -20.)
        {
            // The two centre lines and the outer passing lanes. On a narrow
            // road the candidate positions collapse to the usable shoulder.
            for(double side:{1.,-1.})
            {
                if(!civil) tryLine(1.45*side);
                tryLine(3.15*side);
                tryLine(road.margin*side);
                if(road.margin>7.2) tryLine(5.8*side);
            }
            // Fit non-standard gaps beside a vehicle that stopped off centre.
            double near=1e6,side=0;
            for(int j=0;j<n;++j)
            {
                const auto& car=seen[j];
                if(car.ahead>0 && car.ahead<near && std::abs(self.lateral-car.side)<3.2)
                {
                    near=car.ahead;
                    side=car.side;
                }
            }
            if(near<1e5)
            {
                tryLine(side+3.2); tryLine(side-3.2);
                if(!civil && v>20.) { tryLine(side+4.3); tryLine(side-4.3); }
            }
        }
        if(stopNow) best.speed=0.;
        if(passing && std::abs(best.offset-self.lateral)>1.4) best.speed=std::min(8.5,best.speed);
        return best;
    }
};
}
