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
    // Raw spring displacement, 0.625 mm per code, for the solver check.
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

// Permanent part of the same 8 cm lattice. Store its rest pose as a
// packed displacement map, separate from the short-lived spring velocities.
// Rebuild only on a new hit, an LOD/actor replacement, restoration or repair.
class PanelShape
{
    using Grid=PanelLattice;
    using Vec=Grid::Vec;
    std::vector<unsigned char> rest;
    static_assert(Car::MaxContacts%Car::DetailContacts==0);
    std::array<Surface,Car::MaxContacts/Car::DetailContacts-1> extra{};

    static float Cap(float q) { const float t=std::max(0.f,1.f-q); return t*t; }
    static void Press(std::vector<Vec>& nodes,float px,float py,float depth,float angle,unsigned info)
    {
        if(depth<=0.f) return;
        const float nx=std::cos(angle),ny=std::sin(angle);
        const float h=info ? 24.f+float(info&63u) : 48.f+.57f*depth;
        const float drag=info ? (float(info>>11)-15.f)/15.f : 0.f;
        const float width=info ? float((info>>6)&31u)*4.f : 24.f;
        const float span=35.f+depth*3.1f+.24f*width+std::abs(drag)*16.f;
        const float tall=23.f+2.1f*depth+.07f*width;
        // The low-frequency bend reaches beyond the gap between panels.
        // Limit through-thickness travel so the far door stays straight.
        const float reach=span+58.f+.17f*width;
        const float end=nx*nx;
        const float thickness=84.f+depth*2.4f+end*38.f;
        const float lift=tall+54.f;
        const float rx=std::abs(ny)*reach+std::abs(nx)*thickness;
        const float ry=std::abs(nx)*reach+std::abs(ny)*thickness;
        auto cell=[](float v,int origin,int count) {
            return std::clamp(int(std::round(v/Grid::Spacing))+origin,0,count-1);
        };
        const int x0=cell(px-rx,Grid::X/2,Grid::X),x1=cell(px+rx,Grid::X/2,Grid::X);
        const int y0=cell(py-ry,Grid::Y/2,Grid::Y),y1=cell(py+ry,Grid::Y/2,Grid::Y);
        const int z0=cell(h-lift,1,Grid::Z),z1=cell(h+lift,1,Grid::Z);
        for(int y=y0;y<=y1;++y) for(int x=x0;x<=x1;++x)
        {
            const float dx=(x-Grid::X/2)*Grid::Spacing-px,dy=(y-Grid::Y/2)*Grid::Spacing-py;
            const float across=dx*nx+dy*ny,along=dy*nx-dx*ny;
            const float r=across/thickness,t=along/reach;
            if(r*r+t*t>=1.f) continue;
            for(int z=z0;z<=z1;++z)
            {
                const float dz=(z-1)*Grid::Spacing-h;
                const float k=dz/lift;
                const float bow=Cap(t*t+k*k+r*r);
                if(bow<=0.f) continue;
                // Offset the crease along a sliding contact. The upper and
                // lower lips turn back out where the sheet gathers.
                const float u=(along-.26f*drag*dz)/span;
                const float v=dz/tall+.21f*drag*u+.14f*u*u+.075f*u;
                const float line=Cap(u*u)*Cap(1.8f*r*r);
                const float crush=line*Cap(v*v);
                const float upper=v-.81f-.18f*u,lower=v+.87f-.15f*u;
                const float lip=line*(.26f*Cap(upper*upper*5.f)+.18f*Cap(lower*lower*5.f));
                // Axial shortening also buckles the hood or deck vertically.
                // Two curved ribs follow the contact into the sheet. Their
                // separation changes along the blow so creases taper out.
                const float ridge=(across+34.f+depth*1.6f-18.f*u*u+u*(drag*17.f+7.f))/28.f;
                const float gather=Cap(ridge*ridge)+.58f*Cap((ridge+1.23f)*(ridge+1.23f)*1.6f);
                const float shoulder=Cap(t*t*1.45f)*Cap((k-.22f)*(k-.22f)*2.1f);
                const float load=depth*(1.12f*bow+(2.05f+.44f*end)*crush-2.f*lip);
                const float pull=depth*(.35f*drag*crush+.35f*t*bow);
                const float fold=depth*(.72f*v*crush-.46f*lip+
                    end*(2.55f*gather*shoulder*std::min(1.f,bow*5.f)-1.02f*bow)+.28f*k*bow);
                auto& n=nodes[Grid::Index(x,y,z)];
                n=n+Vec{-nx*load-ny*pull,-ny*load+nx*pull,fold};
            }
        }
    }
public:
    void Reset() { rest.clear(); extra={}; }
    bool Loaded() const { return !rest.empty(); }
    void Form(const Car& car,const Surface& surface,Grid* recoil=nullptr)
    {
        std::vector<Vec> nodes;
        auto add=[&](float x,float y,float d,float angle,unsigned shape) {
            if(d<=0.f) return;
            if(nodes.empty()) nodes.resize(Grid::Count);
            Press(nodes,x,y,d,angle,shape);
        };
        auto group=[&](const Surface& contacts) {
            const auto& s=contacts.data;
            for(int i=0;i<Car::DetailContacts;++i)
                add(s[4*i],s[4*i+1],s[4*i+2],s[24+4*(i/3)+i%3],unsigned(s[4*i+3]));
        };
        group(surface);
        int first=Car::DetailContacts;
        for(auto& previous:extra)
        {
            const Surface next(car,first);
            if(recoil) recoil->Strike(previous.data,next.data);
            group(next);
            previous=next;
            first+=Car::DetailContacts;
        }
        if(nodes.empty()) { Reset(); return; }
        rest.resize(Grid::Count*4);
        for(int i=0;i<Grid::Count;++i)
        {
            const auto n=nodes[i];
            const float energy=n.x*n.x+n.y*n.y+n.z*n.z;
            // Soft stop at 31 cm, with no discontinuity when two blows overlap.
            const float gain=4.f/std::sqrt(1.f+energy/961.f);
            auto byte=[gain](float v){return static_cast<unsigned char>(128.5f+gain*v);};
            rest[4*i]=byte(n.z); rest[4*i+1]=byte(n.y); rest[4*i+2]=byte(n.x);
            rest[4*i+3]=static_cast<unsigned char>(std::min(255.f,std::sqrt(energy)*8.f+.5f));
        }
    }
    void Encode(const Grid& springs,unsigned char* pixels) const
    {
        if(!springs.Active()) { std::copy(rest.begin(),rest.end(),pixels); return; }
        for(int i=0;i<Grid::Count;++i)
        {
            const auto flex=springs.Offset(i);
            auto byte=[&](int channel,float value) {
                return static_cast<unsigned char>(std::clamp(rest[4*i+channel]+4.f*value+.5f,0.f,255.f));
            };
            pixels[4*i]=byte(0,flex.z); pixels[4*i+1]=byte(1,flex.y);
            pixels[4*i+2]=byte(2,flex.x); pixels[4*i+3]=rest[4*i+3];
        }
    }
};
}
