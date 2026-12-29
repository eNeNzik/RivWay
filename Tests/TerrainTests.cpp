#include "../Source/RivWay/IslandPlants.h"
#include "../Source/RivWay/Harbour.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;

namespace
{
void CheckProfiles()
{
    using namespace Relief;
    // Exercise every arrangement of fine and coarse neighbours. Test the
    // barycentre of every fan triangle independently from point lookup.
    for(int level=0;level<=2;++level) for(int split=0;split<16;++split)
    {
        const Pattern layout{level,split};
        int area=0;
        int edge[25][25]{};
        layout.Each([&](Face f){
            const auto a=Offset(f.a),b=Offset(f.b),c=Offset(f.c);
            const double twice=(b-a).dot((c-a).normal());
            assert(twice>0 && twice<=16.);
            area+=int(twice);
            const Face found=layout.Locate((a+b+c)*(1./3));
            assert(found.a==f.a && found.b==f.b && found.c==f.c);
            ++edge[f.a][f.b]; ++edge[f.b][f.c]; ++edge[f.c][f.a];
        });
        assert(area==32);
        for(int i=0;i<25;++i) for(int j=0;j<25;++j)
        {
            if(!edge[i][j]) continue;
            assert(edge[i][j]==1);
            if(edge[j][i]) continue;
            const auto a=Offset(i),b=Offset(j);
            assert((a.x==b.x && (a.x==0 || a.x==4)) || (a.y==b.y && (a.y==0 || a.y==4)));
        }
    }
    // Every sample on a border is used on both sides, even at the corner
    // between four separate terrain components. No skirts or T-junctions.
    int counts[3]{},edges=0,faces=0,contacts=0,wet=0;
    double roughest=1.,beach=1.;
    int folds=0;
    for(int j=-640;j<256;++j) for(int i=-640;i<640;++i)
    {
        const Cell a(i,j),east(i+1,j),north(i,j+1);
        const auto fine=a.Shape();
        ++counts[fine.level];
        // Include the rolling land and the last coarse cell outside
        // every fan. Those joins are visible across open fields.
        auto divisions=[](Pattern shape,int side) {
            return (1<<shape.level)>>(shape.level && !(shape.split&(1<<side)) ? 1 : 0);
        };
        for(int side=0;side<2;++side)
        {
            const auto& next=side ? north : east;
            const int div=divisions(fine,side ? 1 : 2);
            assert(div==divisions(next.Shape(),side ? 3 : 0));
            for(int k=0;k<=4;k+=4/div)
            {
                const int first=side ? 20+k : 4+5*k,second=side ? k : 5*k;
                assert((a.Position(first)-next.Position(second)).length()<1.e-7);
                assert(std::abs(a.Height(first)-next.Height(second))<1.e-6);
                assert(std::abs(a.Drainage(first)-next.Drainage(second))<1.e-7);
                ++edges;
            }
        }
        fine.Each([&](Face face){
            const auto u=a.Position(face.a),v=a.Position(face.b),w=a.Position(face.c);
            const double h1=a.Height(face.a),h2=a.Height(face.b),h3=a.Height(face.c);
            const auto p=u*.39+v*.29+w*.32;
            const GroundPatch sample=SampleGround(p);
            assert(std::abs(sample.height-(h1*.39+h2*.29+h3*.32))<.00001);
            assert(std::abs((v-u).dot(sample.grade)-(h2-h1))<1.e-6);
            assert(std::abs((w-u).dot(sample.grade)-(h3-h1))<1.e-6);
            assert(sample.height>=SeaLevel-20.01 && std::isfinite(sample.grade.length()));
            // The 4 m and 8 m triangles deliberately cross the waterline.
            // Measure the change of surface normal across every shared edge,
            // including the transition from a fan to a coarser neighbour.
            if(sample.height>SeaLevel-2.)
            {
                auto probe=[&](Point a,Point b) {
                    const Point mid=(a+b)*.5;
                    const auto outward=(b-a).normal();
                    const auto other=SampleGround(mid+outward*(.003/outward.length())).grade;
                    const auto n=sample.grade;
                    const double cosine=(1.+n.dot(other))/std::sqrt((1.+n.dot(n))*(1.+other.dot(other)));
                    roughest=std::min(roughest,cosine);
                    folds+=cosine<.8660254;
                    ++contacts;
                    if(sample.height<SeaLevel+17.) { ++wet; beach=std::min(beach,cosine); }
                };
                probe(u,v); probe(v,w); probe(w,u);
            }
            ++faces;
        });
    }
    std::printf("Relief PASS: cells %d at 16 m, %d at 8 m, %d at 4 m, %d edge samples, %d faces\n",
                counts[0],counts[1],counts[2],edges,faces);
    std::printf("Transition angles: %d >30 degrees of %d, max %.2f, tidal %d max %.2f\n",
                folds,contacts,std::acos(roughest)*180/Pi,wet,std::acos(beach)*180/Pi);
    std::fflush(stdout);
    assert(contacts>12000000 && folds==0 && roughest>.866 && wet>300000 && beach>.9);
    assert(counts[0]>counts[1] && counts[1]>110000 && counts[2]>14000);
}
}

int main()
{
    CheckProfiles();
    // Each of the four sample positions shares the height and gradient of
    // its containing triangle. Cover both diagonals and all tile boundaries.
    int samples=0,rock=0,alpine=0,forest=0,transitions=0;
    int maxTint=0;
    for(int y=-640;y<256;y+=4) for(int x=-640;x<640;x+=4)
    {
        const double h=TerrainSample(x,y);
        assert(std::isfinite(h) && h>=SeaLevel-240 && h<2815);
        const Point p{x*Grid,y*Grid};
        assert(std::abs(h-Ground(p))<.000001);
        for(double fx:{.17,.83}) for(double fy:{.24,.76})
        {
            const Point test=p+Point{fx,fy}*Grid;
            const auto face=SampleGround(test);
            const Relief::Cell cell(x,y);
            const auto selected=cell.Shape().Locate(Point{fx,fy}*4.);
            const int k=selected.a;
            assert(std::abs(face.height-cell.Height(k)-face.grade.dot(test-cell.Position(k)))<1.e-6);
            assert(std::isfinite(face.grade.dot(face.grade)));
            if(face.height>SeaLevel)
            {
                const double tilt=face.grade.length();
                const unsigned color=TerrainColor(test,face.height,tilt/std::hypot(1.,tilt));
                assert(color>0 && color<0x1000000u);
                // No discontinuous palette steps at a metre boundary,
                // the turn of a field, or throughout the snow line.
                const auto nearby=TerrainColor(test+Point{.13,.092},face.height+.09,
                                               tilt/std::hypot(1.,tilt)+.0018);
                for(const int shift:{0,8,16})
                {
                    const auto delta=std::abs(int((color>>shift)&255)-int((nearby>>shift)&255));
                    maxTint=std::max(maxTint,delta);
                }
                ++transitions;
                rock+=tilt>1.13;
                alpine+=face.height>985.;
                forest+=tilt<.47;
            }
            ++samples;
        }
    }
    std::printf("Soil blends: %d probes, largest channel step %d/255\n",transitions,maxTint);
    std::fflush(stdout);
    assert(transitions>115000 && maxTint<6);
    assert(rock>1000 && alpine>1000 && forest>10000);
    int channels=0;
    for(int j=-600;j<220;++j) for(int i=-540;i<546;++i)
    {
        const double v=Runoff(i,j);
        assert(v>=0. && v<=1.);
        if(v<=.31) continue;
        const auto p=Point{i*Grid,j*Grid};
        const auto road=Nearest(p);
        assert(road.distance>road.halfWidth+15 && Ground(p)>SeaLevel+5);
        ++channels;
    }
    assert(channels>18000);
    std::printf("Watercourses PASS: %d points outside the driving corridor\n",channels);
    int ledges=0,fragments=0,exposed=0,canyon=0;
    for(unsigned seed:{392u,36720u,15112u})
    {
        auto check=[&](const Placement& p) {
            if(p.model==Prefab::Granite || p.model==Prefab::RedRock)
            {
                assert(p.height<Ground(p.position) && p.grade.length()<.73);
                ++fragments;
                return;
            }
            assert((p.model>=Prefab::SlateCut && p.model<=Prefab::BasaltCut) ||
                   (p.model>=Prefab::Schist && p.model<=Prefab::LavaRock));
            const Point tangent{std::cos(p.heading),std::sin(p.heading)};
            for(int x=-7;x<=7;++x)
            {
                const auto front=p.position+tangent*(x*p.sx*Botany::ShelfWidth(p.model));
                const auto back=front+tangent.normal()*(10.67*p.sy);
                assert(p.height-1.15*p.sz<=std::min(Ground(front),Ground(back)));
                assert(p.height<Ground((front+back)*.5)+.65*p.sz);
            }
            const double height=p.height+8.2*p.sz-Ground(p.position+tangent.normal()*(p.sy*2.5));
            assert(height>2.319);
            if(height>8.) ++exposed;
            if((p.model==Prefab::SandCut || (p.model>=Prefab::Mesa && p.model<=Prefab::Banded)) &&
               height>12.) ++canyon;
            ++ledges;
        };
        Botany::Outcrops(seed,check);
    }
    assert(ledges>1700 && fragments>1180);
    assert(exposed>ledges/3 && canyon>1024);
    std::printf("Cliff bands PASS: %d faces above 8 m, %d tall sandstone outcrops\n",exposed,canyon);
    std::printf("Outcrop support PASS: %d shelves, %d fragments across three seeds\n",ledges,fragments);
    // Probe the emergency shoulder and any roads crossing the back of
    // the high riverbank. These rocks are grounded in the outer fill,
    // which can be well above the underlying riverbed.
    int courses=0,clearanceChecks=0,cuts=0;
    for(const auto& road:Roads())
    {
        const auto mid=(road.a+road.b)*.5;
        if(!OuterSlope::Drawn(road) || !NearChannel(mid) || RiverDistance(mid)>=177.) continue;
        for(int side:{-1,1})
        {
            const OuterSlope fill(road,side);
            const int before=courses;
            auto inspect=[&](const Placement& p) {
                const Point axis{std::cos(p.heading),std::sin(p.heading)};
                const Point n=axis.normal();
                const auto anchor=p.position+n*(5.5*p.sy);
                assert(Botany::FillBed(fill,anchor)>=p.height+1.59*p.sz);
                const double top=p.height+12.15*p.sz;
                const double span=p.sx*(p.model>=Prefab::Schist ? 10.42 : 8.26);
                for(int u=-5;u<=5;++u) for(int v=0;v<=7;++v)
                {
                    const Point sample=p.position+axis*(span*u/5.)+n*(12.4*p.sy*v/7.);
                    const auto lane=Nearest(sample);
                    if(lane.distance>lane.halfWidth+.8) continue;
                    assert(top<Surface(sample,lane.segment->main())-.52);
                    ++clearanceChecks;
                }
                ++courses;
            };
            for(unsigned seed:{392u,36720u,15112u}) Shore::RiverCut(road,side,seed+927u,inspect);
            if(courses!=before) ++cuts;
        }
    }
    // Flooded sections under the two viaducts no longer have rock fill.
    // Check stratification per remaining rock face across all three seeds.
    assert(cuts>=35 && courses>cuts*6 && clearanceChecks>courses*6);
    std::printf("River cut PASS: %d grounded ledges, %d road clearances\n",courses,clearanceChecks);
    int shore=0;
    for(int i=0;i<360;++i)
    {
        const double angle=i*Pi/180;
        const Point d{std::cos(angle),std::sin(angle)/LakeAspect};
        Point contact;
        if(Shore::Edge(Shore::Water::Reservoir,Lake+d*(LakeRadius-136),Lake+d*(LakeRadius+124),contact))
        {
            assert(std::abs(Ground(contact)-LakeLevel)<.49);
            assert(LakeDistance(contact)<LakeRadius+110);
            ++shore;
        }
    }
    assert(shore>=330);
    int highCoast=0,shallowCoast=0,cliffs=0,fingers=0;
    for(const auto& s:Roads())
    {
        if(s.route) break;
        const auto p=(s.a+s.b)*.5;
        const Point offshore=s.dir.normal();
        for(int j=1;j<=16;++j)
        {
            Point wet=p+offshore*(28.*j);
            if(Ground(wet)>SeaLevel) continue;
            if(j<4) ++cliffs;
            if(j>8) ++fingers;
            if(Ground(wet-offshore*14.)>SeaLevel+8) ++highCoast;
            else ++shallowCoast;
            break;
        }
    }
    std::printf("Coast varied: %d high %d shallows %d short %d capes\n",
                highCoast,shallowCoast,cliffs,fingers);
    assert(highCoast>50 && shallowCoast>300 && cliffs>80 && fingers>81);
    const auto& port=Harbour::FleetAtAnchor();
    std::array<int,int(Prefab::Count)> marine{};
    for(const auto& item:port.models)
    {
        const auto p=item.position;
        const Point f{std::cos(item.heading),std::sin(item.heading)};
        const double level=item.base;
        const auto road=Nearest(p);
        assert(road.distance>road.halfWidth+6);
        assert(std::isfinite(p.x+p.y+item.heading+level));
        ++marine[int(item.model)];
        if(item.model==Prefab::FishingPier)
        {
            assert(std::abs(Ground(p)-level)<.32);
            assert(Ground(p-f*3.85)>level && Ground(p+f*18.)<level);
        }
        else if(item.model==Prefab::NetShed)
            assert((p-item.anchor-f*15.88).length()<.0001 && std::abs(item.height-level-1.371)<.001);
        else if(Harbour::Floats(item.model))
            assert(level-Ground(p)>.53);
        else
            assert(Ground(p)<level);
    }
    for(int m=int(Prefab::SeaStack);m<=int(Prefab::Freighter);++m)
        std::printf("%s %d ",Prefabs[m].name,marine[m]);
    std::printf("\n");
    std::fflush(stdout);
    for(int m=int(Prefab::SeaStack);m<=int(Prefab::Freighter);++m) assert(marine[m]>0);
    assert(port.piers.size()==size_t(marine[int(Prefab::FishingPier)]));
    assert(marine[int(Prefab::FishingPier)]==marine[int(Prefab::Skiff)]);
    assert(marine[int(Prefab::SeaArch)]>=3 && marine[int(Prefab::NetShed)]>=4);
    for(const auto& a:port.reservations) for(const auto& b:port.reservations)
        if(&a!=&b) assert((a.p-b.p).length()>=a.r+b.r);
    std::printf("Marine PASS: %zu anchored items in %zu clear berths\n",port.models.size(),port.reservations.size());
    for(const auto bend:River)
    {
        const Point mid=MapPosition(bend.x,bend.y);
        Point touch;
        assert(RiverDistance(mid,&touch)<.00001 && (mid-touch).length()<.00001);
        const Point off=mid+Point{23.,61.};
        const double lateral=RiverDistance(off,&touch);
        assert(std::abs(lateral-(off-touch).length())<1.e-6);
        assert(RiverDistance(touch)<.00001);
    }
    int plants=0,coast=0,river=0,lake=0,shoreFeet=0;
    double exposedRoot=-1.,buriedRoot=0.;
    auto record=[&](const Placement& p)
    {
        const auto hit=Nearest(p.position);
        assert(hit.distance>hit.halfWidth+5);
        assert(!WithinSite(p.position,3));
        const double r=p.model>=Prefab::SlateCut && p.model<=Prefab::BasaltCut ?
            13.93*p.sx : p.model>=Prefab::Granite && p.model<=Prefab::MossStone ? 2.6*p.sy : 2.3;
        assert(port.ClearOfPiers(p.position,r));
        assert(p.sx>0 && p.sy>0 && p.sz>0);
        const bool shrub=p.model>=Prefab::BentGrass && p.model<=Prefab::Fireweed;
        if(shrub || p.model==Prefab::Shingle || p.model==Prefab::Driftwood)
        {
            // Probe between the fitting samples, including the interior
            // of the disc. The centre can be below a sloping triangle
            // even when its opposite rim is floating above the next one.
            const double z=Ground(p.position);
            assert(p.height<z && p.height>z-.11);
            const double radius=Botany::RootSpread(p.model)*std::max(p.sx,p.sy);
            for(double reach:{.55,1.}) for(int k=0;k<16;++k)
            {
                const double angle=(k+.5)*Pi/8.;
                const Point offset=Point{std::cos(angle),std::sin(angle)}*(reach*radius);
                const double clearance=p.height+p.grade.dot(offset)-Ground(p.position+offset);
                exposedRoot=std::max(exposedRoot,clearance);
                buriedRoot=std::max(buriedRoot,-clearance);
                ++shoreFeet;
            }
            if(shrub) ++plants;
        }
        if(std::abs(Shore::Level(Shore::Water::Reservoir,p.position)-p.height)<21 &&
             LakeDistance(p.position)<LakeRadius+177) ++lake;
        else if(RiverDistance(p.position)<236) ++river;
        else ++coast;
    };
    Shore::ScatterBanks({},record);
    std::printf("Shore support %d samples, highest %.4fm, deepest %.4fm\n",shoreFeet,exposedRoot,buriedRoot);
    assert(shoreFeet>1100000 && exposedRoot<=0. && buriedRoot<.12);
    assert(plants>200 && lake>450 && river>450 && coast>450);
    std::printf("Terrain PASS: %d triangles sampled, %d lake rays, banks %d + %d + %d, %d plants\n",
                samples,shore,lake,river,coast,plants);
}
