#pragma once
#include "CoachWear.h"
#include <vector>

namespace RivWay::CoachWear
{
// Local-space spring displacements relative to the permanent dents. One
// grid spans the whole body, so neighbouring panels and LODs sample the
// same displacement even where material and UV boundaries split vertices.
class PanelLattice
{
public:
    static constexpr int X=73,Y=33,Z=25,Layer=X*Y,Count=Layer*Z;
    static constexpr float Spacing=8.f; // cm, origin at (36,16,1)
    static constexpr double Step=1./120.;
    struct Vec
    {
        float x=0,y=0,z=0;
        Vec operator+(Vec b) const { return {x+b.x,y+b.y,z+b.z}; }
        Vec operator*(float gain) const { return {x*gain,y*gain,z*gain}; }
    };
    static constexpr int Index(int x,int y,int z){return z*Layer+y*X+x;}
private:
    struct Node { Vec offset,velocity; };
    std::vector<Node> nodes;
    int left=X,right=0,nearY=Y,farY=0,bottom=Z,top=0;
    double accumulator=0.;
    int ticks=0;

    void Integrate()
    {
        // Semi-implicit Euler. Read one common position field for the
        // six-neighbour shear springs before advancing any positions.
        constexpr float dt=float(Step),coupling=415.f,foundation=1410.f,damping=32.f;
        for(int z=bottom;z<=top;++z) for(int y=nearY;y<=farY;++y)
        {
            auto* n=&nodes[Index(left,y,z)];
            for(int x=left;x<=right;++x,++n)
            {
                const Vec adjacent=n[-1].offset+n[1].offset+n[-X].offset+n[X].offset+
                    n[-Layer].offset+n[Layer].offset;
                n->velocity=n->velocity*(1.f-damping*dt)+adjacent*(coupling*dt)+
                    n->offset*(-(foundation+6.f*coupling)*dt);
            }
        }
        for(int z=bottom;z<=top;++z) for(int y=nearY;y<=farY;++y)
        {
            auto* n=&nodes[Index(left,y,z)];
            for(int x=left;x<=right;++x,++n) n->offset=n->offset+n->velocity*dt;
        }
    }
public:
    bool Active() const { return ticks>0; }
    Vec Offset(int i) const { return Active() ? nodes[i].offset : Vec{}; }
    void Reset()
    {
        nodes=std::vector<Node>{};
        left=X;right=0;nearY=Y;farY=0;bottom=Z;top=0;
        ticks=0;accumulator=0.;
    }
    bool Advance(double dt)
    {
        if(!Active()) return false;
        const int before=ticks;
        accumulator+=std::max(0.,dt);
        while(accumulator+1.e-10>=Step)
        {
            if(--ticks==0) { Reset();return true; }
            Integrate();
            accumulator-=Step;
        }
        return ticks!=before;
    }

    // Excite only a fresh increment in crush. Old dents, including those
    // restored from a save, are the rest shape, not a new spring impulse.
    bool Strike(const float* previous,const float* skin)
    {
        bool fired=false;
        for(int hit=0;hit<6;++hit)
        {
            const auto* p=skin+4*hit;
            const auto* old=previous+4*hit;
            const float dx=p[0]-old[0],dy=p[1]-old[1];
            const float prior=dx*dx+dy*dy<24.f*24.f ? old[2] : 0.f;
            const float gain=p[2]-prior;
            if(gain<.015f) continue;
            const auto info=unsigned(p[3]);
            const float h=info ? 24.f+float(info&63u) : 48.f+p[2]*.57f;
            const float drag=info ? (float(info>>11)-15.f)/15.f : 0.f;
            const float width=info ? float((info>>6)&31u)*4.f : 24.f;
            const float angle=skin[24+4*(hit/3)+hit%3];
            const float nx=std::cos(angle),ny=std::sin(angle);
            const float span=31.f+2.6f*p[2]+.19f*width+std::abs(drag)*12.f;
            const float tall=17.f+1.86f*p[2]+.05f*width;
            const float deep=34.f+2.7f*p[2];
            const int cx=int(std::round(p[0]/Spacing))+X/2,cy=int(std::round(p[1]/Spacing))+Y/2;
            const int cz=int(std::round(h/Spacing))+1;
            const int rx=int(std::ceil((std::abs(ny)*span*1.3f+std::abs(nx)*deep)/Spacing))+4;
            const int ry=int(std::ceil((std::abs(nx)*span*1.3f+std::abs(ny)*deep)/Spacing))+4;
            const int rz=int(std::ceil(tall/Spacing))+5;
            const int x0=std::max(1,cx-rx),x1=std::min(X-2,cx+rx);
            const int y0=std::max(1,cy-ry),y1=std::min(Y-2,cy+ry);
            const int z0=std::max(1,cz-rz),z1=std::min(Z-2,cz+rz);
            if(x1<x0 || y1<y0 || z1<z0) continue;
            if(nodes.empty()) nodes.resize(Count);
            left=std::min(left,x0);right=std::max(right,x1);
            nearY=std::min(nearY,y0);farY=std::max(farY,y1);
            bottom=std::min(bottom,z0);top=std::max(top,z1);
            for(int z=z0;z<=z1;++z) for(int y=y0;y<=y1;++y) for(int x=x0;x<=x1;++x)
            {
                const float a=(x-X/2)*Spacing-p[0],b=(y-Y/2)*Spacing-p[1];
                const float v=((z-1)*Spacing-h)/tall;
                float u=(b*nx-a*ny-v*drag*6.f)/span;
                u/=1.f+.26f*drag*std::clamp(u,-1.f,1.f);
                const float w=(a*nx+b*ny)/deep;
                const float crease=v+.18f*u*drag+.11f*u*u+.05f*u;
                const float t=crease*(1.f+.16f*u-.12f*std::clamp(crease,-1.f,1.f));
                const float wide=.35f+.54f*std::min(1.f,width*.008f);
                const float strip=u*u*(1.f-wide+wide*u*u);
                const float q=1.f-t*t-w*w;
                if(strip>=1.f || q<=0.f) continue;
                const float force=gain*(1.f-strip)*(1.f-strip)*(1.f+.72f*strip)*q*q*q*(2.33f-1.33f*q);
                const Vec push={nx+.19f*drag*ny,ny-.19f*drag*nx,-.21f*crease+.055f*drag*u};
                auto& n=nodes[Index(x,y,z)];
                n.offset=n.offset+push*(force*.69f);
                n.velocity=n.velocity+push*(-39.f*force);
            }
            fired=true;
        }
        if(fired) ticks=54;
        return fired;
    }
    // BGRA, 0.625 mm per code. At rest the shader skips the texture entirely.
    void Encode(unsigned char* pixels) const
    {
        auto byte=[](float v) {return static_cast<unsigned char>(std::clamp(128.5f+16.f*v,0.f,255.f));};
        for(int i=0;i<Count;++i)
        {
            const auto p=Offset(i);
            pixels[4*i]=byte(p.z);pixels[4*i+1]=byte(p.y);pixels[4*i+2]=byte(p.x);pixels[4*i+3]=255;
        }
    }
};
}
