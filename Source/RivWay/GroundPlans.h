#pragma once
#include "Rural.h"
#include "SiteFoundations.h"

namespace RivWay::GroundPlans
{
// These footprints describe soil preparation, not the collision volume.
// The swaying crown of a wind turbine, for example, needs a large exclusion
// for trees but leaves grass right up to the base of the mast.
struct Pad
{
    Point p,axis;
    double along,across,skirt,tracks;

    double Distance(Point q) const
    {
        const auto delta=q-p;
        const double x=std::abs(delta.dot(axis))-along;
        const double y=std::abs(delta.dot(axis.normal()))-across;
        return Point{std::max(0.,x),std::max(0.,y)}.length()+std::min(0.,std::max(x,y));
    }
};

struct Ground
{
    // A directory pixel stores the address and count of a short local
    // list. Positions in that list are relative to a 32 m tile, so even
    // on the opposite side of the island half precision is sufficient.
    static constexpr int Width=640,Height=448,Zero=320,Stride=1024;
    static constexpr int Directory=Width*Height;
    static constexpr double Span=32.;
    static constexpr int Cell(double p) { return int((p+Zero*Span)/Span); }
    static constexpr Point Origin(int index)
    {
        return {double(index%Width-Zero)*Span,double(index/Width-Zero)*Span};
    }
    std::vector<std::vector<int>> bins=std::vector<std::vector<int>>(Directory);
    std::vector<Pad> pads;

    void Put(Pad a)
    {
        const auto f=a.axis*a.along,n=a.axis.normal()*a.across;
        const double guard=a.skirt+1.61;
        const double x=std::abs(f.x)+std::abs(n.x)+guard,y=std::abs(f.y)+std::abs(n.y)+guard;
        for(int j=std::max(0,Cell(a.p.y-y));j<=std::min(Height-1,Cell(a.p.y+y));++j)
            for(int i=std::max(0,Cell(a.p.x-x));i<=std::min(Width-1,Cell(a.p.x+x));++i)
                bins[j*Width+i].push_back(int(pads.size()));
        pads.push_back(a);
    }

    // Coarse grass clumps and shrub crowns are independent of the
    // GPU ground-cover shader. Use the same oriented masks for them.
    // Put() already spreads each pad 1.61 m beyond its feather.
    bool Covers(Point p,double radius) const
    {
        const double extra=std::max(0.,radius-1.61);
        for(int j=std::max(0,Cell(p.y-extra));j<=std::min(Height-1,Cell(p.y+extra));++j)
            for(int i=std::max(0,Cell(p.x-extra));i<=std::min(Width-1,Cell(p.x+extra));++i)
                for(int index:bins[j*Width+i])
                    if(pads[index].Distance(p)<radius) return true;
        return false;
    }

    bool Near(Point p,double x,double y) const
    {
        for(int j=std::max(0,Cell(p.y-y));j<=std::min(Height-1,Cell(p.y+y));++j)
            for(int i=std::max(0,Cell(p.x-x));i<=std::min(Width-1,Cell(p.x+x));++i)
                if(!bins[j*Width+i].empty()) return true;
        return false;
    }

    void Add(const Placement& placement)
    {
        using enum Prefab;
        const auto p=placement.position,f=Wayside::Head(placement),n=f.normal();
        auto base=[&](double x,double y,double depth,double feather=1.4,double tracks=0.)
        {
            Put({p+n*((depth-y)*.5),f,x,(y+depth)*.5,feather,tracks});
        };
        auto deck=[&](double x,double y,double skirt=1.26,double tracks=0.,double offset=0.)
        {
            Put({p+f*offset,f,x,y,skirt,tracks});
        };
        switch(placement.model)
        {
            case WindPump:base(2.13,2.16,3.37,1.43);break;
            case HayRoll:deck(.84*placement.sx,.91*placement.sy,.94);break;
            case Pylon:
                for(int i:{-1,1}) for(int j:{-1,1})
                    Put({p+f*(3.136*i)+n*(3.136*j),f,.55,.55,.73,0.});
                break;
            case LodgePoster: case LakePoster: case TyrePoster:deck(.68,.73,.83);break;
            case StaveTank:deck(3.4,3.4,1.56);break;
            case MobileCrane:deck(7.36,4.34,2.89,1.21,.39);break;
            case WorkCabin:deck(3.51,2.36,1.81);break;
            case BeamStore:deck(4.7,2.14,1.76);break;
            case PipeStore:deck(3.88,2.11,1.56);break;
            case LogDeck:deck(3.41,1.88,1.71);break;
            case ArrowTrailer:case LightTower:deck(1.92,1.271,1.35,.872,.54);break;
            case RoadDrum:deck(.375,.375,.516);break;
            case WorkStrip:case HazardStrip:deck(2.*placement.sx,.431,.71);break;
            case SnowMesh:case OrchardGate:case RangeWire:case PaddockFence:
                deck(3.07*placement.sx,.12,.1);break;
            case WindTower:base(5.38,6.29,5.23,2.11);break;
            case LakeCottage:base(4.9,8.33,5.12);break;
            case TimberHouse:base(6.15,8.11,5.13);break;
            case Farmhouse:base(6.41,9.22,5.89);break;
            case AlpineInn:base(7.35,11.33,8.31);break;
            case DuneHouse:base(7.91,8.68,5.43);break;
            case RedBarn:base(7.66,12.13,12.13,2.26);break;
            case PackingShed:base(10.12,8.05,7.12,1.93);break;
            case GrainSilo:base(4.65,5.31,4.66);break;
            case HarborCafe:base(9.2,10.97,6.17);break;
            case Market:base(12.14,12.92,8.11);break;
            case RoadMotel:base(17.8,10.08,6.19);break;
            case BrickLoft:base(11.33,13.94,8.71);break;
            case TideHotel:base(13.71,15.5,10.52);break;
            case CityHall:base(13.37,14.83,9.61);break;
            case GlassTower:base(15.03,16.72,11.62);break;
            case NorthSpire:base(13.91,17.75,12.49);break;
            case LightHouse:deck(5.42,5.42,1.84);break;
            case WaterTank:deck(5.8,5.8);break;
            case Lookout:deck(4.86,4.77);break;
            case Containers:deck(9.7,7.41,2.15,1.25);break;
            case Walkway:case YardLane:
            {
                double m=placement.grade.dot(n);
                deck(placement.model==YardLane ? 2.465 : 1.015,2.03*placement.sy/std::hypot(1.,m),.75);
                break;
            }
            case Planter:deck(.993,.85,.53);break;
            case LetterBox:deck(.17,.17,.28);break;
            case Pallets:deck(1.22,.85,.79);break;
            default:break;
        }
    }

    // Hundreds of individual stones can share a single continuous
    // prepared strip. Join only neighbours on the same line. An open
    // gate or a missing trellis always ends the strip.
    void AddFields()
    {
        const auto& parts=Rural::Layout().parts;
        for(size_t k=0;k<parts.size();)
        {
            const auto& a=parts[k++];
            const bool vine=a.model==Prefab::GrapeTrellis;
            if(!vine && a.model!=Prefab::FieldWall) { Add(a); continue; }
            const double half=vine ? 3.871 : 3.;
            const auto f=Wayside::Head(a);
            auto end=a.position;
            while(k<parts.size())
            {
                const auto& b=parts[k];
                if(a.model!=b.model || std::abs(a.heading-b.heading)>1.e-6 ||
                   (b.position-end-f*(2.*half)).length()>.012) break;
                end=b.position;
                ++k;
            }
            const double length=half+.5*(end-a.position).length();
            Put({(a.position+end)*.5,f,length,vine ? .59 : .39,vine ? .49 : .41,0.});
        }
    }

    Ground()
    {
        // An exact oriented planting mask lets grass reach the masonry.
        // The larger, axis-aligned scatter exclusion is for bushes and
        // trees, whose crowns must clear the building by several metres.
        for(const auto& plot:SiteSockets())
        {
            const Foundations::Slab slab(plot.model);
            const auto dir=Wayside::Head(plot);
            const double front=plot.model==Prefab::Fuel ? -5.31 : -.47;
            const double back=slab.back+.21;
            Put({plot.position+dir.normal()*((front+back)*.5),dir,slab.half+.22,
                 (back-front)*.5,.652,0.});
        }
        for(const auto& part:Wayside::Layout().parts) Add(part);
        AddFields();
        const auto& towns=TownPlan::Settlements();
        for(const auto& part:towns.Lots()) Add(part);
        for(const auto& part:towns.Details()) Add(part);
        for(const auto& gate:towns.Entrances())
        {
            const Point mid=(gate.lip+gate.toe)*.5;
            const auto out=gate.across.normal();
            const double skew=std::abs(gate.axis.dot(out))*gate.width;
            Put({mid,gate.across,gate.width+.037,(gate.toe-mid).dot(out)+skew+.025,.522,0.});
        }
    }

    // Directory addresses are two exactly representable half integers.
    // The two following values have the same packing as works_material.py.
    template<class Emit> int Write(Emit&& emit) const
    {
        int cursor=Directory;
        for(int i=0;i<Directory;++i)
        {
            const auto& bin=bins[i];
            if(bin.empty()) continue;
            emit(i,cursor%Stride,cursor/Stride,int(bin.size()),1.);
            for(const int k:bin)
            {
                const auto& pad=pads[k];
                const auto d=pad.p-Origin(i);
                emit(cursor++,d.x,d.y,pad.axis.x,pad.axis.y);
                emit(cursor++,pad.along,pad.across,pad.skirt,pad.tracks);
            }
        }
        return cursor;
    }
};

inline const Ground& Map()
{
    static const Ground map;
    return map;
}
}
