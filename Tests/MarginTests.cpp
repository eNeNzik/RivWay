#include "../Source/RivWay/Scenery.h"
#include <cstdio>
#include <cassert>
using namespace RivWay;
using Kind=Margin::Kind;

static void Sweep(const Segment& s,int side,int hz,bool reverse)
{
    const auto a=MarginEdge(s,side,false),b=MarginEdge(s,side,true);
    const auto mid=(a+b)*.5;
    const auto outward=(b-a).normal()*(side/(b-a).length());
    const auto p=mid-outward*5.87;
    Car car;
    car.mainRoad=s.main();
    car.x=p.x; car.y=p.y;
    car.heading=(outward*(reverse ? -1. : 1.)).heading();
    car.speed=reverse ? -14. : 99.;
    auto spec=Profile{}.Specs().tune;
    spec.top=410.; spec.reverse=66.;
    bool hit=false;
    double atContact=0;
    const auto& rim=EdgeOf(s,side);
    const auto along=Point{std::cos(car.heading),std::sin(car.heading)};
    // A car driven into the slope first touches it at the underside of
    // the nose. The road edge itself can be 24 cm behind this point.
    const auto& hull=Body::Outline({},rim.Natural() ? .32 : RoadsideContact::CrossSection(rim.kind).height);
    const double tip=hull.reach[reverse ? 8 : 0];
    for(int i=0;i<hz;++i)
    {
        car.Update(1./hz,0,0,false,spec);
        const auto q=Point{car.x,car.y};
        const auto center=DrivingRoad(q,car.mainRoad);
        const auto left=(mid-q).dot(outward);
        if(left<tip-(rim.Natural() ? .251 : .006) || left>7. || FarFromRoad(center,Surface(q,car.mainRoad)))
        {
            std::printf("Escape at %.2f %.2f on route %d, step %d/%d, %.3f m from edge\n",
                     mid.x,mid.y,s.route,i,hz,left);
            std::fflush(stdout);
            assert(false);
        }
        if(car.contact)
        {
            hit=true;
            atContact=left;
            assert(left<tip+.359 && std::abs(car.speed)<2.5);
            assert(!RoadsideContact::Find(q,q,along,{},car.mainRoad));
            const Point into=q+outward*.002;
            assert(RoadsideContact::Find(q,into,along,{},car.mainRoad));
            if(rim.Natural())
            {
                const auto touch=q+outward*tip;
                // Use the elevation along the rendered triangle edge. The
                // analytic hill in between its vertices has its own curvature.
                const auto base=.5*(Surface(a,s.main())+Surface(b,s.main()));
                const double grade=Gradient(mid,s.main()).dot(outward);
                const auto rise=BankSurface(s,side,touch).height-base-grade*(tip-left);
                if(rise<.059 || rise>.196)
                {
                    std::printf("Bank surface at %.2f %.2f, %d side %d, %.4f gap %.3f distance %.3f\n",
                        mid.x,mid.y,int(&s-Roads().data()),side,rise,left-tip,tip);
                    std::fflush(stdout);
                }
                assert(rise>.059 && rise<.196);
            }
            break;
        }
    }
    assert(hit);
    // Away from the contact the same axle must be able to reverse out.
    for(int i=0;i<.35*hz;++i) car.Update(1./hz,reverse ? 1 : -1,0,false,spec);
    const double freed=(mid-Point{car.x,car.y}).dot(outward)-atContact;
    if(freed<=.17)
    {
        std::printf("Reverse at %.2f %.2f kind %d hz %d back %d speed %.3f gap %.3f moved %.4f\n",
                    mid.x,mid.y,int(rim.kind),hz,reverse,car.speed,atContact,freed);
        std::fflush(stdout);
    }
    assert(freed>.17 && !car.contact);
}
static void OpenLand()
{
    // The road catalogue and the mesh catalogue both expose the same
    // stop sockets. A frontage survey must not shift a working garage.
    size_t which=0;
    for(bool patrol:{false,true}) for(const auto& stop:Roadside(patrol))
    {
        if(patrol && stop.bay) continue;
        const auto p=SiteSocket(stop,patrol);
        const auto& q=SiteSockets().at(which++);
        assert(p.model==q.model && (p.position-q.position).length()<1.e-6);
        assert((p.grade-q.grade).length()<1.e-6 && std::abs(p.height-q.height)<1.e-6);
        assert(std::abs(p.heading-q.heading)<1.e-6);
    }
    assert(which==SiteSockets().size());
    double sand=0.,fields=0.,bends=0.,error=0.;
    int curves=0;
    for(const auto& s:Roads()) for(int side:{-1,1})
    {
        const auto& edge=EdgeOf(s,side);
        if(edge.Run(.5)>6.)
        {
            assert(edge.Natural() || edge.kind==Kind::Timber);
            const auto a=MarginEdge(s,side,false),b=MarginEdge(s,side,true);
            const Ecology::Climate ground((a+b)*.5);
            (ground.arid>.52 ? sand : fields)+=s.length;
            for(double t:{.1,.5,.9})
            {
                const auto p=a+(b-a)*t;
                assert(!TownPlan::Settlements().Occupied(p,.2) && !WithinSite(p,.2));
                assert(Ground(p)<Surface(p,s.main())-.4);
                assert(DrivingRoad(p,s.main()).distance<RecoveryDistance-2.5);
            }
        }
        if(!CurvingBeam(int(&s-Roads().data()),side)) continue;
        Point prior{},direction{};
        int pieces=0;
        BarrierEdges(s,side,[&](Point a,Point b) {
            const double length=(b-a).length();
            assert(length>.51);
            const Point along=(b-a)*(1./length);
            if(pieces)
            {
                assert((a-prior).length()<1.e-6);
                assert(along.dot(direction)>.989);
            }
            prior=b;
            direction=along;
            RailEnds(s,side,a,b,[](Point,Point) { assert(false); });
            Point n;
            const auto p=(a+b)*.5;
            error=std::max(error,std::abs(Clearance(DrivingRoad(p,s.main()),p,n)));
            ++pieces;
        });
        if(pieces>1)
        {
            ++curves;
            if(edge.Run(.5)>1.5 && Margin::Curvature(s,side)>.0023) bends+=s.length;
        }
    }
    std::printf("Open ground: %.1f km sand, %.1f km fields, %.1f km widened bends, %d curves, %.4f m max offset\n",
                sand*.001,fields*.001,bends*.001,curves,error);
    std::fflush(stdout);
    assert(sand>16000. && fields>13000. && bends>6000. && curves>750 && error<.25);
}

int main()
{
    OpenLand();
    const auto& roads=Roads();
    std::array<double,int(Kind::Count)> metres{};
    std::array<int,int(Prefab::Count)> models{};
    double total=0,terrain=0,widest=0,fastest=0;
    int runs=0,trials=0,samples=0,thin=0,soilSamples=0,outerSamples=0;
    for(size_t i=0;i<roads.size();++i)
    {
        const auto& s=roads[i];
        for(int side:{-1,1})
        {
            const auto& rim=EdgeOf(s,side);
            const auto p=(s.a+s.b)*.5;
            const double width=rim.Run(.5);
            metres[int(rim.kind)]+=s.length;
            total+=s.length;
            if(rim.Natural())
            {
                terrain+=s.length;
                thin+=rim.Rise(.5)<.25;
                // Compare interior points of each rendered triangle and
                // each bumper contact to the independent sampling path.
                const BankStrip strip(s,side);
                strip.Each([&](int,const BankStrip::Section& ll,const BankStrip::Section& rr) {
                    for(int row=0;row<BankStrip::Steps;++row) for(bool outside:{false,true})
                    {
                        const auto a=ll.row[row],b=rr.row[row+1],c=outside ? ll.row[row+1] : rr.row[row];
                        const auto mid=a.p*.35+b.p*.44+c.p*.21;
                        const auto bed=BankSurface(s,side,mid);
                        const auto z=.35*a.z+.44*b.z+.21*c.z;
                        assert(std::abs(bed.height-z)<1.e-7);
                        assert(std::abs((c.p-a.p).dot(bed.grade)-(c.z-a.z))<1.e-7);
                        ++soilSamples;
                    }
                    for(const auto* edge:{&ll,&rr})
                    {
                        double along=0.,prior=-.019;
                        bool found=false;
                        for(int k=0;k<BankStrip::Steps;++k)
                        {
                            const auto& lo=edge->row[k];
                            const auto& hi=edge->row[k+1];
                            const double span=(hi.p-lo.p).length();
                            const double grade=(hi.rise-lo.rise)/span;
                            const double turn=std::abs(std::atan(grade)-std::atan(prior));
                            if(k==0) assert(turn<.31);
                            if(lo.rise<RoadsideContact::Lip && hi.rise>=RoadsideContact::Lip)
                            {
                                const double t=(RoadsideContact::Lip-lo.rise)/(hi.rise-lo.rise);
                                const double depth=along+span*t;
                                assert(!found && depth>.04 && depth<.245);
                                found=true;
                            }
                            prior=grade;
                            along+=span;
                        }
                        assert(found);
                    }
                });
            }
            if(OuterSlope::Drawn(s))
            {
                const OuterSlope slope(s,side);
                for(const auto* edge:{&slope.left,&slope.right})
                {
                    const auto touch=edge->v[0],toe=edge->v[OuterSlope::Rows-1];
                    assert(toe.z<Ground(toe.p)-3.7);
                    assert(std::abs(BankSurface(s,side,touch.p).height-touch.z)<.00001);
                }
                for(int row=0;row<OuterSlope::Rows-1;++row) for(bool outside:{false,true})
                {
                    Point xy;
                    const auto bed=slope.Sample(outside ? .28 : .63,row+(outside ? .63 : .28),xy);
                    const auto a=slope.left.v[row],b=slope.right.v[row+1];
                    const auto c=outside ? slope.left.v[row+1] : slope.right.v[row];
                    assert((xy-(a.p*.37+b.p*.28+c.p*.35)).length()<.00001);
                    assert(std::abs(bed.height-(a.z*.37+b.z*.28+c.z*.35))<.0001);
                    assert(std::abs((b.p-a.p).dot(bed.grade)-(b.z-a.z))<.0001);
                    ++outerSamples;
                }
            }
            if(s.bridge()) assert(rim.kind==Kind::Parapet && !rim.Loose());
            if(s.tunnel()) assert(rim.kind==Kind::Bore && !rim.Loose());
            if(DrivewayAt(s) || ServiceAt(s)) assert(!rim.Loose());
            widest=std::max({widest,rim.start,rim.end});
            fastest=std::max(fastest,std::abs(rim.end-rim.start)/s.length);
            if(i>0 && roads[i-1].route==s.route)
            {
                const auto& prev=EdgeOf(roads[i-1],side);
                assert(std::abs(prev.end-rim.start)<1.e-6 && std::abs(prev.riseB-rim.riseA)<1.e-6);
                if(prev.kind!=rim.kind) ++runs;
            }
            if(rim.Loose())
            {
                const Point a=MarginEdge(s,side,false),b=MarginEdge(s,side,true);
                for(double t:{.087,.25,.5,.75,.913})
                {
                    const auto q=a+(b-a)*t;
                    const auto hit=DrivingRoad(q,s.main());
                    Point n;
                    const double gap=Clearance(hit,q,n);
                    if(std::abs(gap)>.25)
                    {
                        std::printf("Mismatch %.2f %.2f route %d at %.2f t=%.3f\n",q.x,q.y,s.route,gap,t);
                        std::fflush(stdout);
                        assert(false);
                    }
                    assert(n.dot(s.dir.normal())*side>.72);
                    ++samples;
                }
            }
            if(std::abs(s.leftJoin.dot(s.dir))>.019 || std::abs(s.rightJoin.dot(s.dir))>.019 ||
               s.carriageway() || s.kind==RoadKind::Ramp || ServiceAt(s) || DrivewayAt(s) ||
               s.length<8. || Nearest(p,s.route).distance<49.) continue;
            if(i%14==0)
            {
                for(int hz:{30,60,120}) { Sweep(s,side,hz,false); ++trials; }
                Sweep(s,side,60,true); ++trials;
            }
            if(width>2.37 && std::abs(rim.start-rim.end)<.09 && i%17==0)
            {
                Car loose,paved;
                const auto lane=Street::Facing(s,side);
                lane.Place(loose,(s.startWidth+s.endWidth)*.5+.733);
                lane.Place(paved,3.5);
                loose.speed=paved.speed=39.;
                auto spec=Profile{}.Specs().tune;
                loose.Update(.068,0,0,false,spec);
                paved.Update(.068,0,0,false,spec);
                assert(!loose.contact && !paved.contact && loose.speed+.35<paved.speed);
            }
        }
    }
    auto count=[&](const Placement& p)
    {
        assert(p.sx>0 && p.sy>0 && p.sz>0);
        if(p.model==Prefab::RailPost || p.model==Prefab::RailTie || p.model==Prefab::RailCap ||
           p.model==Prefab::MedianCap)
            assert(p.sx==1. && p.sy==1. && p.sz==1.);
        if(p.model==Prefab::SeaWall || p.model==Prefab::Parapet)
            assert(p.sx*10.>=FullPanelSpan-.001);
        ++models[int(p.model)];
    };
    VergeKit::Build(count);
    for(int m=int(Prefab::WBeam);m<=int(Prefab::LavaRock);++m) assert(models[m]>0);
    assert(models[int(Prefab::Median)]==10*StationCount);
    assert(models[int(Prefab::MedianCap)]==9*StationCount);
    assert(models[int(Prefab::RailPost)]>30000 && models[int(Prefab::RailTie)]>8000);
    std::printf("Guardrail: %d standard posts, %d splice and reflector units, %d full-size bay caps\n",
                models[int(Prefab::RailPost)],models[int(Prefab::RailTie)],models[int(Prefab::MedianCap)]);
    for(const auto v:metres) assert(v>2000.);
    assert(thin==0);
    assert(fastest<.120001 && widest<=RecoveryDistance-RoadHalf-3.5 && widest>14.);
    assert(terrain>.25*total && terrain<.61*total && metres[int(Kind::Steel)]<total*.44);
    assert(trials>5600 && samples>31000 && runs>1000);
    std::printf("Margins: %.1f km on both sides, %.1f%% natural, %.1f%% steel, %.2f m max, %d thin\n",
        total*.001,100.*terrain/total,100.*metres[int(Kind::Steel)]/total,widest,thin);
    assert(soilSamples>50000 && outerSamples>100000);
    std::printf("Fill: %d planted slope samples on both sides of the roads\n",outerSamples);
    std::printf("Margins PASS: %d contact samples, %d bank surfaces and %d driving trials\n",
                samples,soilSamples,trials);
}
