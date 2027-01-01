#pragma once
#include "RoadContact.h"

// Metres, radians. X forward at spawn, Y right, Z up.
namespace RivWay
{
constexpr double Wheelbase = 2.36, WheelRadius = 0.335;
inline double Approach(double v, double target, double delta)
{
    return v + Limit(target - v, -delta, delta);
}

// Session-only development overrides. Production defaults leave fleet data intact.
struct Balance
{
    double speed=1,armour=1,accel=1,brakes=1,steering=1,grip=1,handbrake=1,damage=1;
    double speedLimit=1,escapeTime=11.,arrestTime=6;
    double reverse=1,coast=1,lock=1,response=1,fade=1,drift=1,boost=1;
};
inline Balance balance{};

namespace Nitrous
{
inline double Power() { return 7.5*balance.boost; }
inline constexpr double Delay=1.6,Refill=.18,DriftRefill=.4;
}

struct Tuning
{
    double top=240, reverse=30, acceleration=8, brake=14, coast=1.5;
    double lock=32, response=150, fade=7, drift=30, grip=7;
    // The default setup is also used by the original test car and Steam pair.
    double lateral=1, boost=0, axle=Wheelbase;
    bool production=false;
    double turnFactor=2;
    double wheelRadius=WheelRadius;

    double SteeringLock(double v) const
    {
        // Keep the full rack travel while parking and making a U-turn.
        const double assist=production ? Smooth(std::abs(v)/14.) : 1.;
        return lock*Pi/180/(1.+fade*.01*std::abs(v)*assist);
    }
    // Parking manoeuvres use the physical wheelbase. Blend in the arcade
    // steering assist gradually rather than doubling the lock at a crawl.
    double RackGain(double v) const { return turnFactor*(.55+.45*Smooth(std::abs(v)/17.)); }
    double TurnRate(double speed,double rack) const { return RackGain(speed)*speed*std::tan(rack)/axle; }
    double CornerGrip(double v,double slide=0.) const
    {
        const double road=turnFactor*(12.8-.032*drift)*lateral;
        const double aero=Smooth((std::abs(v)-15.)/55.);
        // The assisted drift has its own lateral budget. On ordinary
        // tyres, downforce builds with speed and eventually saturates.
        const double base=.76+.32*aero;
        return road*(base+Smooth(slide/.33)*(1.+.59*aero-base))*(1.+.52*slide);
    }
    double LoadedGrip(double v,double slide,double g,double surfaceLoad) const
    {
        // Combined braking/drive and lateral force share each tyre's grip.
        const double demand=Limit(std::abs(g)*9.81/std::max(1.,g<0 ? brake : acceleration),0.,1.);
        const double reserve=std::sqrt(1.-.36*demand*demand*(1.-Smooth(slide/.33)));
        return CornerGrip(v,slide)*reserve*(1.-.39*surfaceLoad);
    }
    double SlideLoss(double v,double throttle) const { return 1.+.063*v+.32*throttle*Thrust(v); }
    // Energy spent dragging the tyres across their rolling direction.
    // Use measured slip, even after the driver countersteers or releases
    // the handbrake. Ordinary cornering below 12 degrees is unaffected.
    static double SideLoss(double speed,double slip)
    {
        const double across=std::abs(std::sin(slip));
        return Smooth((across-.21)/.79)*Smooth(std::abs(speed)/9.)*
               (12.+.24*std::min(65.,std::abs(speed)));
    }

    // Both human and AI inputs use the same torque, braking, drag, grade
    // and speed limiter. A driver chooses a pedal position, never a speed.
    double Roll(double speed,double h,int gas,bool braking,double pedal,double gravity) const
    {
        const double v=std::abs(speed);
        const double vmax=(gas<0 ? reverse : top+4*boost)/3.6;
        const bool stopping=braking || speed*gas<0;
        if(stopping)
        {
            const double force=braking ? 1. : pedal;
            const double resistance=force*brake+(1.-force)*(coast+.0012*v*v);
            const double decel=resistance-std::copysign(1.,speed)*gravity;
            if(decel>=0) speed=Approach(speed,0,decel*h);
            else if(v>.03) speed+=std::copysign(-decel*h,speed);
        }
        else if(!gas)
        {
            // Engine braking, rolling resistance and aerodynamic drag.
            if(v>.03) speed=Approach(speed+gravity*h,0,(coast+.0012*v*v)*h);
            else speed=0;
        }
        else
        {
            const double drive=Thrust(v);
            if(pedal>=1 || v>vmax)
            {
                const double rate=v>vmax ? coast+.0009*v*v : std::max(.25,drive+gas*gravity);
                speed=Approach(speed,gas*vmax,rate*h);
            }
            else
            {
                // Blend wheel thrust and coast resistance, not speed
                // limits. Lifting a trigger must never snap the car back.
                const double drag=coast*Smooth(v/4.)+.0012*v*v;
                const double rate=pedal*drive+gas*gravity-(1.-pedal)*drag;
                speed=gas*Limit(v+rate*h,0.,vmax);
            }
        }
        return speed;
    }

    double Thrust(double v) const
    {
        if(!production) return Limit(acceleration/(1+v*.021)-.00048*v*v,-brake,acceleration);
        // Calibrated launch, then power-limited acceleration against drag.
        // Positive residual thrust models an electronic speed limiter.
        constexpr double hundred=100./3.6;
        const double t=Limit((v-hundred)/std::max(1.,top/3.6-hundred),0,1);
        const double engine=acceleration*(1-.88*t)/(1+1.42*t);
        // Boost builds after the driven wheels bite. Mid-range thrust tapers
        // towards the limiter instead of snapping back to an unboosted speed.
        const double charge=.50+Smooth((v-4)/11)*(1.50-1.60*Smooth((t-.11)/.55));
        return engine+boost*charge;
    }
};
struct Setting
{
    const char* label;
    double Tuning::*value;
    double min,max,step;
};
constexpr Setting Settings[]={
    {"Top speed   km/h",&Tuning::top,30,320,5},
    {"Reverse   km/h",&Tuning::reverse,5,60,5},
    {"Acceleration   m/s2",&Tuning::acceleration,2,24,1},
    {"Braking   m/s2",&Tuning::brake,4,40,1},
    {"Coasting   m/s2",&Tuning::coast,0,10,.5},
    {"Steering lock   deg",&Tuning::lock,10,55,1},
    {"Steering rate   deg/s",&Tuning::response,30,360,10},
    {"Speed sensitivity",&Tuning::fade,0,20,1},
    {"Drift   %",&Tuning::drift,0,100,5},
    {"Grip recovery   /s",&Tuning::grip,1,16,1}
};
constexpr int SettingCount=sizeof(Settings)/sizeof(Setting);

struct Car
{
    double x = -34, y = 0, heading = 0, speed = 0, steer = 0, wheelAngle = 0;
    bool contact = false;
    double slip=0, yawRate=0, lateralG=0, longitudinalG=0;

    bool mainRoad=false;
    double driftSide=0,brakeWindow=0,coastWindow=0;
    double railSpeed=0;
    Point railIncoming{};
    double rearOffset=0,spinOut=0;
    bool burnout=false;
    // Lowest point of the tilted chassis above the local driving surface.
    double clearance=0,impactTime=0,looseLoad=0;
    uint16_t dents=0;
    // Transient contact data, reset each simulation tick. Wear is an
    // integral of rubbing work, not a second impact at every rail joint.
    double scrapeWear=0;
    Point railNormal{},railLocal{};
    // Continuous local contacts for the rendered skin. The old compact mask
    // below remains the save/convoy fallback when a historic contact is unknown.
    // Shape of the actual striking face. A glancing bumper drags the
    // crease along a door. A post or a rail makes a narrower contact.
    struct ContactPatch : Point
    {
        double height,span,drag;
        ContactPatch(Point p,double h=.51,double width=.22,double slide=0.)
            : Point(p),height(h),span(width),drag(slide) {}
        ContactPatch(double px,double py) : ContactPatch(Point{px,py}) {}
        uint16_t Shape() const
        {
            // One exactly representable integer per material alpha channel.
            const auto h=std::lround(Limit(height*100.-24.,1.,63.));
            const auto w=std::lround(Limit(span*25.,0.,31.));
            const auto s=std::lround(15.+15.*Limit(drag,-1.,1.));
            return uint16_t(h|(w<<6)|(s<<11));
        }
    };
    struct Impression
    {
        float x=0,y=0,depth=0,angle=0;
        uint16_t shape=0;
    };
    // Sparse loads for the deformation lattice. Only the first six also
    // have analytic sub-cell creases in the material.
    static constexpr int DetailContacts=6,MaxContacts=24;
    std::array<Impression,MaxContacts> impressions{};
    unsigned wearRevision=0;
    int flatMask=0,stripContact=0,flatLevel=1;
    double flatTime=0;
    // Pressure carries a short unpowered translation, independent of engine
    // speed. Steering assistance and AI speed governors must not eat it.
    Point blast{};
    Point BlastStep(double dt)
    {
        if(blast.dot(blast)<.0025) { blast={}; return {}; }
        const double fade=std::exp(-5.5*dt);
        const Point motion=blast*((1.-fade)/5.5);
        blast=blast*fade;
        return motion;
    }
    double FlatYaw() const
    {
        if(!flatMask || flatTime<=0.) return 0.;
        const double left=(flatMask&1 ? 1. : 0.)+(flatMask&4 ? .5 : 0.);
        const double right=(flatMask&2 ? 1. : 0.)+(flatMask&8 ? .5 : 0.);
        const double v=std::abs(speed);
        const double amount=Smooth(v/8.)*Smooth(flatTime/.58)*Smooth((10.-flatTime)/.28);
        const double wobble=std::sin(6.9*flatTime)+.31*std::sin(12.4*flatTime);
        return std::copysign(1.,speed)*amount*(.008*(right-left)+.081*wobble)/
            std::max(1.,v/35.);
    }
    void RollTyres(double dt)
    {
        flatTime=std::max(0.,flatTime-dt);
        if(flatTime<=0) { flatMask=0; flatLevel=1; }
    }
    static constexpr int SpikeLoss(int level) { return 33+9*(level-1); }
    static constexpr int WaveDamage(int level) { return 29+16*(level-1); }
    Tuning TyreTune(Tuning t) const
    {
        if(flatTime>0)
        {
            t.top*=1.-SpikeLoss(flatLevel)*.01;
            t.acceleration*=.55-.1*(flatLevel-1); t.boost=0;
            t.grip*=.79; t.response*=.76; t.turnFactor*=.84;
        }
        return t;
    }
    void Repair() { stripContact=flatMask=0; flatTime=0; flatLevel=1; dents=0; impressions={}; wearRevision=0; }
    void Dent(Point toward,double severity,ContactPatch patch=Point{})
    {
        if(severity<=.002) return;
        const Point front{std::cos(heading),std::sin(heading)};
        const double along=toward.dot(front),side=toward.dot(front.normal());
        if(patch.dot(patch)>.1)
        {
            // Combine energy at nearby strikes, keeping distinct loads across
            // the doors, pillars and ends, including different impact heights.
            Impression* slot=&impressions.front();
            const auto depth=float(Limit(.55+11.6*std::sqrt(severity),.85,7.55));
            double shortest=.24*.24;
            bool merge=false;
            for(auto& stamp:impressions)
            {
                const auto delta=Point{stamp.x,stamp.y}-patch;
                const double dz=stamp.shape ? patch.height-.01*(24+(stamp.shape&63)) : 0.;
                const double distance=delta.dot(delta)+dz*dz;
                if(stamp.depth>0. && distance<shortest)
                {
                    slot=&stamp; shortest=distance; merge=true;
                }
                else if(!merge && stamp.depth<slot->depth) slot=&stamp;
            }
            if(merge || depth>slot->depth)
            {
                const double old=merge ? slot->depth : 0.;
                const auto w=depth/(old+depth);
                const auto dir=std::atan2(side,along);
                slot->x+=float((patch.x-slot->x)*w);
                slot->y+=float((patch.y-slot->y)*w);
                if(depth>=old*.72 || !slot->shape) slot->shape=patch.Shape();
                slot->angle=float(std::remainder(slot->angle+std::remainder(dir-slot->angle,2.*Pi)*w,2.*Pi));
                slot->depth=float(std::min(10.5,std::hypot(old,double(depth))));
                ++wearRevision;
            }
        }
        const int panel=std::abs(side)>std::abs(along) ? 0 : along>0. ? 1 : 2;
        auto press=[&](int flank,double load) {
            const int shift=4*panel+2*flank;
            const int old=(dents>>shift)&3;
            const int level=std::min(3,std::max(old+1,load>=.29 ? 3 : load>=.11 ? 2 : 1));
            dents=uint16_t((dents&~(3<<shift))|(level<<shift));
        };
        press(side>=0.,severity);
        if(panel && std::abs(side)<.17*std::abs(along) && severity>.07)
            press(side<0.,severity*.79);
    }
    bool Burnout() const { return burnout && std::abs(speed)<.03; }
    double WheelAngle(int wheel) const { return wheelAngle+(wheel<2 ? 0. : rearOffset); }
    void RollWheels(double distance,double radius)
    {
        wheelAngle=std::remainder(wheelAngle+distance/radius,2*Pi);
    }
    bool Drifting() const { return std::abs(driftSide)>.19 && std::abs(slip)>.065 && speed>10; }
    double Course() const { return heading+slip; }
    Point Direction() const { return {std::cos(Course()),std::sin(Course())}; }
    void SetVelocity(Point v,double reverseLimit=16.)
    {
        const double magnitude=v.length();
        const bool reverse=magnitude<=reverseLimit && v.dot({std::cos(heading),std::sin(heading)})<0;
        speed=reverse ? -magnitude : std::min(magnitude,144.);
        slip=magnitude<.001 ? 0 : std::remainder((v*(reverse ? -1. : 1.)).heading()-heading,2*Pi);
    }
    // Resolve each axle's lateral velocity, including its share of yaw.
    // Longitudinal drag is small on rolling wheels and large on bodywork.
    Point Tyres(Point velocity,double axle,double inertia,double h,double roll=0.,double landing=0.,bool coast=false,
                double stability=0.)
    {
        const Point front{std::cos(heading),std::sin(heading)},right=front.normal();
        const double wheel=Smooth((std::cos(roll)-.45)/.5);
        const double half=axle*.5;
        const double normal=9.81*h+std::min(8.,landing);
        const double longitudinal=velocity.dot(front),lateral=velocity.dot(right);
        const double limit=normal*(.68+.42*wheel)*(1.-.33*looseLoad)*(1.+.23*stability);
        const double drag=coast ? Approach(longitudinal,0.,normal*(.64-.44*wheel))-longitudinal : 0.;
        const double available=std::sqrt(std::max(0.,limit*limit-drag*drag));
        // A braking car hit on the flank loads the front tyres first.
        // Brake-force distribution counters the resulting yaw while the
        // car still has enough grip for stability control.
        const double load=Limit(.5-.17*longitudinalG*(1.-.8*stability),.29,.71);
        auto tyre=[&](double drift,double weight) {
            return -Limit(drift/(1.+half*half/inertia),-available*weight,available*weight);
        };
        const double nose=tyre(lateral+half*yawRate,load);
        const double rear=tyre(lateral-half*yawRate,1.-load);
        yawRate=Limit(yawRate+(nose-rear)*half/inertia,-4.,4.)*std::exp(-h*(.74+3.8*stability));
        return front*(longitudinal+drag)+right*(lateral+nose+rear);
    }
    void Scrub(double h,double axle,double reverseLimit=16.)
    {
        // Assist only the short, grounded impact recovery. Normal drifting
        // and the independent airborne / landing solver retain their grip.
        const double side=std::abs(speed*std::sin(slip));
        const double stability=(1.-Smooth((side-6.)/13.))*(1.-.65*looseLoad);
        const auto velocity=Tyres(Direction()*speed,axle,.30*axle*axle,h,0.,0.,false,stability);
        heading=std::remainder(heading+yawRate*h,2.*Pi);
        SetVelocity(velocity,reverseLimit);
        impactTime=std::max(0.,impactTime-h);
        // At walking pace static friction catches the last sideways creep.
        // Keep the signed forward component so a driver can reverse instead
        // of applying the next burst of torque along a nearly lateral vector.
        if(std::abs(speed)<.45 && std::abs(slip)>Pi*.25 && std::abs(yawRate)<.12)
        {
            speed*=std::cos(slip);
            slip=0.;
        }
        if(std::abs(speed*std::sin(slip))<std::min(.45,.003+.03*std::abs(speed)) && std::abs(yawRate)<.12)
        {
            // Take out the last few cm of tyre scrub when grip returns.
            // Otherwise Corner converts the remaining lateral velocity to a
            // steering input, while AI drivers simply damp it away.
            // A fast backwards slide can be stored as positive speed with
            // slip near pi. Respect the same reverse limit as Corner when
            // converting it back to a signed speed for controls and network.
            speed=std::max(-reverseLimit,speed*std::cos(slip));
            slip=0.;
            impactTime=0.;
        }
    }

    void Recover(const RoadHit& hit)
    {
        const double facing=hit.facing(heading);
        const auto wear=dents;
        const auto marks=impressions;
        const auto revision=wearRevision;
        *this=Car{};
        dents=wear;
        impressions=marks;
        wearRevision=revision;
        mainRoad=hit.main();
        x=hit.centre.x; y=hit.centre.y; heading=facing;
    }
    void ResetToRoad() { Recover(DrivingRoad({x,y},mainRoad)); }

    void Confine(double dt,Chassis shape={},Point movement={},bool gravel=true)
    {
        const Point axis{std::cos(heading),std::sin(heading)};
        const Point centre{x,y};
        double loose=0.;
        if(gravel && std::abs(speed)>5.)
        {
            const auto road=DrivingRoad(centre,mainRoad);
            if(road.distance>road.halfWidth-2.4)
            {
                loose=ShoulderLoad(road,centre);
                const double axle=.574*Body::Outline(shape,.32).reach[0];
                for(double offset:{-axle,axle})
                {
                    const auto p=centre+axis*offset;
                    loose=std::max(loose,ShoulderLoad(DrivingRoad(p,mainRoad),p));
                }
                // Loose ground slows the tyres progressively. At low speed
                // full reverse torque is available for backing off a bank.
                const double drag=loose*(2.65+.175*std::abs(speed)+.00166*speed*speed);
                speed=Approach(speed,0.,drag*dt);
                yawRate*=1.-.42*loose*dt;
            }
        }
        if(dt>0.) looseLoad+=(loose-looseLoad)*(1.-std::exp(-12.*dt));
        // Always undo the entire swept motion into a wall. Only existing
        // overlap (yaw, another driver pressing us into a corner, etc.)
        // is eased out, with one shared budget across overlapping spans.
        // A rotating shell sweeps more than the displacement of its
        // centre. Allow for the outer bumper and for a bot unwinding a
        // slide at up to 1.6 rad/s, even at zero forward speed.
        const double turn=std::abs(yawRate)+1.6*Smooth(std::abs(slip)/.24);
        double relief=Limit(dt*(1.5+.04*std::abs(speed)+2.8*turn),.0004,.12);
        for(int pass=0;pass<4;++pass)
        {
            const Point p{x,y};
            auto hit=RoadsideContact::Find(p-movement,p,axis,shape,mainRoad,RoadsideContact::World(),clearance);
            if(!hit) return;
            const bool brush=hit.SlideAlong(p,axis,Direction()*(speed<0. ? -1. : 1.),shape);
            const double inward=std::max(0.,movement.dot(hit.normal));
            // At speed the bevel test above already limits a brush to
            // a few centimetres. Resolve a high-energy hit and any
            // secondary wall it reaches completely in the same tick.
            const bool ease=dt>0. && impactTime<=0. && (std::abs(speed)<4. || brush);
            movement={};
            const double push=ease ? std::min(hit.depth+.00001,inward+relief) : hit.depth+.00001;
            if(ease) relief-=std::max(0.,push-inward);
            x-=hit.normal.x*push; y-=hit.normal.y*push;
            const auto material=hit.surface->kind;
            using Kind=RoadsideContact::PartKind;
            const bool edge=material==Kind::Rail || material==Kind::End || material==Kind::Wall ||
                            material==Kind::Divider || material==Kind::Bank;
            // Multiple separating axes may be needed at a joint. Count
            // the time against the surface just once per physics step.
            Scrape(hit.normal,pass ? 0. : dt,edge,hit.ContactPoint({x,y},axis,shape),brush);
            if(relief<=1.e-7) return;
        }
    }

    void Scrape(Point normal,double dt,bool edge=true,Point local={},bool brush=false)
    {
        // Measure closing speed against the face, not speed along it.
        // Steering into a rail at grazing incidence loads the sidewall
        // continuously. It must not register as a series of impacts.
        contact=true;
        const Point velocity=Direction()*speed;
        const double into=brush ? 0. : velocity.dot(normal);
        if(!brush && into<=0.) return;
        const bool impact=into>4. && into>std::abs(speed)*.21;
        if(railSpeed==0. || (impact && into>railSpeed))
        {
            railNormal=normal;
            railLocal=local;
        }
        if(impact && into>railSpeed)
        {
            railSpeed=into;
            railIncoming=velocity;
            impactTime=std::max(impactTime,Limit(into*.017,.09,.53));
        }
        const Point tangent=velocity-normal*into;
        const double along=tangent.length();
        // The first 120 Hz step out of a standstill is often below .1 m/s.
        // Keep a glancing launch along the rail, including in reverse.
        if(along<.001 || along<.22*into)
        {
            speed=slip=yawRate=driftSide=brakeWindow=coastWindow=0;
            return;
        }
        const double sign=speed<0 ? -1. : 1.;
        if(!impact)
        {
            // A grazing blow rubs off momentum along the face. Keep
            // manoeuvring torque at walking pace, then add sustained
            // resistance even when the inward angle is very shallow.
            const double load=Smooth((along-1.)/8.);
            const double friction=(edge ? 1. : .62)*load;
            const double drag=friction*((6.+.29*along)*dt+.23*into);
            speed=sign*std::max(0.,along-drag);
            scrapeWear+=.19*std::min(along,drag);
            // At a crawl a few centimetres per second along a bumper
            // should not feed a near-right-angle slip into grip recovery.
            const double swivel=std::remainder((tangent*sign).heading()-Course(),2*Pi);
            slip=std::remainder(slip+swivel*Smooth(along/3.),2*Pi);
            // The rail resists inward yaw; it never steers us away.
            if(yawRate*tangent.normal().dot(normal)>0) yawRate=0;
            return;
        }
        const double rebound=Limit((into-9.)*.025,0.,.82);
        const Point outgoing=tangent*std::max(0.,1-.22*dt-.18*into/along)-normal*rebound;
        speed=sign*outgoing.length();
        slip=std::remainder((outgoing*sign).heading()-heading,2*Pi);
        // An oblique blow puts torque on the leading corner. The incoming
        // normal sets the angular impulse, not a target road heading.
        const Point nose{std::cos(heading),std::sin(heading)};
        const double lever=nose.dot(normal)*nose.normal().dot(normal);
        yawRate=Limit(yawRate-.022*into*lever,-3.,3.);
    }

    void DriftInput(double h,int gas,double turn,bool braking,bool hand,const Tuning& tune)
    {
        if(speed<10 || tune.drift<=0)
        {
            brakeWindow=coastWindow=0;
            driftSide=Approach(driftSide,0,7*h);
            return;
        }
        // Rear load falls only while braking and steering together. A tap
        // followed later by a turn cannot spend previously accumulated time.
        const bool counter=driftSide*turn<0;
        const bool prepare=braking && speed>12 && std::abs(turn)>.15 && !counter;
        // Once sliding, let handbrake pressure bleed off through the same
        // window. Releasing the button must not halve yaw in one frame.
        if(prepare && (hand || coastWindow<=0)) brakeWindow=std::min(.26,brakeWindow+h);
        else brakeWindow=coastWindow>0 ? std::max(0.,brakeWindow-1.7*h) : 0.;
        const bool enter=prepare && (coastWindow>0 || brakeWindow>=(hand ? .055 : .095));
        if(enter || (coastWindow>0 && gas>0 && turn*driftSide>.03)) coastWindow=.22;
        else coastWindow=std::max(0.,coastWindow-h*(turn*driftSide>.03 ? .6 : 1.));
        // Carry rear load through a brief lift, steering tap or correction.
        // Sustained counter-steering catches the rear without initiating
        // another slide on the opposite lock.
        const double load=coastWindow>0 && !counter ? turn*(1.+.65*(1.-std::abs(turn))) : 0.;
        const double rate=load==0 && coastWindow>0 && !counter ? 2.6 : hand ? 7. : 5.8;
        driftSide=Approach(driftSide,load,h*rate);
        if(driftSide==0 && coastWindow>0) brakeWindow=coastWindow=0;
    }
    void RearSlip(double h,double v,double rate,const Tuning& tune,double handLoad,bool counter)
    {
        const double slide=std::abs(driftSide);
        const double force=(1.+.79*handLoad)*tune.drift*.021*Limit(v/36,.45,1.4);
        const double recovery=counter ? 10. : .33+tune.grip*1.35*(1-slide)*(1-slide);
        slip-=driftSide*force*h;
        const double rolling=-Limit(v/14,0,1)*Limit(rate*.067,-.072,.072)*(1-slide);
        slip+=(rolling-slip)*(1-std::exp(-recovery*h));
    }
    void Corner(double h,double turn,bool stopping,double v,double ds,const Tuning& tune)
    {
        if(impactTime>0.)
        {
            const Point before=Direction()*speed;
            Scrub(h,tune.axle);
            const auto step=(before+Direction()*speed)*(.5*h);
            x+=step.x; y+=step.y;
            brakeWindow=driftSide=coastWindow=spinOut=0.;
            return;
        }
        if(spinOut!=0)
        {
            const double course=Course();
            x+=std::cos(course)*ds; y+=std::sin(course)*ds;
            const bool catchSlide=turn*spinOut<-.4;
            heading=std::remainder(heading+spinOut*h,2*Pi);
            slip=std::remainder(course-heading,2*Pi);
            const double scrub=std::max(13.5*std::abs(std::sin(slip)),Tuning::SideLoss(speed,slip));
            speed=Approach(speed,0.,(5.5+scrub)*h);
            spinOut=Approach(spinOut,0.,h*(catchSlide ? 10. : 4.4));
            yawRate=spinOut;
            brakeWindow=driftSide=coastWindow=0;
            return;
        }
        // A rearward impulse is reverse travel, never a target heading for
        // the steering rack. A cinematic impact integrates its full vector
        // separately until the tyres regain traction.
        if(std::abs(slip)>Pi*.5)
        {
            speed=Limit(-speed,-16.,144.);
            ds=-ds;
            slip=std::remainder(slip+Pi,2*Pi);
        }
        const double lock=tune.SteeringLock(v);
        const double slide=std::abs(driftSide);
        const bool counter=driftSide*turn<0;
        const double rate=std::min(tune.response*Pi/180,lock*(turn!=0 ? 8. : 11.));
        steer=Approach(steer,turn*lock,h*rate*(counter ? 2.1 : 1.));
        const double input=Limit(steer/std::max(.001,lock),-1,1);
        const double grip=tune.LoadedGrip(v,slide,longitudinalG,looseLoad);
        const double cap=grip/std::max(1.,v)*(stopping ? .89+.11*Smooth(slide/.24) : 1.);
        const double demand=tune.TurnRate(speed,lock);
        const double factor=input*(1-.28*slide)+driftSide*.28;
        const double target=Limit(demand,-cap,cap)*factor+FlatYaw();
        yawRate+=(target-yawRate)*(1-std::exp(-h*(9+tune.grip*.76)));
        const double course=Course(),priorSlip=slip;
        // Counter-steering already unloads the rear tyres faster than
        // centring the wheel. Use that continuous load for grip recovery
        // rather than selecting maximum grip at the first opposite input.
        RearSlip(h,v,yawRate,tune,Smooth((brakeWindow-.10)/.070),false);
        // Bound the slip correction in radians per second, easing into the
        // limit without distorting small inputs or the direction of travel.
        const double change=slip-priorSlip;
        const double excess=std::abs(change)/h-1.55;
        if(excess>0.)
            slip=priorSlip+std::copysign(h*(1.55+.65*(1.-std::exp(-excess/.65))),change);
        if(slide>.3 && std::abs(slip)>1.08 && !counter)
        {
            // Beyond the tyres' recovery range the rear swings out, scrub
            // removes kinetic energy and a fresh input is required to re-enter.
            spinOut=-std::copysign(4.25,slip);
            brakeWindow=coastWindow=driftSide=0;
        }
        const double direction=course+yawRate*h*.5;
        x+=std::cos(direction)*ds; y+=std::sin(direction)*ds;
        // Recover some side slip by redirecting velocity under the tyres.
        // Only part of it turns the body, even after a lateral impact.
        const double alignment=(priorSlip-slip)*(.67+.33*Smooth(slide));
        heading=std::remainder(heading+yawRate*h+alignment,2*Pi);
    }
    void Update(double dt,int gas,double turn,bool brake,const Tuning& tune={},bool handbrake=false,double pedal=1.,Chassis chassis={})
    {
        if(dt<=0) return;
        clearance=0;
        pedal=Limit(pedal,0.,1.);
        if(pedal<=0) gas=0;
        const auto road=DrivingRoad({x,y},mainRoad);
        if(BeyondBoundary(road,{x,y})) { Recover(road); return; }
        mainRoad=road.main();
        dt=std::min(dt,.25);
        const int steps=int(std::ceil(dt*120));
        const double h=dt/steps;
        contact=false;
        railSpeed=scrapeWear=0;
        for(int i=0;i<steps;i++)
        {
            const Point start{x,y};
            const Point forward=tune.production ? Direction() : Point{std::cos(heading),std::sin(heading)};
            const double grade=Gradient({x,y},mainRoad).dot(forward);
            const double incline=1/std::sqrt(1+grade*grade);
            const double gravity=-9.81*grade*incline;
            const double old=speed;
            const double v=std::abs(speed);
            const bool stopping=brake || handbrake || speed*gas<0;
            if(tune.production) DriftInput(h,gas,turn,handbrake || brake || (gas<0 && pedal>.18),handbrake,tune);
            speed=tune.Roll(speed,h,gas,brake || handbrake,pedal,gravity);
            if(handbrake)
                speed=Approach(speed,0.,h*tune.brake*(.88-.65*std::abs(driftSide))*balance.handbrake);
            // Both pedals first brake normally. At rest the front axle
            // holds the car while torque spins only the driven rear tyres.
            burnout=brake && gas>0 && !handbrake && std::abs(speed)<.03;
            if(burnout)
            {
                speed=yawRate=slip=driftSide=brakeWindow=coastWindow=0;
                rearOffset=std::remainder(rearOffset+h*pedal*15./tune.wheelRadius,2*Pi);
            }
            if(tune.production)
            {
                const double loss=std::abs(driftSide);
                if(!spinOut && impactTime<=0)
                {
                    const double scrub=loss>0 && speed>0 ? loss*tune.SlideLoss(v,!stopping && gas>0 ? pedal : 0.) : 0.;
                    speed=Approach(speed,0.,h*(scrub+Tuning::SideLoss(v,slip)));
                }
                // Track signed travel along the road before the contact solver
                // changes speed. Only the horizontal displacement uses incline.
                const double ds=speed*h;
                Corner(h,turn,stopping,v,ds*incline,tune);
                RollWheels(std::copysign(ds,speed),tune.wheelRadius);
                Confine(h,chassis,Point{x,y}-start);
                lateralG+=(Limit(speed*yawRate/9.81,-2.4,2.4)-lateralG)*(1-std::exp(-9*h));
                longitudinalG+=(Limit((speed-old)/(h*9.81),-1.7,1.35)-longitudinalG)*(1-std::exp(-10*h));
                continue;
            }
            const double steering=tune.SteeringLock(v);
            steer=Approach(steer,turn*steering,tune.response*Pi/180*h);
            // Bicycle model with a finite lateral grip budget. The body and
            // velocity settle separately, most noticeably when braking in a turn.
            const double demand=speed*std::tan(steer)/tune.axle;
            const double grip=(12.8-.032*tune.drift)*(stopping?.68:1)*tune.lateral;
            const double limit=grip/std::max(v,1.);
            const double target=Limit(demand,-limit,limit);
            yawRate+=(target-yawRate)*(1-std::exp(-h*(8+tune.grip*.7)));
            const double yaw=yawRate*h;
            const double drifting=Limit(v/13,0,1)*tune.drift*.01;
            const double lag=-drifting*Limit(yawRate*(stopping?1.5:.62),-.95,.95);
            slip+=(lag-slip)*(1-std::exp(-tune.grip*h));
            const double ds=speed*h;
            const double angle=heading+yaw*.5+slip;
            x+=std::cos(angle)*ds*incline;
            y+=std::sin(angle)*ds*incline;
            heading=std::remainder(heading+yaw,2*Pi);
            Confine(h,chassis,Point{x,y}-start);
            lateralG+=(Limit(speed*yawRate/9.81,-1.4,1.4)-lateralG)*(1-std::exp(-9*h));
            longitudinalG+=(Limit((speed-old)/(h*9.81),-1.5,1.)-longitudinalG)*(1-std::exp(-10*h));
            RollWheels(ds,tune.wheelRadius);
        }
    }
};
}
