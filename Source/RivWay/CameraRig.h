#pragma once
#include "RoadSession.h"
#include "RoadContact.h"

namespace RivWay::CameraRig
{
// Chase camera in world degrees. A rail constrains the tyre velocity while
// the nose can still turn into the barrier. Follow that course continuously,
// even when successive physics steps disagree about surface contact.
inline double CourseOffset(const Car& car)
{
    const double slip=std::remainder(car.slip,2.*Pi);
    const double blend=Smooth(std::abs(car.speed)/7.)*(1.-Smooth((std::abs(slip)-.86)/.85));
    // At low speed a small sideways impulse can change the velocity
    // bearing by ten degrees before the tyres catch it. Don't swing the
    // boom into a passing door. Keep the usual follow through a steered
    // bend or drift, and ease back to the course for a real slide.
    const double lateral=std::abs(car.speed*std::sin(slip));
    const double steering=std::max(std::abs(car.steer)/.019,std::abs(car.driftSide)/.12);
    const double follow=Smooth(std::max(steering,(lateral-1.2)/2.));
    return Limit(slip,-.72,.72)*(.79*180./Pi)*blend*follow;
}

// Presentation only. Sample continuous waves without consuming simulation RNG.
// Neither the steering nor the follow spring feeds back the shake.
struct Vibration
{
    double road=0.,phase=0.,pitch=0.,yaw=0.,roll=0.;
    void Update(double dt,bool driving,double amount,bool boost,double impact)
    {
        if(!driving || amount<=0.)
        {
            road=pitch=yaw=roll=0.;
            return;
        }
        const double rumble=boost ? .095 : 0.;
        road+=(rumble-road)*(1.-std::exp(-12.*dt));
        phase=std::fmod(phase+dt,10.);
        const double wave=2.*Pi*phase;
        // Taper the end of the envelope, including tiny residual impulses
        // from a remote driver's snapshot, without cutting off a firm hit.
        const double kick=Limit(impact,0.,1.)*Smooth((impact-.055)/.15);
        pitch=amount*(road*(.67*std::sin(9.7*wave)+.33*std::sin(6.3*wave))+
                      kick*(1.24*std::sin(7.2*wave)+.47*std::sin(11.*wave)));
        yaw=amount*(road*.55*std::sin(8.1*wave)+kick*.91*std::cos(5.8*wave));
        roll=amount*(road*.85*std::cos(5.4*wave)+kick*1.45*std::sin(4.7*wave));
    }
};

struct Follow
{
    double yaw=0.,aim=0.,pitch=0.,roll=0.,fov=74.,pace=0.,wall=0.;

    void Update(double dt,bool reset,bool orbit,bool contact,bool boosting,
                double bearing,double tilt,double bank,double lens,double speed)
    {
        if(reset)
        {
            yaw=aim=bearing; pitch=tilt; roll=bank; fov=lens; pace=speed;
            wall=contact ? 1. : 0.;
            return;
        }
        const auto blend=[dt](double rate){return 1.-std::exp(-rate*dt);};
        wall=contact ? 1. : std::max(0.,wall-dt*3.);
        // Filter the target as well as the arm so a single contact impulse
        // cannot reverse the camera sweep. Manual orbit stays responsive.
        aim+=std::remainder(bearing-aim,360.)*(orbit ? 1. : blend(32.-18.*wall));
        const double step=(orbit ? 720. : 210.-80.*wall)*dt;
        yaw+=Limit(std::remainder(aim-yaw,360.)*blend(orbit ? 30. : 12.-4.*wall),-step,step);
        pitch+=(tilt-pitch)*blend(orbit ? 30. : 9.);
        roll+=(bank-roll)*blend(8.);
        pace+=(speed-pace)*blend(8.);
        fov+=(lens-fov)*blend(boosting ? 10. : 5.4);
    }
};

// Body-relative centimetres and degrees. Keep rear-facing yaw unwrapped
// across the centre line so cars on either side get the same left pan.
struct IntroPose
{
    Point eye;
    double height,yaw,pitch,roll,fov;
};
// A patrol escort is behind the suspects at police starts. Pan to the
// suspects first and let each car leave the average as it passes the lens.
struct ArrivalFrame
{
    Point sum;
    double weight=0.,height=0.;
    void Add(Point local,double z)
    {
        const double w=Smooth((245.-local.x)/1700.)/std::max(1.,-local.x/1700.);
        sum=sum+local*w;
        height+=z*w;
        weight+=w;
    }
    Point Target() const { return sum*(1./std::max(.55,weight)); }
    double Height() const { return height/std::max(.55,weight); }
};
inline IntroPose Introduction(double countdown,bool arriving,Point target={},double targetZ=80.)
{
    const double t=(RoadSession::IntroDuration-countdown)*.5;
    const double close=Smooth(t/(arriving ? .59 : .89));
    const double back=arriving ? Smooth((t-.63)/.54)*(1.-Smooth((t-2.62)/.94)) : 0.;
    const double pull=Smooth((t-(arriving ? .94 : 1.55))/(arriving ? .6 : 2.25));
    const double rise=Smooth((t-.95)/.57);
    const double settle=Smooth((t-2.62)/(RoadSession::IntroDuration*.5-2.62));
    const double push=close*(1.-pull);
    Point eye{-612.+204.*push,-162.*push};
    const double z=169.-114.*push+(arriving ? 52.*rise*(1.-settle) : 0.);
    // When the pack reaches the camera, ease back to the road axis
    // instead of following a bumper through a full 180 degree turn.
    const double ahead=std::max(485.,eye.x-target.x);
    const double bearing=Limit(std::atan2(eye.y-target.y,ahead)*180./Pi,-74.,74.);
    const double pitch=Limit(std::atan2(targetZ-z,ahead)*180./Pi,-11.,7.);
    return {eye,z,
            15.*push*(1.-back)+(-180.+bearing)*back,
            (-6.6+9.4*push)*(1.-back)+pitch*back,
            7.*push-5.*back,
            74.-16.*push-10.*back};
}

// Centimetres relative to the simulated centre of mass. The viewing
// direction stays in the incoming velocity frame as the body spins.
struct Shot
{
    Point offset;
    double height,roll,fov;
};
inline Shot Track(const CrashShot& crash,double heading)
{
    const double seconds=Limit(crash.Time(),0.,CrashShot::Duration);
    const double speed=Limit(crash.force/90.,.23,1.);
    const double axis=crash.incoming.length()>1 ? crash.incoming.heading() : heading;
    const Point forward{std::cos(axis),std::sin(axis)};
    // Open low over the rear quarter, cut to a lateral tracking shot.
    const bool side=seconds>1.78 && !crash.tracking;
    const double slide=seconds-1.78;
    const double pull=1.-std::exp(-seconds*1.4);
    const double along=side ? 145.-slide*247. : -397.-88.*pull-121.*speed;
    const double across=side ? 481.+slide*64. : 226.+178.*pull;
    return {forward*along-forward.normal()*(across*crash.side),
            side ? 132.-slide*76. : -40.+117.*pull,
            crash.side*(side ? -2. : 6.*(1.-pull)),
            side ? 63. : 68.+11.*pull};
}

// The parapets and dividers are drawn in batches outside UE's trace scene.
// Sweep a widening sight line over the same finite spans that received
// the hit. Solve for pitch, preserving azimuth, lens and subject distance.
inline Shot ClearVerge(Shot view,Point centre,bool upper,double aimZ,
                       const RoadsideContact::Grid& grid=RoadsideContact::World())
{
    const Point ray=view.offset*.01;
    const double reach=ray.length();
    if(reach<.01) return view;
    const double slope=view.height*.01/reach;
    double pitch=slope;
    const int steps=int(std::ceil(reach/.25));
    grid.Visit(centre,centre+ray,[&](const RoadsideContact::Solid& s) {
        using enum RoadsideContact::PartKind;
        if(s.kind==Curb || s.kind==Island) return;
        if(s.upper!=upper && DeckRise(centre)>3.1) return;
        const auto n=s.axis.normal();
        const auto delta=centre-s.middle;
        const double x=delta.dot(s.axis),y=delta.dot(n);
        const double dx=ray.dot(s.axis),dy=ray.dot(n);
        if(std::abs(x) > s.length+std::abs(dx)+2.25 ||
           std::abs(y) > s.width+std::abs(dy)+2.25) return;
        // The bank contour marks the very toe of a rising face.
        const double height=s.kind==Bank ? 1.55 : s.height;
        for(int i=1;i<=steps;++i)
        {
            const double t=double(i)/steps;
            const double u=x+t*dx,v=y+t*dy;
            const double gap=s.Round() ? std::sqrt(u*u+v*v)-s.width :
                std::max(std::abs(u)-s.length,std::abs(v)-s.width);
            // Ease up before the lens reaches the rail. Keep this cone
            // narrow at the subject so spans behind the car have no effect.
            const double margin=.30+1.95*t;
            if(gap>=margin) continue;
            const double blend=Smooth((margin-gap)/(margin-.20));
            const auto foot=s.middle+s.axis*Limit(u,-s.length,s.length);
            const double top=Surface(foot,s.upper)+height+.83+.48*(1.-t);
            const double rise=(top-aimZ)/std::max(.65,t*reach);
            pitch=std::max(pitch,slope+(rise-slope)*blend);
        }
    });
    if(pitch>slope)
    {
        view.offset=view.offset*std::sqrt((1.+slope*slope)/(1.+pitch*pitch));
        view.height=view.offset.length()*pitch;
    }
    return view;
}

// The 1/r projection dominates this small allowance for distant legibility.
inline double LegendSize(double range,bool covered,bool finish)
{
    return std::min(covered ? 1.6 : 9.,(.86+.018*range)*(finish ? 1.25 : 1.));
}
}
