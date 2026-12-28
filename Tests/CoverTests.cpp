#include "../Source/RivWay/LandCover.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;
using namespace RivWay::Understory;

int main()
{
    int types[int(Type::Count)]{},surfaces=0,plots=0,pegs=0;
    double worst=0.,depth=0.;
    auto inspect=[&](const Plot& plot) {
        assert(plot.Size()>=4 && plot.Size()<=Plot::Capacity);
        assert(plot.nx<16 && plot.ny<16);
        pegs+=plot.Size();
        ++plots; ++types[int(plot.type)];
        bool active=false;
        const auto origin=plot.Root(.5,.5);
        for(int i=0;i<plot.Size();++i)
        {
            const auto& a=plot.v[i];
            assert(std::isfinite(a.p.x+a.p.y+a.z+a.weight) && a.weight!=0.);
            depth=std::max(depth,std::abs(a.z-origin.z));
            active|=std::abs(a.weight)>.036;
        }
        assert(active);
    };
    Hills([&](const Plot& plot) {
        inspect(plot);
        for(int j=0;j<plot.ny;++j)
        for(int i=0;i<plot.nx;++i)
        for(const Point f:{Point{.217,.334},Point{.823,.312},Point{.607,.862},Point{.614,.227}})
        {
            const auto p=plot.Root((i+f.x)/plot.nx,(j+f.y)/plot.ny);
            worst=std::max(worst,std::abs(Ground(p.p)-p.z));
            ++surfaces;
        }
    });
    const int hills=plots;
    Shoulders(inspect);
    std::printf("Cover %d hillside plots, %d verges, %d pegs, maximum drop %.2fm, %d samples worst error %.6fm\n",
                hills,plots-hills,pegs,depth,surfaces,worst);
    for(int i=0;i<int(Type::Count);++i)
        std::printf("%s %d%s",Names[i],types[i],i%4==3 ? "\n" : ", ");
    std::fflush(stdout);
    for(const auto n:types) assert(n>100);
    assert(worst<.0001 && hills>400000 && plots-hills>50000 && pegs<16777216);
    std::puts("Cover PASS");
}
