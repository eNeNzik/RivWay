#include "../Source/RivWay/CameraRig.h"
#include <cassert>
#include <cstdio>

using namespace RivWay;
int main()
{
    for(int hz:{30,60,120})
    {
        Car car;
        car.speed=32.; car.slip=.54;
        const double dt=1./hz;
        CameraRig::Follow follow;
        const double initial=179.+CameraRig::CourseOffset(car);
        follow.Update(dt,true,false,false,false,initial,-6.,0.,76.,.5);
        for(int frame=0;frame<hz;++frame)
        {
            // The body rubs the rail on alternate frames. Toggling the
            // contact flag must not swing the view back to the bonnet.
            car.contact=frame%2==0;
            follow.Update(dt,false,false,car.contact,false,179.+CameraRig::CourseOffset(car),
                          -6.,car.contact ? 1. : -1.,76.,.5);
            assert(std::abs(follow.yaw-initial)<1.e-6 && std::abs(follow.roll)<.26);
        }
        for(int frame=1;frame<=2*hz;++frame)
        {
            const double prev=follow.yaw;
            const double target=initial+frame*60.*dt;
            follow.Update(dt,false,false,false,false,std::remainder(target,360.),-6.,0.,76.,.5);
            assert(follow.yaw>=prev && follow.yaw-prev<80.*dt && target-follow.yaw<11.);
        }
        const double prev=follow.yaw;
        follow.Update(dt,false,false,true,false,prev+120.,-6.,0.,76.,.5);
        assert(follow.yaw-prev<=130.*dt+1.e-6);
    }
    // An interceptor entering the zone at an angle should still see the
    // single suspect approaching the opposite side of the road.
    for(double side:{-1.,1.})
    {
        CameraRig::ArrivalFrame pack;
        pack.Add({-1290.,side*1530.},80.);
        pack.Add({630.,-side*700.},80.);
        const auto view=CameraRig::Introduction(RoadSession::IntroDuration-2.4,true,pack.Target(),pack.Height());
        const Point target={-1290.,side*1530.};
        const auto error=std::remainder((target-view.eye).heading()*180./Pi-view.yaw,360.);
        assert(std::abs(error)<view.fov/2.);
    }
    for(bool arrivals:{false,true}) for(double side:{-1.,1.})
    {
        const auto at=[&](double t)
        {
            return CameraRig::Introduction(RoadSession::IntroDuration-2*t,arrivals,
                {-8000.+3000.*t,side*390.},80.);
        };
        // Opponents start outside the camera frustum. The first second
        // frames the driver's car even if there is no pack to reveal.
        assert(at(.3).yaw>=0 && at(.3).yaw<20.);
        const auto low=at(arrivals ? .60 : .91);
        assert(low.eye.y < -140. && low.height<65. && low.yaw>10.);
        const auto pack=at(1.73);
        if(arrivals)
        {
            assert(pack.yaw<-150 && pack.yaw>-210 && pack.height>200.);
            assert((pack.yaw+180.)*side<0.);
        }
        else assert(pack.yaw>=0);
        for(int frame=1;frame<=228;++frame)
        {
            const auto last=at((frame-1)/60.),view=at(frame/60.);
            assert(std::abs(view.yaw-last.yaw)<12.);
            assert(view.fov>48. && view.fov<=74.);
            assert(view.height>=55. && view.eye.x<-400.);
            if(!arrivals) assert(view.yaw>=0.);
        }
        const auto follow=at(RoadSession::IntroDuration*.5);
        assert(std::abs(follow.yaw)<.001 && std::abs(follow.roll)<.001);
        assert(std::abs(follow.eye.y)<.001 && std::abs(follow.fov-74.)<.001);
    }
    CrashShot shot;
    shot.force=65;
    for(bool tracking:{false,true})
    {
        shot.tracking=tracking;
        for(int i=0;i<=180;++i)
        {
            shot.remaining=CrashShot::Duration*(1.-i/180.);
            shot.incoming={65,0};
            shot.side=1;
            const auto lens=CameraRig::Track(shot,0);
            // A spinning chassis cannot drag the lens in a circle.
            const auto turned=CameraRig::Track(shot,Pi);
            assert((turned.offset-lens.offset).length()<1.e-7);
            assert(turned.roll==lens.roll && turned.height==lens.height);
            assert(lens.offset.length()>400 && lens.fov>=60 && lens.fov<=80);
            if(tracking) assert(lens.offset.x<0);
            shot.side=-1;
            const auto opposite=CameraRig::Track(shot,0);
            assert(opposite.offset.x==lens.offset.x && opposite.offset.y==-lens.offset.y);
            assert(opposite.roll==-lens.roll);
            shot.side=1;
            shot.incoming={0,65};
            const auto north=CameraRig::Track(shot,0);
            assert((north.offset-lens.offset.normal()).length()<1.e-7);
        }
    }
    // Projected glyph height must grow monotonically on approach,
    // including where tunnel clearance caps the physical label size.
    for(bool covered:{false,true}) for(bool finish:{false,true})
    {
        double previous=0;
        for(int m=1050;m>=8;--m)
        {
            const double apparent=CameraRig::LegendSize(m,covered,finish)/m;
            assert(apparent>previous);
            previous=apparent;
        }
    }
    for(int hz:{30,60,120})
    {
        CameraRig::Vibration calm,fast,boost,dirt,small,big,disabled;
        for(int frame=0;frame<hz;++frame)
        {
            const double dt=1./hz;
            calm.Update(dt,true,1.,24,false,false,0.);
            fast.Update(dt,true,1.,80,false,false,0.);
            boost.Update(dt,true,1.,24,true,false,0.);
            dirt.Update(dt,true,1.,24,false,true,0.);
            small.Update(dt,true,1.,24,false,false,.25);
            big.Update(dt,true,1.,24,false,false,.75);
            disabled.Update(dt,true,0.,80,true,true,1.);
            assert(!disabled.pitch && !disabled.yaw && !disabled.roll && !calm.road);
            assert(fast.road>0 && boost.road>0 && dirt.road>0);
            assert(std::abs(big.pitch-3.*small.pitch)<1e-9);
        }
        big.Update(.01,false,1.,80,true,true,1.);
        assert(!big.pitch && !big.yaw && !big.roll);
    }
    RoadSession start;
    start.phase=Phase::Intro;
    start.countdown=RoadSession::IntroDuration;
    assert(start.StartMarkAlpha()==1.);
    start.countdown-=.24;
    assert(std::abs(start.StartMarkAlpha()-.5)<1e-6);
    start.countdown-=.25;
    assert(!start.StartMarkAlpha());
    std::puts("Camera PASS: intro, markers, tracking, perspective and speed, nitro, road and collision shake");
}
