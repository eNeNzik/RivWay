#include "../Source/RivWay/CanopyShade.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace RivWay::Canopy;
    constexpr int centre=Size/2;
    std::vector<std::uint8_t> a(Size*Size),b(Size*Size);
    Window home(0.,0.);
    Field plot;
    assert(plot.Draw(home,a.data())==0);
    assert(std::all_of(a.begin(),a.end(),[](auto k){return !k;}));
    plot.Plant(.5f*Pitch,.5f*Pitch,5.f);
    assert(plot.Draw(home,a.data())==1);
    const int root=centre*(Size+1);
    assert(a[root]>188 && a[root]<235);
    for(int j=1;j<=11;++j)
    {
        assert(a[root-j]==a[root+j] && a[root+j]==a[root+j*Size]);
        assert(a[root+j]<=a[root+j-1]);
    }
    assert(a[root+11]==0);
    plot.Plant(.5f*Pitch,.5f*Pitch,5.f);
    assert(plot.Draw(home,b.data())==2 && b[root]>a[root] && b[root]<255);
    for(int i=-30;i<=30;++i)
    for(int j=-30;j<=30;++j)
        plot.Plant(i*10.319f+.191f,j*7.137f,float(4+((i*j)%3)));
    const int live=plot.Draw(home,a.data());
    assert(live>100 && live<plot.count);
    int overlaps=0;
    for(auto next:{Window(-36.,0.),Window(0.,36.),Window(36.,-36.),Window(-72.,-36.)})
    {
        plot.Draw(next,b.data());
        const int dx=next.x-home.x,dy=next.y-home.y;
        for(int y=0;y<Size;++y)
        for(int x=0;x<Size;++x)
        {
            if(x+dx<0 || y+dy<0 || x+dx>=Size || y+dy>=Size) continue;
            assert(a[(y+dy)*Size+x+dx]==b[y*Size+x]);
            ++overlaps;
        }
    }
    std::printf("Canopy PASS | %d trees, %d identical overlap texels\n",plot.count,overlaps);
}
