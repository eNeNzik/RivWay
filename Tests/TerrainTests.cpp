#include "../Source/RivWay/IslandPlants.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;

int main()
{
    // Each of the four sample positions shares the height and gradient of
    // its containing triangle. Cover both diagonals and all tile boundaries.
    int samples=0,rock=0,alpine=0,forest=0;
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
            assert(std::abs(face.height-h-face.grade.dot(test-p))<1.e-6);
            assert(std::isfinite(face.grade.dot(face.grade)));
            if(face.height>SeaLevel)
            {
                const double tilt=face.grade.length();
                const unsigned color=TerrainColor(test,face.height,tilt/std::hypot(1.,tilt));
                assert(color>0 && color<0x1000000u);
                rock+=tilt>1.13;
                alpine+=face.height>985.;
                forest+=tilt<.47;
            }
            ++samples;
        }
    }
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
    int ledges=0,fragments=0;
    for(unsigned seed:{392u,36720u,15112u})
    {
        auto check=[&](const Placement& p) {
            if(p.model==Prefab::Granite || p.model==Prefab::RedRock)
            {
                assert(p.height<Ground(p.position) && p.grade.length()<.73);
                ++fragments;
                return;
            }
            assert(p.model>=Prefab::SlateCut && p.model<=Prefab::BasaltCut);
            const Point tangent{std::cos(p.heading),std::sin(p.heading)};
            for(int x=-7;x<=7;++x)
            {
                const auto front=p.position+tangent*(x*p.sx);
                const auto back=front+tangent.normal()*(10.67*p.sy);
                assert(p.height-1.15*p.sz<=std::min(Ground(front),Ground(back)));
                assert(p.height<Ground((front+back)*.5)+.65*p.sz);
            }
            ++ledges;
        };
        Botany::Outcrops(seed,check);
    }
    assert(ledges>1700 && fragments>1180);
    std::printf("Outcrop support PASS: %d shelves, %d fragments across three seeds\n",ledges,fragments);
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
    int plants=0,coast=0,river=0,lake=0;
    auto record=[&](const Placement& p)
    {
        const auto hit=Nearest(p.position);
        assert(hit.distance>hit.halfWidth+5);
        assert(!WithinSite(p.position,3));
        assert(p.sx>0 && p.sy>0 && p.sz>0);
        if(p.model>=Prefab::Fir && p.model<=Prefab::Fireweed)
        {
            assert(std::abs(p.height-Ground(p.position))<.03);
            ++plants;
        }
        if(std::abs(Shore::Level(Shore::Water::Reservoir,p.position)-p.height)<21 &&
             LakeDistance(p.position)<LakeRadius+177) ++lake;
        else if(RiverDistance(p.position)<236) ++river;
        else ++coast;
    };
    Shore::ScatterBanks({},record);
    assert(plants>200 && lake>450 && river>450 && coast>450);
    std::printf("Terrain PASS: %d triangles sampled, %d lake rays, banks %d + %d + %d, %d plants\n",
                samples,shore,lake,river,coast,plants);
}
