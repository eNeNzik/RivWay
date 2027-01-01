#pragma once

#include "VehicleContact.h"

namespace RivWay::CoachWear
{
// Shell coordinates in cm, measured on Tools/autoshop/coach.py. Each row
// gives the door, nose and tail, in fleet order. Sample Coach.side at
// x=3.5/22.3/41.1 cm and Coach.face at 34/53/72% of the end's half width.
// The column dz is the change in reach per cm of height at the middle.
// The collision hull is too wide for a surface mark on a recessed panel.
struct Panel
{
    double inner,middle,outer,width,height,dz;

    double Reach(double t,double z) const
    {
        return middle+.5*t*(outer-inner+t*(outer+inner-2.*middle))+z*dz;
    }
};
constexpr Panel Skin[][3]={
    {{97.4, 97.5, 97.7, 0.0, 51.0, -0.03}, {250.5, 249.6, 247.8, 84.6, 77.1, -0.01}, {243.6, 242.0, 238.5, 88.1, 48.0, 0.26}}, // Challenger
    {{91.0, 91.3, 91.8, 0.0, 51.0, 0.05}, {239.3, 238.0, 235.1, 78.6, 65.8, 0.00}, {233.6, 232.0, 228.5, 82.1, 48.0, 0.27}}, // M4
    {{86.4, 87.3, 88.4, 0.0, 51.0, 0.04}, {227.6, 224.5, 218.5, 77.6, 40.1, 0.16}, {224.6, 223.0, 219.6, 81.1, 48.0, 0.28}}, // GT3
    {{90.8, 91.0, 91.4, 0.0, 51.0, 0.06}, {238.3, 237.0, 234.2, 77.6, 69.1, -0.00}, {232.5, 230.9, 227.4, 81.1, 48.0, 0.27}}, // RS5
    {{88.3, 89.5, 90.9, 0.0, 51.0, 0.07}, {230.9, 228.5, 224.0, 79.5, 40.3, 0.15}, {222.7, 221.1, 217.7, 85.1, 48.0, 0.21}}, // Stingray
    {{92.8, 93.8, 95.4, 0.0, 51.0, 0.09}, {228.7, 226.0, 220.9, 84.5, 39.0, 0.17}, {221.4, 219.8, 216.3, 90.1, 48.0, 0.24}}, // Huayra
    {{90.4, 91.4, 92.9, 0.0, 51.0, 0.08}, {229.7, 227.0, 221.8, 81.5, 38.9, 0.17}, {222.1, 220.5, 217.1, 87.1, 48.0, 0.23}}, // F8
    {{86.7, 87.8, 89.5, 0.0, 51.0, 0.08}, {226.6, 223.7, 218.0, 79.5, 41.4, 0.14}, {219.4, 217.2, 212.4, 82.3, 48.0, 0.25}}, // M750
    {{95.2, 96.2, 97.4, 0.0, 51.0, 0.07}, {234.8, 232.8, 228.4, 84.5, 51.4, 0.07}, {228.5, 226.9, 223.5, 90.1, 48.0, 0.28}}, // Chiron
    {{94.3, 95.2, 96.5, 0.0, 51.0, 0.08}, {246.5, 244.3, 240.2, 84.5, 32.8, 0.09}, {239.1, 237.1, 233.4, 90.1, 48.0, 0.25}}, // Revuelto
    {{95.7, 95.9, 96.2, 0.0, 51.0, -0.01}, {254.4, 253.4, 251.2, 83.6, 72.3, -0.01}, {248.0, 246.4, 243.0, 87.1, 48.0, 0.27}}, // Charger
    {{93.3, 93.5, 93.9, 0.0, 51.0, 0.08}, {248.3, 246.9, 243.9, 79.6, 70.9, -0.00}, {242.0, 240.4, 237.0, 83.1, 48.0, 0.27}}, // M5
    {{94.7, 95.0, 95.4, 0.0, 51.0, 0.04}, {250.8, 248.4, 243.1, 81.6, 54.5, 0.05}, {245.9, 244.3, 240.9, 85.1, 48.0, 0.28}}, // Panamera
    {{96.2, 96.5, 96.8, 0.0, 51.0, 0.08}, {249.3, 247.9, 244.9, 82.6, 71.4, -0.01}, {242.7, 241.0, 237.6, 86.1, 48.0, 0.26}}, // RS6
    {{92.0, 92.6, 93.6, 0.0, 51.0, 0.06}, {227.0, 225.0, 220.9, 80.5, 45.6, 0.10}, {219.1, 217.4, 214.0, 86.1, 48.0, 0.23}}, // ZR1
    {{91.7, 92.9, 94.6, 0.0, 51.0, 0.08}, {228.8, 226.2, 221.0, 84.5, 45.6, 0.10}, {222.0, 220.4, 217.0, 90.1, 48.0, 0.26}}, // Utopia
    {{93.3, 93.8, 94.8, 0.0, 51.0, 0.06}, {233.9, 231.5, 226.8, 81.5, 45.3, 0.10}, {226.1, 224.5, 221.0, 87.1, 48.0, 0.23}}, // F812
    {{88.1, 89.2, 90.9, 0.0, 51.0, 0.09}, {235.9, 233.8, 229.7, 80.5, 41.1, 0.14}, {229.1, 227.5, 224.0, 86.1, 48.0, 0.27}}, // Senna
    {{93.5, 94.6, 95.8, 0.0, 51.0, 0.07}, {230.5, 228.5, 224.1, 83.5, 43.5, 0.13}, {223.6, 222.0, 218.5, 89.1, 48.0, 0.25}}, // Divo
    {{91.9, 92.6, 93.5, 0.0, 51.0, 0.08}, {227.4, 225.2, 220.9, 79.5, 39.2, 0.02}, {220.4, 218.4, 214.6, 85.1, 48.0, 0.26}}, // STO
    {{86.4, 86.5, 86.8, 0.0, 51.0, 0.04}, {232.4, 230.5, 226.3, 76.4, 47.7, 0.16}, {230.7, 229.1, 225.7, 77.1, 48.0, 0.27}}, // Corolla
    {{85.7, 85.9, 86.4, 0.0, 51.0, 0.11}, {203.7, 201.6, 197.2, 77.4, 46.3, 0.12}, {202.1, 200.5, 197.1, 78.1, 48.0, 0.24}}, // Clio
    {{89.9, 89.9, 90.0, 0.0, 51.0, 0.01}, {235.7, 234.4, 231.5, 79.4, 51.8, 0.14}, {233.2, 231.6, 228.3, 80.1, 48.0, 0.28}}, // Octavia
    {{90.9, 90.9, 91.0, 0.0, 51.0, 0.12}, {253.4, 252.6, 250.6, 80.4, 92.4, -0.02}, {249.5, 247.9, 244.4, 81.1, 48.0, 0.12}}, // Maverick
    {{91.7, 91.8, 91.9, 0.0, 51.0, 0.02}, {247.5, 245.8, 242.1, 81.4, 49.8, 0.15}, {245.7, 244.1, 240.7, 82.1, 48.0, 0.27}}, // E450
    {{87.9, 88.1, 88.3, 0.0, 51.0, 0.22}, {231.5, 229.7, 225.9, 80.4, 58.2, 0.14}, {227.6, 226.0, 222.6, 81.1, 48.0, 0.34}}, // CRV
    {{86.5, 86.7, 86.9, 0.0, 51.0, 0.12}, {224.2, 221.7, 216.4, 77.4, 46.2, 0.17}, {222.0, 220.4, 217.0, 78.1, 48.0, 0.28}}, // Leaf
    {{87.9, 87.9, 88.1, 0.0, 51.0, 0.02}, {213.6, 212.2, 209.1, 77.4, 48.7, 0.16}, {211.8, 210.2, 206.8, 78.1, 48.0, 0.27}}, // Golf
    {{87.3, 87.3, 87.4, 0.0, 51.0, 0.13}, {210.8, 209.6, 207.0, 77.4, 54.5, 0.13}, {208.0, 206.3, 203.0, 78.1, 48.0, 0.28}}, // Soul
    {{74.6, 74.6, 74.6, 0.0, 51.0, 0.06}, {187.4, 186.2, 183.7, 65.8, 67.0, 0.01}, {185.3, 183.6, 180.0, 65.4, 48.0, 0.17}}, // ZAZ
};
static_assert(std::size(Skin)==BodyCount);

// Legacy panel locations are used when a save or network packet only has the mask.
// Each float4 holds one RGB vector. The fourth lane is reserved for measured contacts. Positive Y
// anchors are reflected for port. No deformation data is shared between cars.
struct Dents
{
    float data[20]{};

    Dents(int model,const unsigned (&depth)[3][2],const Panel (*panels)[2]=nullptr)
    {
        constexpr float crush[]={0.f,3.3f,6.7f,10.2f};
        for(int panel=0;panel<3;++panel)
        {
            for(int flank=0;flank<2;++flank)
                data[4*flank+panel]=crush[depth[panel][flank]];
            // The shader mirrors a single centre per panel. Use the actual
            // struck side, averaging when both sides carry equal damage.
            const auto& skin=panels ? panels[panel][depth[panel][1]>depth[panel][0]] : Skin[model][panel];
            auto* centre=data+8+4*panel;
            centre[0]=float(panel==0 ? 22.3 : panel==1 ? skin.middle : -skin.middle);
            centre[1]=float(panel==0 ? skin.middle : .53*skin.width);
            centre[2]=float(skin.height);
            if(panels && depth[panel][1]==depth[panel][0])
            {
                const auto& other=panels[panel][1];
                if(panel) centre[0]=.5f*(centre[0]+float(panel==1 ? other.middle : -other.middle));
                centre[1]=.5f*(centre[1]+float(panel==0 ? other.middle : .53*other.width));
                centre[2]=.5f*(centre[2]+float(other.height));
            }
        }
    }

    // Primer and metal are separate narrow strips. Sample the same
    // compact quartic as the GPU so both stay on the pressed-in panel.
    double Inset(double x,double y,double z) const
    {
        const int panel=std::abs(x)<110. ? 0 : x>0. ? 1 : 2;
        const auto* centre=data+8+4*panel;
        const double dx=(x-centre[0])/(panel ? 22. : 40.);
        const double dy=(std::abs(y)-centre[1])/(panel ? 32. : 21.);
        const double dz=(z-centre[2])/26.;
        const double q=std::max(0.,1.-dx*dx-dy*dy-dz*dz);
        return data[(y<0. ? 0 : 4)+panel]*q*q;
    }
};

// Use the drop in world-space momentum to select the struck panel. This
// also works on a remote vehicle without transmitting decal coordinates.
struct History
{
    Point velocity{};
    double condition=1.;
    unsigned depth[3][2]{};

    bool Update(const Car& car,double fraction)
    {
        const auto now=car.Direction()*car.speed;
        const auto impulse=(car.railSpeed>0 ? car.railIncoming : velocity)-now;
        velocity=now;
        const double old=condition;
        condition=fraction;
        if(fraction>=1.)
        {
            if(old>=1.) return false;
            for(auto& panel:depth) panel[0]=panel[1]=0;
            return true;
        }
        if(car.dents)
        {
            bool changed=false;
            for(int panel=0;panel<3;++panel) for(int flank=0;flank<2;++flank)
            {
                const unsigned level=(car.dents>>(4*panel+2*flank))&3;
                changed|=depth[panel][flank]!=level;
                depth[panel][flank]=level;
            }
            return changed;
        }
        if(fraction>=old) return false;
        const Point axis{std::cos(car.heading),std::sin(car.heading)};
        const double along=impulse.dot(axis),side=impulse.dot(axis.normal());
        const int panel=std::abs(side)>std::abs(along) ? 0 : along>0 ? 1 : 2;
        const int flank=side>=0;
        auto& level=depth[panel][flank];
        if(level==3) return false;
        level=std::max(level+1,fraction<.35 ? 3u : fraction<.7 ? 2u : 1u);
        return true;
    }
};
// Packed for Tools/dent_materials.py, in the nine float4s available on UE primitives.
// All material sections and mesh LODs use the same positions in component space.
struct Surface
{
    float data[36]{};
    Surface()=default;
    // The GPU gets one group of fine creases. The CPU lattice consumes
    // every group using the same layout, including the rebound phase.
    Surface(const Car& car,int first)
    {
        if(!car.wearRevision) return;
        for(int slot=0;slot<Car::DetailContacts;++slot)
        {
            const auto& d=car.impressions[first+slot];
            data[slot*4]=d.x*100.f;
            data[slot*4+1]=d.y*100.f;
            data[slot*4+2]=d.depth;
            data[slot*4+3]=float(d.shape);
            data[24+slot/3*4+slot%3]=d.angle;
        }
    }
    Surface(const Car& car,const History& wear,int model,const Panel (*panels)[2],float scorch)
        :Surface(car,0)
    {
        auto put=[&](int i,float x,float y,float depth,float angle)
        {
            data[i*4]=x;
            data[i*4+1]=y;
            data[i*4+2]=depth;
            data[24+i/3*4+i%3]=angle;
        };
        if(!car.wearRevision && car.dents)
        {
            const Dents legacy(model,wear.depth,panels);
            for(int panel=0;panel<3;++panel) for(int flank=0;flank<2;++flank)
            {
                const float sign=flank ? 1.f : -1.f;
                const float* centre=legacy.data+8+4*panel;
                put(panel*2+flank,centre[0],centre[1]*sign,legacy.data[4*flank+panel]*.86f,
                    panel==0 ? sign*float(.5*Pi) : panel==1 ? 0.f : float(Pi));
            }
        }
        if(scorch>0.f)
        {
            // Keep the real contact centres. Buckle the adjacent front and
            // rear quarters into unused slots as the shell burns and settles.
            int strongest=0;
            for(int i=0;i<6;++i)
            {
                auto& depth=data[4*i+2];
                if(depth>0.f) depth=std::min(std::max(depth,10.5f),depth*(1.f+.55f*scorch));
                if(depth>data[4*strongest+2]) strongest=i;
            }
            const float side=data[4*strongest+1]<0.f ? -1.f : 1.f;
            const float end=data[4*strongest]<0.f ? -1.f : 1.f;
            const float bend=float(Smooth(scorch*3.2));
            auto fold=[&](float fore,float flank,float load)
            {
                const int panel=fore>0.f ? 1 : 2;
                const auto& skin=panels ? panels[panel][flank>0.f] : Skin[model][panel];
                for(int i=0;i<6;++i)
                    if(!data[4*i+2])
                    {
                        put(i,fore*float(skin.middle),flank*.57f*float(skin.width),
                            load*bend,float(std::atan2(flank*.32f,fore)));
                        return;
                    }
            };
            fold(end,side,10.4f);
            fold(end,-side,6.6f);
            fold(-end,-side,8.2f);
        }
        data[32]=scorch;
    }
};

// Critically damped pitch in degrees. Exact solution for a constant load
// over each frame keeps the response independent of render frame rate.
struct Suspension
{
    double pitch=0.,rate=0.;
    double Step(double g,double dt)
    {
        const double target=Limit(g*1.9,-1.95,1.7);
        const double offset=pitch-target,slope=rate+14.*offset;
        const double decay=std::exp(-14.*dt);
        pitch=target+(offset+slope*dt)*decay;
        rate=(rate-14.*slope*dt)*decay;
        return pitch;
    }
};

}
