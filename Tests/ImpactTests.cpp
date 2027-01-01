#include "../Source/RivWay/ImpactSurface.h"
#include "../Source/RivWay/ImpactPlume.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;

int main()
{
    namespace FX=RivWay::ImpactFX;
    constexpr int types=int(FX::Material::None);
    using FX::Material;
    for(int k=0;k<types;++k)
    {
        const auto surface=Material(k);
        const bool metal=surface==Material::Steel || surface==Material::Bodywork;
        const FX::Plume wet(surface,33.,false,.96),dry(surface,33.,false,0.);
        const FX::Plume tap(surface,2.1,false,0.),rub(surface,5.,true,0.);
        assert(dry.Count()>tap.Count() && tap.Count()>0 && dry.Count()>rub.Count());
        assert((dry.sparks>0)==metal && (dry.pulse>0)==metal);
        assert(!dry.drops && wet.drops>0 && wet.dust<dry.dust);
        assert(!tap.glass && !rub.glass && dry.glass==(surface==Material::Bodywork));
        assert(wet.Count()<200 && dry.Count()<200);
        if(metal)
        {
            const FX::Plume slow(surface,.68,true,0.);
            assert(wet.sparks<dry.sparks && !tap.sparks && !slow.sparks && rub.sparks>0);
            assert(!FX::Plume(surface,.39,true,1.).Count());
        }
        if(surface==Material::Sand) assert(!wet.chunks && dry.grains>60);
        if(surface==Material::Timber) assert(dry.chunks>40);
    }
    assert(!FX::Plume(Material::None,28.,false,1.).Count());
    assert(!FX::Plume(Material::Steel,0.,false,0.).Count());
    std::array<int,types> fitted{},verified{};
    int scars=0,rubs=0;
    constexpr double dt=1./60.;
    for(const auto& s:RoadsideContact::World().blocks)
    {
        const auto material=FX::Coating(s);
        const int k=int(material);
        assert(k<types);
        ++fitted[k];
        if(verified[k]>=32 || (!s.Round() && s.length<.13)) continue;
        const auto n=s.axis.normal();
        const auto face=s.middle-n*s.width;
        const auto front=Body::Outline({0,false},s.height).reach[0];
        const auto at=face-n*(front-.13);
        Car car{at.x,at.y,n.heading(),33.};
        car.mainRoad=s.upper;
        const auto step=n*(dt*car.speed);
        const auto first=RoadsideContact::Find(at-step,at,n,{0,false},s.upper);
        if(!first || !first.surface || first.surface!=&s) continue;
        car.Confine(dt,{0,false},step,false);
        if(car.railSpeed<29.) continue;
        const auto hit=FX::Road(car,{0,false},car.railIncoming,car.railSpeed,false);
        if(!hit || hit.material!=material) continue;
        assert(hit.speed>29. && std::abs(hit.normal.length()-1.)<.000001);
        assert((hit.origin-Point{car.x,car.y}).length()<2.94);
        assert(hit.upper==s.upper && hit.height>0.);
        if(hit.rail)
        {
            assert(material==FX::Material::Steel && hit.rail->kind==RoadsideContact::PartKind::Rail);
            FX::RailScar crease,scuff;
            assert(crease.Fit(hit));
            auto grazing=hit;
            grazing.scrape=true;
            grazing.travel=hit.rail->axis*34.;
            assert(scuff.Fit(grazing));
            assert(scuff.depth<crease.depth && crease.depth<.04);
            for(double t:{0.,.3,.5,.8,1.})
            {
                const auto lo=crease.At(0,t,0.);
                const auto hi=crease.At(1,t,0.);
                const auto delta=lo.p-hit.rail->middle;
                assert(std::abs(delta.dot(hit.rail->axis))<=hit.rail->length+.005);
                assert(std::abs(delta.dot(hit.rail->axis.normal())+hit.rail->width)<.046);
                assert(hi.z-lo.z>.18 && hi.z-lo.z<.25);
            }
            if(s.length>4. && !rubs) for(const double pace:{0.,.83,5.,-5.})
            {
                // Use a real rail and the actual silhouette at beam height.
                const auto& outline=Body::Outline({0,false},s.height);
                double half=0.;
                for(auto node:outline.outline) half=std::max(half,std::abs(node.y));
                const auto nose=face-n*(half+.002);
                Car slider{nose.x,nose.y,s.axis.heading(),pace};
                slider.mainRoad=s.upper;
                slider.contact=true;
                RoadSession run;
                FX::Witnesses watch;
                int seen=0;
                for(int stepIndex=0;stepIndex<30;++stepIndex)
                {
                    watch.Observe(run,slider,nullptr,0,dt,[&](const auto& rub)
                    {
                        assert(rub.owner==0 && rub.peer==-1 && rub.scrape && rub.rail);
                        assert(std::abs(rub.speed-.685)<.001);
                        assert(rub.travel.dot(s.axis)*pace>0.);
                        ++seen;
                    });
                    slider.x+=s.axis.x*pace*dt;
                    slider.y+=s.axis.y*pace*dt;
                }
                if(std::abs(pace)<1.) assert(!seen);
                else { assert(seen>=5 && seen<=7); ++rubs; }
            }
            ++scars;
        }
        ++verified[k];
    }
    int staticTypes=0;
    for(int i=0;i<types;++i)
    {
        std::printf("coating %d %d spans, %d impacts\n",i,fitted[i],verified[i]);
        if(fitted[i]>0) { ++staticTypes; assert(verified[i]>0); }
    }
    assert(staticTypes==7);
    assert(scars>0 && rubs==2);
    std::printf("Guardrail contact marks PASS | %d fitted metal faces\n",scars);
    int replaced=0;
    for(const auto& road:Roads()) for(int side:{-1,1})
    {
        if(!Wayside::Layout().Replaced(road,side)) continue;
        RoadsideContact::Borders(road,side,[&](const RoadsideContact::Solid& s)
        {
            using enum RoadsideContact::PartKind;
            if(s.kind==Rail || s.kind==Wall)
            {
                assert(FX::Coating(s)==FX::Material::Masonry);
                ++replaced;
            }
        });
    }
    assert(replaced>0);
    std::printf("RivWay work surfaces PASS | concrete panels=%d\n",replaced);
    // Use real post-contact corrections. Produce a single burst even
    // when both cars lose durability, with no flash on a camera cut.
    auto road=Nearest(MapPosition(1171.,563.));
    const auto pos=road.centre,axis=road.dir;
    int pairs=0;
    for(int i=0;i<CarCount;++i) for(int j=0;j<BodyCount;++j)
    {
        RoadSession session;
        session.profile.selected=i;
        auto& bot=session.bots[0];
        bot.active=true;
        bot.model=j;
        const double length=Body::Outline({i,false},.5).reach[0]+Body::Outline({j,bot.Cop()},.5).reach[0];
        const auto here=pos-axis*(length*.5+.21),there=pos+axis*(length*.5+.21);
        Car a{here.x,here.y,axis.heading(),27.};
        Car& b=bot.body;
        b=Car{there.x,there.y,axis.heading()+Pi,19.};
        a.mainRoad=b.mainRoad=road.main();
        int count=0;
        FX::Witnesses watch;
        auto observe=[&]()
        {
            watch.Observe(session,a,nullptr,0,dt,[&](auto impact)
            {
                assert(impact.material==FX::Material::Bodywork);
                assert(impact.owner==0 && impact.peer==2);
                assert(impact.speed>45. && (impact.origin-pos).length()<1.);
                ++count;
            });
        };
        observe();
        assert(!count);
        a.x+=axis.x*27.*dt; a.y+=axis.y*27.*dt;
        b.x-=axis.x*19.*dt; b.y-=axis.y*19.*dt;
        assert(Contact::PairImpact(a,i,b,j,dt,nullptr,false,bot.Cop()));
        session.hitFlash=.46;
        bot.impact=.55;
        observe();
        assert(count==1);
        for(int repeat=0;repeat<19;++repeat) observe();
        assert(count==1);
        a.x+=900.; b.y+=900.; session.health-=19.;
        observe();
        assert(count==1);
        ++pairs;
    }
    std::printf("RivWay impact observer PASS | fixture materials=%d vehicle pairs=%d\n",staticTypes,pairs);
}
