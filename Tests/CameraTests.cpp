#include "../Source/RivWay/CameraRig.h"
#include "../Source/RivWay/RaceMarkers.h"
#include "../Source/RivWay/BoostPlume.h"
#include <cassert>
#include <cstdio>

using namespace RivWay;
int main()
{
    RaceTags layout;
    assert(layout.Place(533.,280.,45.,36.)==280.);
    assert(layout.Place(540.,268.,32.,36.)==241.);
    assert(layout.Place(690.,255.,35.,36.)==255.);
    assert(layout.Lift(600.,254.,214.,30.)<=202.);
    assert(layout.Lift(822.,304.,105.,30.)==304.);
    RaceTags ranked;
    ranked.Reserve(640.,251.,174.,30.);
    ranked.Reserve(682.,215.,105.,24.);
    assert(ranked.Place(640.,263.,28.,28.)==200.);
    assert(ranked.Place(669.,263.,28.,28.)==169.);
    assert(ranked.Place(800.,263.,28.,28.)==263.);
    assert(ranked.Lift(640.,295.,1.,95.)<200.);
    RaceTags crest;
    crest.Place(640.,245.,38.,36.);
    crest.Place(640.,289.,38.,36.);
    assert(crest.Lift(640.,293.,40.,36.)==206.);
    for(int hz:{30,60,120})
    {
        const double dt=1./hz;
        RoadSession run;
        run.event=1;
        run.phase=Phase::Running;
        run.route.Build(StartLine(1),run.Mission().metres,run.Mission().gates);
        RaceMarkers marks;
        for(int gate=1;gate<=run.Mission().gates;++gate)
        {
            run.cleared=gate-1;
            for(int frame=0;frame<hz/4;++frame)
            {
                marks.Update(run,dt,true,false);
                assert(marks.current.number==gate && marks.current.Visible());
                assert(marks.current.last==(gate==run.Mission().gates));
                if(frame==0 && gate>1)
                {
                    assert(marks.departing.number==gate-1 && marks.departing.opacity>.8);
                    assert(marks.current.opacity>0 && marks.current.opacity<.1);
                }
            }
            assert(!marks.departing.Visible() && marks.current.opacity==1.);
        }
        run.phase=Phase::Drive;
        run.route={};
        marks.Update(run,dt,true,false);
        assert(!marks.current.Visible() && marks.departing.Visible() && marks.departing.last);
        marks.Update(run,.17,true,false);
        assert(!marks.departing.Visible());
        BoostPlume exhaust;
        for(int frame=0;frame<hz;++frame)
        {
            exhaust.Update(true,dt);
            for(bool spark:{true,false})
                for(int i=0;i<(spark ? BoostPlume::Sparks : BoostPlume::Parcels);++i)
                {
                    const auto p=exhaust.Gas(frame*dt,5.,95.,.42,i,spark);
                    assert(p.axial>0 && p.axial<150. && std::abs(p.lateral)<48.);
                    assert(p.radius>0 && p.opacity>=0 && p.opacity<=1.);
                }
        }
        assert(exhaust.intensity>.99);
        exhaust.Update(false,.04);
        assert(exhaust.intensity>.3 && exhaust.intensity<.4);
        exhaust.Update(false,.19);
        assert(!exhaust.intensity);
    }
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
    for(double speed:{-9.,4.,8.,32.,75.}) for(double side:{-1.,1.})
    {
        Car car;
        // The same metre/second tap has a much larger angular effect in
        // parking manoeuvres. It must not steer a hands-off chase camera.
        car.SetVelocity({speed,side});
        assert(std::abs(car.slip)>0. && CameraRig::CourseOffset(car)==0.);
        car.SetVelocity({speed,0.});
        const double normal=1./speed;
        car.Scrape({normal,side*std::sqrt(1.-normal*normal)},1./60.);
        assert(car.contact && CameraRig::CourseOffset(car)==0.);
        // Don't reduce the familiar yaw lead on input or during a drift.
        car.speed=35.;
        car.slip=side*.03;
        car.steer=-side*.04;
        assert(std::abs(CameraRig::CourseOffset(car)-car.slip*.79*180./Pi)<1.e-9);
        car.steer=0.;
        car.driftSide=-side*.5;
        assert(std::abs(CameraRig::CourseOffset(car)-car.slip*.79*180./Pi)<1.e-9);
        car.driftSide=0.;
        car.SetVelocity({35.,side*5.});
        assert(side*CameraRig::CourseOffset(car)>6.);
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
    {
        // A fitted barrier is absent from the renderer's visibility trace.
        // Only lift the shot when its sight line approaches a real span.
        using namespace RoadsideContact;
        RoadsideContact::Grid grid;
        const Point car=CityHub;
        const double aim=Surface(car,true)+.64;
        const CameraRig::Shot lens{{650.,0.},5.,-3.,72.};
        auto frame=[&](CameraRig::Shot shot) { return CameraRig::ClearVerge(shot,car,true,aim,grid); };
        auto wall=[&](Point at, bool upper) {
            grid.Add(Solid{car+at,{0.,1.},2.,.27,1.20,upper,PartKind::Wall});
        };
        wall({3.,0.},false); // Lower carriageway.
        wall({-1.,0.},true);
        wall({3.,5.},true); // A finite end leaves a real opening.
        assert(DeckRise(car)>3.1 && frame(lens).height==lens.height);
        wall({3.,0.},true);
        const auto high=frame(lens);
        assert(high.roll==lens.roll && high.fov==lens.fov && high.offset.y==0.);
        assert(high.height>180. && high.offset.x>400.);
        assert(std::abs(std::hypot(high.offset.x,high.height)-std::hypot(lens.offset.x,lens.height))<1.e-6);
        assert(aim+high.height/high.offset.x*2.73>Surface(car+Point{3.,0.},true)+1.20);
        assert(CameraRig::ClearVerge(lens,car,true,aim+4.,grid).height==lens.height);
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
        CameraRig::Vibration calm,brush,boost,small,big,disabled;
        for(int frame=0;frame<hz;++frame)
        {
            const double dt=1./hz;
            calm.Update(dt,true,1.,false,0.);
            brush.Update(dt,true,1.,false,.05);
            boost.Update(dt,true,1.,true,0.);
            small.Update(dt,true,1.,false,.25);
            big.Update(dt,true,1.,false,.75);
            disabled.Update(dt,true,0.,true,1.);
            assert(!disabled.pitch && !disabled.yaw && !disabled.roll && !calm.road);
            assert(!brush.pitch && !brush.yaw && !brush.roll);
            assert(boost.road>0 && !calm.pitch && !calm.yaw && !calm.roll);
            assert(std::abs(big.pitch-3.*small.pitch)<1e-9);
        }
        big.Update(.01,false,1.,true,1.);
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
    std::puts("Camera PASS: intro, markers, tracking, perspective, shake only on boost and collision");
}
