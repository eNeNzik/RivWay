#include "../Source/RivWay/RoadPaint.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;

static void CoastMergePaint()
{
    // Offset in metres used by the road material in Tools/scenery/lanes.py.
    auto stripe=[](const Segment& s,int side,bool end) {
        return s.edge(side,end)-(end ? s.rightJoin : s.leftJoin)*(.711*side);
    };
    const Segment* outgoing=nullptr;
    for(const auto& s:Roads()) if((s.a-SouthCoastMerge).length()<.001) outgoing=&s;
    assert(outgoing);
    int checked=0;
    for(const auto& s:Roads()) if((s.b-SouthCoastMerge).length()<.001)
    {
        const int side=s.main() ? -1 : 1;
        const auto corner=stripe(s,side,true);
        assert((corner-stripe(*outgoing,side,false)).length()<.001);
        const auto next=RoadPaint::Visible(*outgoing,side);
        assert(RoadPaint::Visible(s,side).end==1. && next.start==0. && next.end>0.);
        // A correct paint mask can still be buried beneath the other
        // approach. Sample both sides of the seam on the actual deck.
        for(const auto p:{stripe(s,side,false),stripe(*outgoing,side,true)})
        for(double t:{.02,.06,.1,.2})
        {
            const auto q=corner+(p-corner)*t;
            int decks=0;
            for(const auto& face:Pavement::Mesh().faces)
                if(face.kind==Pavement::Kind::Road && face.Contains(q-face.origin.p)) ++decks;
            assert(decks==1);
        }
        ++checked;
    }
    assert(checked==2);
}

int main()
{
    using namespace RoadPaint;
    CoastMergePaint();
    const auto& roads=Roads();
    const auto& marks=Survey();
    assert(roads.size()==marks.size());
    int compared=0,joins=0,failed=0,apron=0,lots=0,layout[9]{};
    for(size_t n=0;n<marks.size();++n)
    {
        const auto& m=marks[n];
        const auto& s=roads[n];
        ++layout[int(m.detail)];
        if(n>0 && roads[n-1].route==s.route)
        {
            const auto& prev=marks[n-1];
            const double y=prev.At(roads[n-1],1,true).uv.y;
            assert(std::abs(std::remainder(y-m.chain,96.))<1.e-6);
            ++joins;
        }
        for(int side:{-1,1})
        {
            const Ink a=m.At(s,side,false),b=m.At(s,side,true);
            assert(std::isfinite(a.uv.x+b.uv.x+a.local.x+a.local.y+a.widths.x+b.widths.x));
            assert(a.widths.x>=RoadHalf-.001 && a.widths.y>=RoadHalf-.001);
            assert(a.pattern!=Lines::None && std::abs(a.uv.y)<49.);
            if(!s.sharedDeck())
                assert(std::abs(a.uv.x-(side<0 ? -a.widths.x : a.widths.y))<1.e-6);
            const auto l=MarginEdge(s,side,false),r=MarginEdge(s,side,true);
            int cuts=0;
            RoadEdges(s,side,[&](Point,Point){ ++cuts; });
            assert(cuts<=1);
            for(int j=0;j<27;++j)
            {
                const double t=(j+.5)/27;
                const auto p=l+(r-l)*t;
                bool on=false;
                RoadEdges(s,side,[&](Point x,Point y){ on|=(p-x).dot(p-y)<=0.; });
                auto d=a.shoulders*(1.-t)+b.shoulders*t;
                if(m.detail==Detail::ShortLeft) d.x=std::min(d.x,a.local.x*(1.-t)+b.local.x*t);
                if(m.detail==Detail::ShortRight) d.y=std::min(d.y,a.local.y*(1.-t)+b.local.y*t);
                const double margin=side<0 ? d.x : d.y;
                ++compared;
                if(on!=(margin>0.) && std::abs(margin)>.0001)
                {
                    if(failed<5) std::printf("stripe at seg %zu side %d t %.4f gap %.3f, mode %d\n",n,side,t,margin,int(m.detail));
                    ++failed;
                }
            }
        }
        if(const auto* bay=ServiceAt(s))
        {
            assert(m.detail==Detail::Station);
            for(bool end:{false,true})
            {
                const auto diff=m.At(s,bay->side,end).local-Apron(*bay,s.edge(bay->side,end)).local;
                assert(diff.length()<1.e-9);
                ++apron;
            }
        }
        if(const auto* plot=DrivewayAt(s))
        {
            assert(m.detail==Detail::Lot);
            const auto diff=m.At(s,plot->side,false).local-Entrance(*plot,s.edge(plot->side,false)).local;
            assert(diff.length()<1.e-9);
            ++lots;
        }
    }
    std::printf("Paint layout (plain, bay, lot, stop, yield, walk, joint, cuts):");
    for(int count:layout) std::printf(" %d",count);
    std::printf("\n%d shoulder samples (%d mismatches) %d shared UVs across service boundaries\n",compared,failed,apron+lots);
    std::fflush(stdout);
    assert(compared>1000000 && !failed && joins>19000 && apron>1500 && lots>=32);
    assert(layout[3]>0 && layout[4]>0 && layout[5]>0 && layout[6]>600);
    std::printf("Paint PASS: %d segments, %d continuous joins, both travel directions\n",int(roads.size()),joins);
}
