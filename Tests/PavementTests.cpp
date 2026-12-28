#include "../Source/RivWay/Pavement.h"
#include <cassert>
#include <cstdio>

using namespace RivWay;
using Pavement::Vertex;

int main()
{
    const auto& triangles=Pavement::Mesh();
    int probes=0,holes=0,under=0,over=0,tilted=0,unseated=0,wrongDeck=0;
    double gap=0,grade=0,maxTravel=0,tolerance=0;
    int count[5]{};
    for(const auto& s:Roads())
    {
        auto check=[&](Vertex a,Vertex b,Vertex c) {
            if(std::abs((b.p-a.p).normal().dot(c.p-a.p))<1.e-8) return;
            const auto point=a.p*.36+b.p*.31+c.p*.33;
            const double z=a.z*.36+b.z*.31+c.z*.33;
            const auto hit=triangles.Find(point,s.main());
            ++probes;
            if(!hit) { ++holes; return; }
            ++count[int(hit.surface->kind)];
            const double dz=hit.height-z;
            if(dz<-.0001) ++under;
            if(dz>.05)
            {
                if(++over<6) std::printf("overlap %.2f m at (%.1f,%.1f) route %d kind %d\n",dz,point.x,point.y,s.route,int(hit.surface->kind));
            }
            gap=std::max(gap,dz);
        };
        Pavement::Deck(s,check);
        if(const auto* bay=ServiceAt(s)) Pavement::Apron(s,bay->side,check);
        Pavement::Entrance(s,check);
        for(int side:{-1,1}) Pavement::Shoulder(s,side,check);
        for(double t:{.05,.37,.78,.94})
        {
            const auto middle=s.a+(s.b-s.a)*t;
            const auto p=middle+s.dir.normal()*2.5;
            const auto hit=triangles.Find(p,s.main());
            if(!hit) { ++holes; continue; }
            const auto slope=Pavement::Grade(p,s.main());
            grade=std::max(grade,slope.length());
            if(slope.length()>.10) ++tilted;
            const double normal=1./std::sqrt(1.+slope.dot(slope));
            const auto up=slope*(-normal);
            for(int i:{-1,1})
            for(int j:{-1,1})
            {
                const auto axle=s.dir*(1.47*i)+s.dir.normal()*(.84*j);
                const auto tire=p+axle;
                const double plane=hit.height+slope.dot(axle);
                const double lift=Pavement::Travel(tire,plane,up,normal,s.main());
                maxTravel=std::max(maxTravel,std::abs(lift));
                const double resulting=plane+normal*lift;
                const double below=Pavement::Height(tire+up*lift,s.main());
                const double delta=std::abs(resulting-below);
                tolerance=std::max(tolerance,delta);
                if(delta>.003 && ++unseated<5) std::printf("residual %.4f at (%.1f,%.1f) route %d travel %.4f\n",delta,tire.x,tire.y,s.route,lift);
            }
            if(DeckRise(p)>4. && hit.surface->upper!=s.main()) ++wrongDeck;
        }
    }
    for(const auto& j:Intersection::Layout().links)
        Pavement::Corner(j,[&](Vertex a,Vertex b,Vertex c) {
            const auto p=(a.p+b.p+c.p)*(1./3);
            const auto hit=triangles.Find(p,j.main);
            ++probes;
            if(!hit) ++holes;
            else
            {
                ++count[int(hit.surface->kind)];
                if(hit.height+1.e-5<(a.z+b.z+c.z)/3) ++under;
            }
        });
    std::printf("Deck faces %zu probes %d holes %d below %d high %d wrong deck %d grade %.4f diff %.4f\n",
        triangles.faces.size(),probes,holes,under,over,wrongDeck,grade,gap);
    std::printf("Asphalt %d service %d corners %d shoulder %d garage %d slopes %d worst tyre %.4f m bad %d travel %.4f\n",
        count[0],count[1],count[2],count[3],count[4],tilted,tolerance,unseated,maxTravel);
    if(holes || under || over || wrongDeck || unseated || !tilted || !count[1] || !count[3] || !count[4]) return 1;
    std::puts("Pavement PASS");
    return 0;
}
