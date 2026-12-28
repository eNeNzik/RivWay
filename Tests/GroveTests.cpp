// A coverage survey counts trunks, so a hill full of gravel cannot stand
// in for a missing forest. Report both broad slopes and the first rows
// visible from the driver's seat.
#include "../Source/RivWay/Wildland.h"
#include "../Source/RivWay/Ridge.h"
#include "../Source/RivWay/FirStand.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <unordered_map>
#include <vector>

using namespace RivWay;

namespace
{
struct Forest
{
    static constexpr int Pitch=32;
    static int Cell(double x) { return int(std::floor(x/Pitch)); }
    std::unordered_map<int,std::vector<Point>> roots;
    int total=0,hardwood=0;
    static bool Belt(Point p)
    {
        return FirStand::Belt(p);
    }
    void Put(const Placement& v)
    {
        using enum Prefab;
        if(v.model<Fir || v.model>Palm) return;
        const auto p=v.position;
        if(!Belt(p)) return;
        if(v.model>Cypress) { ++hardwood; return; }
        if(v.sz*Botany::Radius(v.model).height<3.6) return;
        const auto crown=Botany::Radius(v.model).leaves*v.sx;
        const auto road=Nearest(p);
        if(!road.segment->tunnel())
            assert(road.distance>road.halfWidth+MarginAt(road,p)+crown+.367);
        roots[Cell(p.y)*2048+Cell(p.x)].push_back(p);
        ++total;
    }
    int Count(Point p) const
    {
        const int x=Cell(p.x),y=Cell(p.y);
        int sum=0;
        for(int i=-1;i<=1;++i) for(int j=-1;j<=1;++j)
        {
            const auto bin=roots.find((y+i)*2048+x+j);
            if(bin!=roots.end()) for(auto q:bin->second) sum+=(q-p).dot(q-p)<900.;
        }
        return sum;
    }
};

struct Region
{
    int samples=0,nearby=0,bare=0,thin=0;
    std::array<int,201> distribution{};
    void Add(int n)
    {
        ++samples;
        nearby+=n;
        bare+=n==0;
        thin+=n<=3;
        ++distribution[std::min(n,200)];
    }
    int Percentile(int percent) const
    {
        int n=0;
        for(int i=0;i<=200;++i)
        {
            n+=distribution[i];
            if(n*100>=percent*samples) return i;
        }
        return 200;
    }
    void Report(const char* name) const
    {
        assert(samples>200);
        std::printf("%-15s %d samples, mean %.2f within 30 m, p10/50/90 %d/%d/%d, bare %.3f%%, thin %.2f%%\n",
            name,samples,double(nearby)/samples,Percentile(10),Percentile(50),Percentile(90),
            100.*bare/samples,100.*thin/samples);
        std::fflush(stdout);
    }
};
}

int main(int argc,char** argv)
{
    const auto seed=argc>1 ? unsigned(std::atoi(argv[1])) : 392u;
    const LayoutSettings settings{seed,1.};
    Forest forest;
    auto record=[&](const auto& v){forest.Put(v);};
    PlantIsland(settings,record);
    const int base=forest.total;
    Wildland::Plant(settings,record);
    Ridge::Mantles([&](const Understory::Plot& p,int,bool portal){
        Ridge::Grow(p,portal,settings,record);
    });
    std::printf("Forest %u ordinary %d, full %d trees, broadleaf %d\n",seed,base,forest.total,forest.hardwood);
    assert(forest.hardwood==0);
    Region all,alpine,lowland,steep,roadside,water;
    Understory::Hills([&](const Understory::Plot& plot) {
        const auto mid=plot.Root(.5,.5);
        const auto p=mid.p;
        if(mid.z>1005. || !Forest::Belt(p) || !Wildland::Patch::Dry(p,mid.z,2.5)) return;
        const double grade=SampleGround(p).grade.length();
        if(grade>1.06 || !Wildland::Patch::Space(p,4.85) || Wayside::Layout().high.Blocked(p,4.85)) return;
        const auto n=forest.Count(p);
        const auto road=Nearest(p);
        all.Add(n);
        (Ecology::Climate(p).peaks>.49 ? alpine : lowland).Add(n);
        if(grade>.54) steep.Add(n);
        if(road.distance<74.) roadside.Add(n);
        if(LakeDistance(p)<LakeRadius+151. || RiverDistance(p)<144.) water.Add(n);
    });
    all.Report("All uplands");
    alpine.Report("Alpine");
    lowland.Report("West forest");
    steep.Report("Steep");
    roadside.Report("Roadside");
    water.Report("Water");
    assert(forest.total>350000 && base>129000 && forest.total>base*2);
    assert(all.Percentile(10)>=16 && steep.Percentile(10)>=13 && roadside.Percentile(10)>=14);
    assert(all.bare*400<all.samples && water.thin*100<water.samples*3);
    std::puts("Grove PASS");
}
