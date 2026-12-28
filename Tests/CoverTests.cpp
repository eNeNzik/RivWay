#include "../Source/RivWay/PlantFrame.h"
#include "../Source/RivWay/GroundPlans.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;
using namespace RivWay::Understory;

// Recreate the local vertex grid consumed by the instancing material,
// including the signed diagonal after rotating or mirroring. Interpolation
// at interior points must return the same position, height and clipping.
double CheckFrame(const Plot& p,int rotation)
{
    const PlantFrame frame(p,rotation);
    Plot local;
    local.nx=p.nx; local.ny=p.ny;
    for(int j=0;j<=p.ny;++j) for(int i=0;i<=p.nx;++i)
    {
        auto& q=local.v[local.Id(i,j)];
        q=p.v[frame.Index(i,j)];
        q.weight=frame.Weight(i,j);
    }
    double error=0.;
    for(Point uv:{Point{.027,.931},Point{.743,.582},Point{.65,.128},Point{.296,.421}})
    {
        const auto a=local.Root(uv.x,uv.y);
        if(frame.mirror) uv.x=1.-uv.x;
        for(int turn=0;turn<frame.turns;++turn) uv={1.-uv.y,uv.x};
        const auto b=p.Root(uv.x,uv.y);
        error=std::max(error,std::abs(a.z-b.z)+std::abs(a.weight-b.weight)+(a.p-b.p).length());
    }
    return error;
}

void CheckYards()
{
    using Plan=GroundPlans::Ground;
    const auto& map=GroundPlans::Map();
    std::vector<std::array<float,4>> pixels(Plan::Directory);
    const int end=map.Write([&](int i,double x,double y,double z,double w){
        std::array<float,4> value{float(x),float(y),float(z),float(w)};
        if(i<Plan::Directory) pixels[i]=value;
        else { assert(i==int(pixels.size())); pixels.push_back(value); }
    });
    assert(end==int(pixels.size()) && end<Plan::Stride*2048);
    size_t active=0,peak=0;
    for(auto& bin:map.bins)
    {
        if(!bin.empty()) ++active;
        peak=std::max(peak,bin.size());
    }
    int probes=0;
    for(auto& a:map.pads)
    {
        for(int i=-2;i<=2;++i) for(int j=-2;j<=2;++j)
        {
            const Point p=a.p+a.axis*((a.along+a.skirt)*.5*i)+a.axis.normal()*((a.across+a.skirt)*.5*j);
            const int cell=Plan::Cell(p.y)*Plan::Width+Plan::Cell(p.x);
            assert(cell>=0 && cell<Plan::Directory && map.Near(p,0.,0.));
            const auto dir=pixels[cell];
            const int at=int(dir[0]+dir[1]*Plan::Stride);
            bool match=false;
            for(int k=0;k<dir[2];++k)
            {
                const auto pose=pixels.at(at+k*2),size=pixels.at(at+k*2+1);
                const GroundPlans::Pad b{Plan::Origin(cell)+Point{pose[0],pose[1]},
                                         {pose[2],pose[3]},size[0],size[1],size[2],size[3]};
                match|=(a.p-b.p).length()<.0001 && std::abs(b.Distance(p)-a.Distance(p))<.0001;
            }
            assert(match);
            ++probes;
        }
    }
    assert(map.pads.size()>3000 && peak<64 && active<Plan::Directory/10);
    std::printf("Yards %zu footprints, %zu tiles, peak %zu, %d exact cut samples\n",map.pads.size(),active,peak,probes);
}

void CheckClumps()
{
    using namespace Botany;
    int count=0,flowers=0,shrub=0;
    double gap=0.;
    for(const auto& road:Roads()) for(int side:{-1,1})
    {
        if(road.bridge() || road.tunnel() || road.length<1.) continue;
        const BankStrip strip(road,side);
        const auto start=MarginEdge(road,side,false),end=MarginEdge(road,side,true);
        const auto outward=road.dir.normal()*side;
        const auto fill=OuterSlope(road,side);
        auto probe=[&](Point p,Prefab model,auto&& height,double space)
        {
            Placement v{model,p,height(p),.63,{},1.18,1.18,1.};
            if(!Fit(v,height,space)) return;
            ++count;
            flowers+=model==Prefab::Poppy;
            shrub+=model==Prefab::Briar;
            assert(v.sx*CrownSpread(model)<space+.00001);
            for(int k=0;k<32;++k)
            {
                const double angle=Pi*2.*k/32.;
                const auto delta=Point{std::cos(angle),std::sin(angle)}*(RootSpread(model)*v.sx);
                const double base=v.height+delta.dot(v.grade);
                // Even at half-steps between fitted samples, the buried
                // root tips must reach the soil.
                gap=std::max(gap,base-height(p+delta)-.041*v.sz);
            }
        };
        auto bank=[&](Point p){return strip.SurfaceAt(p).height;};
        probe(start*.53+end*.47+outward*.76,Prefab::CreepingGrass,bank,.61);
        probe(start*.26+end*.74+outward*1.91,Prefab::Briar,bank,1.75);
        probe(start*.77+end*.23+outward*1.73,Prefab::Poppy,bank,1.56);
        Point p;
        const auto bed=fill.Sample(.51,3.42,p);
        if(bed.grade.length()<.83)
            probe(p,Prefab::BlueFescue,[&](Point q){return FillBed(fill,q);},8.);
    }
    std::printf("Clumps %d, flowers %d, shrubs %d, worst exposed root %.5f m\n",count,flowers,shrub,gap);
    std::fflush(stdout);
    assert(count>44000 && flowers>11000 && shrub>11000 && gap<.003);
}

int main()
{
    CheckClumps();
    CheckYards();
    int types[int(Type::Count)]{},surfaces=0,plots=0,pegs=0;
    double worst=0.,depth=0.,orientation=0.;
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
        for(int step=0;step<(plot.nx==plot.ny ? 4 : 1);++step)
            orientation=std::max(orientation,CheckFrame(plot,step));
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
    std::printf("Maximum rotated and mirrored placement error %.10f m\n",orientation);
    assert(orientation<1.e-7);
    std::puts("Cover PASS");
}
