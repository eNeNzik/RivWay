#pragma once
#include "Garage.h"
#include "MirrorContact.h"

namespace RivWay
{
static_assert(std::size(Body::Shapes)==BodyCount);
// Nominal dimensions for axles, plate and effects. Collisions use the
// independent, measured bumper and mirror contours in VehicleHull.h.
constexpr int HalfLengthCm[BodyCount]={251,240,229,239,232,230,231,228,236,247,255,249,252,250,228,230,235,237,232,228,232,203,235,254,247,231,224,213,210,188};
constexpr int HalfWidthCm[BodyCount]={100,94,93,93,97,102,99,97,102,102,99,95,97,98,98,102,99,98,101,97,89,90,92,93,94,93,90,90,90,75};
constexpr double CollisionMass[BodyCount]={1.94,1.8,1.435,1.84,1.65,1.35,1.435,1.389,1.995,1.872,1.995,1.97,2.08,2.15,1.62,1.4,1.61,1.31,1.96,1.44,1.38,1.18,1.39,1.67,1.94,1.71,1.75,1.36,1.38,0.84};

struct ContactBody
{
    Point centre,axis,side,velocity;
    int model;
    const Body::Hull& shell;
    double halfLength,halfWidth,mass,bottom,top;
    bool deck;
    ContactBody(const Car& c,int choice,bool patrol=false)
        : centre{c.x,c.y},axis{std::cos(c.heading),std::sin(c.heading)},side(axis.normal()),
          velocity(c.Direction()*c.speed),model(unsigned(choice)<std::size(Body::Shapes) ? choice : 0),
          shell(Body::Outline({model,patrol},.5)),halfLength((shell.reach[0]+shell.reach[8])*.5),
          halfWidth(shell.reach[4]),mass(CollisionMass[model]),bottom(c.clearance),
          top(bottom+(model<CarCount ? Fleet[model].roof : CivilFleet[model-CarCount].roof)),deck(c.mainRoad) {}
    Point World(Point local) const { return axis*local.x+side*local.y; }
    Point Local(Point n) const { return {axis.dot(n),side.dot(n)}; }
    double Project(Point n) const { return shell.Ahead(Local(n)); }
};

struct Contact
{
    Point normal;
    double depth=0,closing=0;
    bool mirror=false;
    explicit operator bool() const { return depth>0; }

    // Take the intersection of the time intervals on both cars' axes.
    // Front and rear projections differ (particularly with a patrol guard).
    // Keep the entry plane for a high-speed crossing, even when the front
    // bumpers pass the centres of the other cars in a single step.
    static Contact Bumpers(const ContactBody& a,const ContactBody& b,double dt)
    {
        const Point d=b.centre-a.centre;
        const Point velocity=a.velocity-b.velocity;
        const Point travel=velocity*dt;
        double enter=-1,leave=1,minimum=1.e6,depth=0;
        Point nearFace,impactFace;
        constexpr double clearance=.004;
        for(int source=0;source<2;++source)
        {
            const ContactBody& self=source ? b : a;
            const ContactBody& peer=source ? a : b;
            const double dir=source ? -1. : 1.;
            for(int k=0;k<8;++k)
            {
                // The first two normals reject most distant, parallel pairs.
                constexpr int order[]={0,4,2,6,1,3,5,7};
                const int i=order[k];
                const auto outward=self.World(Body::Plane[i]);
                const auto n=outward*dir;
                const auto local=peer.Local(outward);
                const double high=self.shell.reach[i]+peer.shell.Ahead(local*(-1))+clearance;
                const double low=-self.shell.reach[8-i]-peer.shell.Ahead(local)-clearance;
                const double end=d.dot(n),change=travel.dot(n);
                if(high-end<minimum) { minimum=high-end; nearFace=n; }
                if(end-low<minimum) { minimum=end-low; nearFace=n*(-1.); }
                if(std::abs(change)<1.e-9)
                {
                    if(end<=low || end>=high) return {};
                    continue;
                }
                const double first=1.+(change>0 ? end-high : end-low)/change;
                const double last=1.+(change>0 ? end-low : end-high)/change;
                if(first>enter)
                {
                    enter=first;
                    impactFace=change>0 ? n : n*(-1.);
                    depth=change>0 ? high-end : end-low;
                }
                leave=std::min(leave,last);
                if(enter>leave || leave<0) return {};
            }
        }
        if(enter>=0 && depth>0) return {impactFace,depth,std::max(0.,velocity.dot(impactFace))};
        if(minimum<=0) return {};
        return {nearFace,minimum,std::max(0.,velocity.dot(nearFace))};
    }

    // A housing can catch another housing or the actual door glass. Do
    // not assign the width of the mirrors to the nose or tail, or treat a
    // scrape on a flexible mount as a full-speed head-on collision.
    static Contact Glass(const ContactBody& a,const ContactBody& b,Point d)
    {
        const int sa=d.dot(a.side)>=0 ? 1 : -1;
        const int sb=d.dot(b.side)<=0 ? 1 : -1;
        const auto& shapeA=Body::Trim(a.model);
        const auto& shapeB=Body::Trim(b.model);
        const auto& topA=Body::MirrorCuts[a.model];
        const auto& topB=Body::MirrorCuts[b.model];
        Contact best;
        auto nudge=[&](int partA,int partB,Point move)
        {
            const double len=move.length();
            if(len<1.e-7) return;
            move=move*(1./len);
            // Distance to get clear along the outward side of the mirror.
            // A fore/aft correction would lock two overtaking cars together.
            double room=1.e6;
            for(int source=0;source<2;++source)
            {
                const auto& self=source ? b : a;
                for(int i:{4,0,2,6,1,3,5,7})
                {
                    const auto n=self.World(Body::Plane[i]);
                    const auto u=a.Local(n),v=b.Local(n);
                    const double x=d.dot(n);
                    const double high=shapeA.Reach(u,partA)+shapeB.Reach(v*(-1.),partB)-x;
                    const double low=shapeA.Reach(u*(-1.),partA)+shapeB.Reach(v,partB)+x;
                    if(high<=0 || low<=0) return;
                    const double k=move.dot(n);
                    if(k>1.e-6) room=std::min(room,high/k);
                    if(k< -1.e-6) room=std::min(room,-low/k);
                }
            }
            if(room>best.depth && room<.55)
                best={move,room,Limit((a.velocity-b.velocity).dot(move),0.,.55),true};
        };
        // Negative selectors address the right (-2) and left (-1) pods.
        const int partA=sa>0 ? -2 : -1,partB=sb>0 ? -2 : -1;
        if(topA.low<topB.high && topB.low<topA.high)
            nudge(partA,partB,a.side*sa-b.side*sb);
        nudge(partA,a.model,a.side*sa);
        nudge(b.model,partB,b.side*(-sb));
        return best;
    }
    static Contact Sweep(const ContactBody& a,const ContactBody& b,double dt)
    {
        if(a.bottom>b.top || b.bottom>a.top) return {};
        if(a.deck!=b.deck && DeckRise((a.centre+b.centre)*.5)>3.1) return {};
        const Point d=b.centre-a.centre;
        const double range=5.85+std::abs(dt)*270.;
        if(d.dot(d)>range*range) return {};
        const auto impact=Bumpers(a,b,dt);
        if(impact || d.dot(d)>4.45*4.45) return impact;
        // Housings are not structural. Only separate them when they still
        // touch in the displayed frame. A passing brush leaves no impulse.
        return Glass(a,b,d);
    }
    // A glancing impact dissipates only the normal component of energy.
    // A fixed object absorbs no motion. Two mobile bodies share the speed
    // change in inverse proportion to their masses.
    static double Damage(double closing,double share=1.)
    {
        const double delta=std::max(0.,closing*share);
        return .048*delta*delta;
    }
    static constexpr double RamStrength=3.;
    static constexpr double RamDamageScale=.70;
    static constexpr double SideScale=.50;
    static double VehicleDamage(double closing,double share,int ram,bool civilian=false,bool broadside=false)
    {
        const double delta=std::max(0.,closing*share);
        // Civilian contact spends energy on both bodies. No ram bonus,
        // invulnerability or takedown credit for hitting traffic.
        if(civilian) return Damage(closing,share)+.17*delta;
        if(ram)
        {
            // A door has less crush space than the longitudinal rails.
            // Scale damage independently from the physical impulse.
            const double base=RamStrength*RamDamageScale*(.146*delta*delta+.95*delta);
            return broadside ? SideScale*(base*1.75+1.4*std::min(7.,delta)) : base;
        }
        return Damage(closing,share)+.32*delta;
    }
    // +1 is A's front hitting B's side or rear, -1 the reverse. Use the
    // swept contact normal, not the centres after a high-speed crossing.
    int Rammer(const ContactBody& a,const ContactBody& b) const
    {
        if(!*this || mirror || closing<=0) return 0;
        auto nose=[&](const ContactBody& from,const ContactBody& to,Point n)
        {
            const double front=from.axis.dot(n);
            if(front<.19 || from.velocity.dot(from.axis)<=0 || from.velocity.dot(n)<=0) return false;
            // A diagonal normal is allowed only on the leading quarter.
            // A sliding door or a reversing bumper cannot win an impact.
            const double ahead=(to.centre-from.centre).dot(from.axis);
            return front>.60 || ahead>from.halfLength*.56;
        };
        const bool first=nose(a,b,normal),second=nose(b,a,normal*(-1));
        if(a.axis.dot(b.axis)<-.65 && a.axis.dot(normal)>.25 && b.axis.dot(normal)<-.25) return 0;
        if(first!=second) return first ? 1 : -1;
        // A deliberate lateral shove can land door to door without a
        // leading bumper. Ignore glancing rubs and ambiguous oncoming hits.
        if(!first && closing>=3.2 && a.axis.dot(b.axis)>.45 &&
           std::abs(a.axis.dot(normal))<.19 && std::abs(b.axis.dot(normal))<.19)
        {
            const double intoA=a.velocity.dot(normal),intoB=-b.velocity.dot(normal);
            if(intoA>std::max(2.4,intoB+1.)) return 1;
            if(intoB>std::max(2.4,intoA+1.)) return -1;
        }
        return 0;
    }
    bool Broadside(const ContactBody& a,const ContactBody& b,int ram) const
    {
        return ram && std::abs(normal.dot(ram>0 ? b.axis : a.axis))<.64;
    }
    enum class Strike { None, Ram, Side };
    Strike Classify(const ContactBody& driver,const ContactBody& target) const
    {
        if(Rammer(driver,target)!=1 || closing<3.2) return Strike::None;
        return Broadside(driver,target,1) ? Strike::Side : Strike::Ram;
    }
    // Use the actual loss after tuning, armour and ram credit. A small
    // nose-to-nose touch should not take control away from either driver.
    static bool Major(double loss,double armour) { return loss>=.20*armour && loss>0.; }
    static double Shake(double change) { return Limit((change-4.)/25.,0.,1.); }

    // Tyre resistance dominates when pushing a parked car. Keep mass
    // transfer symmetric for two moving cars and for high energy impacts.
    static double Split(const ContactBody& a,const ContactBody& b,bool wreckA=false,bool wreckB=false)
    {
        auto inertia=[](const ContactBody& body,bool wreck) {
            if(wreck) return body.mass*2.45;
            return body.mass*(1.+1.15*(1.-Smooth(body.velocity.length()/4.)));
        };
        const double first=inertia(a,wreckA),second=inertia(b,wreckB);
        return second/(first+second);
    }
    Point Correction() const
    {
        // Flexible mirror housings can fold without moving an entire
        // chassis. A solid contact does not need a fresh gap every frame.
        return normal*(mirror ? std::min(.012,depth*.18) : depth+.00005);
    }

    // Intersect the opposing support features on the contact tangent.
    // A corner produces a point, flat panels give an interval. Measuring
    // the common interval keeps a T-bone centred on the striking bumper.
    static Car::ContactPatch Patch(const ContactBody& car,const ContactBody& other,Point toward)
    {
        const auto tangent=toward.normal();
        auto span=[&](const ContactBody& object,Point face) {
            const auto n=object.Local(face),t=object.Local(tangent);
            const double edge=object.shell.Ahead(n)-.024;
            double low=100.,high=-100.;
            for(const auto& v:object.shell.outline) for(double flank:{-1.,1.})
            {
                const Point corner{v.x,v.y*flank};
                if(corner.dot(n)<edge) continue;
                const double at=corner.dot(t);
                low=std::min(low,at); high=std::max(high,at);
            }
            return Point{low,high};
        };
        const auto a=span(car,toward),b=span(other,toward*(-1.));
        const double offset=(other.centre-car.centre).dot(tangent);
        const double lo=Limit(offset+b.x,a.x,a.y),hi=Limit(offset+b.y,a.x,a.y);
        const double mid=.5*(lo+hi);
        const Point relative=other.velocity-car.velocity;
        const double sweep=relative.dot(tangent)/(4.+relative.length());
        const double height=other.bottom-car.bottom+.37*(other.top-other.bottom);
        return {car.Local(toward*car.Project(toward)+tangent*mid),height,hi-lo,sweep};
    }

    // Approximate the centre of pressure by the midpoint of the common
    // contact patch. The travel impulse and rotation are independent. A
    // central blow has no moment, the same blow on opposite corners spins
    // the car in opposite directions. Inertia is for a uniform rectangle.
    double Rotation(const ContactBody& car,const ContactBody& other,Point deltaV) const
    {
        const Point tangent=normal.normal();
        const double offset=(other.centre-car.centre).dot(tangent);
        const double low=std::max(-car.Project(tangent*(-1.)),offset-other.Project(tangent*(-1.)));
        const double high=std::min(car.Project(tangent),offset+other.Project(tangent));
        if(high<=low || closing<1.) return 0;
        const double lever=(high+low)*.5;
        const double inertia=(car.halfLength*car.halfLength+car.halfWidth*car.halfWidth)/3.;
        const double dv=deltaV.dot(normal);
        const double yaw=Limit(-lever*dv*.36/inertia,-1.65,1.65);
        // The tyres resist rotation strongly during a door rub. Progressively
        // lose that resistance in a violent strike. Keep the linear impulse,
        // so parallel cars still separate and damage uses the full impact.
        const double flank=Smooth((std::abs(car.side.dot(normal))-.53)/.39);
        const double breakaway=Smooth((std::abs(dv)-5.)/16.);
        return yaw*(1.-flank*(.84-.56*breakaway));
    }
    // Keep the resolved velocity as a world vector. The body can rotate
    // independently of it, especially in a secondary side impact.
    static void ApplyImpulse(Car& c,Point impulse,double rotation,double reverseLimit=16.,double grip=0.)
    {
        if(impulse.dot(impulse)==0 && rotation==0) return;
        const Point f=c.Direction();
        const double change=f.dot(impulse);
        const Point v=f*c.speed+impulse;
        c.SetVelocity(v,reverseLimit);
        // A lateral push at walking speed must scrub under the tyres,
        // not turn the steering model toward a nearly sideways velocity.
        if(std::abs(c.speed)<4. && std::abs(c.slip)>.06)
            c.impactTime=std::max(c.impactTime,.12);
        // The AI continually corrects towards its lane. Give a human driver
        // equivalent resistance to yaw from light hits across the doors.
        const double kick=std::abs(impulse.dot(f.normal()));
        const double assist=grip*(1.-Smooth((kick-2.)/3.))*Smooth((std::abs(c.speed)-4.)/7.);
        c.yawRate=Limit(c.yawRate+rotation*(1.-.85*assist),-3.,3.);
        // Let even small sideways taps scrub at the tyre patches before
        // drift recovery can steer the whole car toward the impact vector.
        const double across=std::abs(c.speed*std::sin(c.slip));
        if(assist>.2 && kick>.005 && kick<=.45 && std::abs(c.driftSide)<.05 && std::abs(c.slip)<.35 && across<1.)
        {
            // Absorb a series of paint rubs without locking steering every
            // frame. Keep the longitudinal component, not the extra speed.
            c.speed*=std::cos(c.slip);
            c.slip=0.;
        }
        else if(impulse.dot(impulse)>4. || kick>.45)
        {
            // Only absorb newly added side slip. Don't amplify an existing
            // drift or undo an impulse that already straightens the car.
            double remaining=across;
            if(assist>0. && std::abs(c.driftSide)<.05 && std::abs(c.slip)<.35)
            {
                const Point right=Point{std::cos(c.heading),std::sin(c.heading)}.normal();
                const double added=std::max(0.,across-std::abs((v-impulse).dot(right)));
                if(added>0.)
                {
                    c.SetVelocity(v-right*std::copysign(added*.48*assist*Smooth((added-1.)/1.5),v.dot(right)),reverseLimit);
                    remaining=std::abs(c.speed*std::sin(c.slip));
                }
            }
            c.impactTime=std::max(c.impactTime,Limit(.072*remaining+.085*std::abs(rotation),0.,.85));
        }
        if(change< -1) c.longitudinalG=std::max(-1.8,change*.14);
    }
    static void PushDriver(Car& c,Point delta,Point impulse,double rotation=0,Chassis chassis={},double brace=0.)
    {
        c.x+=delta.x; c.y+=delta.y;
        // Separation follows the contact normal. Tangential friction in the
        // impulse can make a square door strike look like a bumper impact.
        const Point side{-std::sin(c.heading),std::cos(c.heading)};
        const double flank=std::abs(delta.dot(side))/std::max(.000001,delta.length());
        // Front corner clipping a door can otherwise yaw the attacker
        // through a half turn while the other driver's tyres still grip.
        if(brace>0 && std::abs(c.driftSide)<.05)
        {
            const double lateral=c.Direction().dot(side)*c.speed;
            const double add=impulse.dot(side);
            const double excess=std::max(0.,std::abs(lateral+add)-std::abs(lateral));
            impulse=impulse-side*std::copysign(.82*brace*excess,add);
            rotation*=1.-.94*brace;
        }
        ApplyImpulse(c,impulse,rotation,16.,std::max(brace,Smooth((flank-.94)/.05)));
        c.Confine(.001,chassis,delta,false);
    }
    // A successful ram protects the attacker's HP, not its bodywork.
    // Use approach speed so visible crushing does not depend on scoring.
    static double SheetLoad(double speed,double loss=0.,bool striker=false)
    {
        return std::max(loss,Limit((speed-1.5)*.017,0.,.60)*(striker ? .52 : 1.));
    }
    double Crush(double loss=0.,bool striker=false) const { return SheetLoad(closing,loss,striker); }
    Point Impulse(const ContactBody& a,const ContactBody& b,bool powered=true) const
    {
        // Scale only the extra kick of a ram. Multiplying the underlying
        // closing speed would create energy in every two-body collision.
        if(mirror) return {};
        if(closing<=0.) return {};
        const double rebound=Smooth((closing-3.)/5.);
        const double separation=powered ? rebound*std::min(.72,closing*.065)+
            (Rammer(a,b) ? RamStrength*1.55*Smooth((closing-3.2)/15.) : 0.) : 0.;
        const auto tangent=normal.normal();
        const double slip=(a.velocity-b.velocity).dot(tangent);
        const double friction=std::min((.17+.28*Smooth(std::abs(slip)/14.))*closing,4.6);
        return normal*(closing+separation)+tangent*Limit(.52*slip,-friction,friction);
    }
    // Tyres and the buckling side absorb half of a broadside. Remove
    // rebound first, then take the remaining closing speed off the striker.
    // Simply halving both impulses leaves the cars closing and the solver
    // would deliver the same hit again on the next pass.
    struct Response
    {
        Point first,second;
        double turnA,turnB;
    };
    static double Force(const ContactBody& a,const ContactBody& b,int ram)
    {
        return ram && InGarage(true,ram>0 ? a.model : b.model) &&
            InGarage(false,ram>0 ? b.model : a.model) ? 2. : 1.;
    }
    Response Resolve(const ContactBody& a,const ContactBody& b,double split,bool powered=true) const
    {
        const auto impulse=Impulse(a,b,powered);
        const auto first=impulse*(-split),second=impulse*(1.-split);
        Response result{first,second,Rotation(a,b,first),Rotation(b,a,second)};
        const int ram=Rammer(a,b);
        if(!ram) return result;
        // Extra police shove acts only on the fleeing car. Do not feed
        // that energy back into the patrol car or double resting contacts.
        const double extra=powered ? (Force(a,b,ram)-1.)*Smooth((closing-1.)/3.) : 0.;
        if(!Broadside(a,b,ram))
        {
            (ram>0 ? result.second : result.first)=(ram>0 ? second : first)*(1.+extra);
            return result;
        }
        const bool fromA=ram>0;
        const double transferred=impulse.dot(normal);
        const double received=transferred*(fromA ? 1.-split : split)*SideScale;
        const double rebound=std::max(0.,transferred-closing)*SideScale;
        const double braking=closing+rebound-received;
        // Keep tangential friction independent of the side kick.
        result.first=first+normal*(transferred*split-(fromA ? braking : received));
        result.second=second+normal*((fromA ? received : braking)-transferred*(1.-split));
        result.turnA*=SideScale;
        result.turnB*=SideScale;
        Point& victim=fromA ? result.second : result.first;
        victim=victim+normal*((fromA ? 1. : -1.)*extra*received);
        return result;
    }
    double Brace(const ContactBody& a,const ContactBody& b,const Response& response,int which) const
    {
        if(Rammer(a,b)!=which || a.axis.dot(b.axis)<-.35) return 0.;
        const double victimTurn=std::abs(which>0 ? response.turnB : response.turnA);
        return (1.-Smooth((closing-4.)/11.))*(1.-Smooth((victimTurn-.34)/1.1));
    }
    static bool PairImpact(Car& a,int first,Car& b,int second,double dt,Contact* impact=nullptr,
                           bool patrolA=false,bool patrolB=false)
    {
        if(std::abs(a.x-b.x)>6+dt*260 || std::abs(a.y-b.y)>6+dt*260) return false;
        const ContactBody one(a,first,patrolA),two(b,second,patrolB);
        const auto hit=Sweep(one,two,dt);
        if(!hit) return false;
        const double split=two.mass/(one.mass+two.mass);
        const auto push=hit.Correction();
        const auto response=hit.Resolve(one,two,split);
        if(impact) *impact=hit;
        PushDriver(a,push*(-split),response.first,response.turnA,{first,patrolA},hit.Brace(one,two,response,1));
        PushDriver(b,push*(1-split),response.second,response.turnB,{second,patrolB},hit.Brace(one,two,response,-1));
        for(int i=0;i<3;++i)
        {
            const auto rest=Sweep(ContactBody(a,first,patrolA),ContactBody(b,second,patrolB),0);
            if(!rest || rest.mirror || rest.depth<.001) break;
            if(i%2) PushDriver(b,rest.normal*(rest.depth+.00005),{},0.,{second,patrolB});
            else PushDriver(a,rest.normal*(-rest.depth-.00005),{},0.,{first,patrolA});
        }
        return true;
    }
};
}
