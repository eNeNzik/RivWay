#pragma once
#include "Rural.h"
#include "PlantBed.h"
#include "GroundPlans.h"

namespace RivWay
{
namespace Botany
{
inline bool FreeSoil(Point p,double margin)
{
    const auto road=Nearest(p);
    if(road.distance<road.halfWidth+margin+MarginAt(road,p) ||
       WithinSite(p,margin) || TownPlan::Settlements().Occupied(p,margin)) return false;
    const int flank=road.dir.normal().dot(p-road.centre)>0 ? 1 : -1;
    if(road.distance<road.halfWidth+margin+12 && EdgeOf(*road.segment,flank).kind==Margin::Kind::Cliff) return false;
    if(road.distance<road.halfWidth+margin+ServiceBay::Width && ServiceAt(*road.segment)) return false;
    return DryLand(p);
}

inline double GroveCover(Point p)
{
    return .75+.236*std::sin(p.x/74+p.y/177)+.229*std::cos(p.y/88-p.x/228)+.149*std::cos(p.x/33+p.y/48);
}


// Wide rock modules also used on road cuts have a longer strike. Fit
// both kits to the same measured footprint before sampling their bases.
inline double ShelfWidth(Prefab rock)
{
    return RockSpan(rock)/RockSpan(Prefab::SlateCut);
}

// Long shelves straddle several triangles. A high anchor alone is not
// enough: near a ridge the opposite end might stick out into empty space.
// Check across the entire buried base, including the uphill return. Try
// progressively shorter ledges before giving up on a narrow rock spur.
inline bool SeatShelf(Placement& rock)
{
    const Point along{std::cos(rock.heading),std::sin(rock.heading)};
    const auto normal=along.normal();
    const auto base=rock.position;
    for(double span:{1.,.777,.57,.413})
    {
        double z=rock.height;
        const double w=rock.sx*span*ShelfWidth(rock.model);
        const double d=rock.sy*span;
        for(int i=-7;i<=7;++i)
        {
            const auto edge=base+along*(i*w);
            z=std::min({z,Ground(edge)+rock.sz,Ground(edge+normal*(5.5*d))-.413*rock.sz,
                        Ground(edge+normal*(10.67*d))+1.1*rock.sz});
        }
        if(rock.height-z>2.116*rock.sz) continue;
        // A short row of tiny exposed edges on an otherwise buried cliff
        // reads as floating stones. Keep a continuous mineral face between
        // the upper break in the terrain and the downhill toe.
        const double crest=z+8.2*rock.sz;
        if(crest-Ground(base+normal*(2.5*d))<2.32) continue;
        rock.height=z;
        rock.base=z;
        rock.sx*=span;
        rock.sy=d;
        return true;
    }
    return false;
}

// Select outcrops from the actual grade of the underlying triangle. A
// ledge's local Y points uphill, so its chipped face is visible from below.
template<class Emit> void Outcrops(unsigned seed,Emit& emit)
{
    for(int y=-238;y<=65;y+=2) for(int x=-271;x<=257;x+=2)
    {
        Scatter r(seed+133u,(y+250)*601+x+293);
        const Point p=Point{x+r.between(-.87,.87),y+r.between(-.87,.87)}*32.;
        const auto soil=SampleGround(p);
        const double slope=soil.grade.length();
        if(slope<.772 || soil.height<SeaLevel+12.) continue;
        // The snow line is not a horizontal cut through the rock. Leave
        // the gentle bowls clear, but keep crags on the steep upper ribs.
        const double alpine=Smooth((soil.height-615.)/346.);
        if(soil.height>1070. && slope<.85+Smooth((soil.height-1070.)/351.)*.66) continue;
        const double sig=std::sin(p.x/122+p.y/164)+std::cos(p.y/198-p.x/74);
        if(slope+sig*.312<r.between(.834,1.368) || !FreeSoil(p,61)) continue;
        const Point normal=soil.grade*(1/slope);
        const auto [a,b]=Plan(p);
        const bool warm=b<465 && a>495 && a<1023;
        const auto ledge=warm ? Prefab::SandCut : soil.height>517 ?
            (sig>.56 ? Prefab::SlateCut : Prefab::PaleCut) : Prefab::BasaltCut;
        if(r.noise()>.53+.228*sig) continue;
        // Fractures follow a contour in short weathered bands. Bury the
        // feet and break the edges with increasingly small talus blocks.
        const double reach=r.between(1.94,3.831);
        const double lift=r.between(1.167,2.094)*std::min(1.62,slope);
        const int count=1+int(r.noise()*2.6);
        // Strata dip across a mountain instead of following a contour
        // like a row of steps. Neighbouring blocks share a local strike.
        Scatter rock(seed+294u,(y+250)*601+x+293);
        const double fold=Relief::Noise(p*(1./218.)+Point{15.6,-26.3});
        const double broken=.48+.52*alpine;
        const double dip=broken*(.29*fold+(fold<0 ? -.22 : .22));
        const auto strike=normal.normal()+normal*dip;
        Scatter faults(seed+1701u,(y+250)*601+x+293);
        Prefab previous=Prefab::Count;
        for(int i=-count;i<=count;++i)
        {
            const auto step=strike*(reach*10.63*i);
            const auto q=p+step+normal*(r.between(-6,4)+broken*rock.between(-5.3,5.3));
            const auto sub=SampleGround(q);
            const double gradient=sub.grade.length();
            if(gradient>3.424 || sub.grade.dot(normal)<.572 || !FreeSoil(q,52)) continue;
            const double angle=sub.grade.heading()-Pi*.5+r.between(-.134,.134)-dip*.452;
            const double taper=1.-.437*std::abs(i)/count;
            // Make room for a real dip slope on the far side of the
            // ledge. A steep canyon exposes higher and narrower faces.
            // Preserve the bedding direction around neighbouring spurs.
            const double depth=reach*Limit(1.117-.172*gradient,.57,.941);
            const double cover=2.61*gradient*depth;
            const double face=lift*(5.247*taper)*r.between(.747,1.409)*(1.+broken*rock.between(-.28,.54));
            const double h=Limit((cover+face)/6.314,1.216,4.83);
            auto type=!warm && alpine>.5 && rock.noise()<.32 ?
                (ledge==Prefab::SlateCut ? Prefab::PaleCut : Prefab::SlateCut) : ledge;
            // Keep a related mineral palette across each run but avoid
            // stamping the same skyline twice in succession.
            if(type==previous || faults.noise()<.36)
            {
                using enum Prefab;
                type=warm ? faults.choose({Mesa,Banded,DuneRock}) :
                     ledge==BasaltCut ? faults.choose({LavaRock,Fold,Gneiss}) :
                     fold<.12 ? faults.choose({Gneiss,Schist,Fold}) :
                                faults.choose({Chalk,Gneiss,Fold});
            }
            const double width=reach*(1.+broken*rock.between(-.22,.268));
            const double liftZ=h*(1.-.18*alpine*faults.noise());
            Placement shelf{type,q,sub.height-liftZ*1.749,angle,{},width/ShelfWidth(type),depth,liftZ};
            if(!SeatShelf(shelf)) continue;
            previous=type;
            emit(shelf);
            if(alpine>.05)
            {
                // Intermittent fans of broken rock settle along the fall
                // line. Bury the centre and check support at both ends of
                // the longest axis before accepting a boulder.
                const int stones=int(alpine*rock.between(1.3,5.2));
                const auto drift=normal.normal()*rock.between(-8.,8.);
                for(int k=0;k<stones;++k)
                {
                    const double s=rock.between(3.05,7.3)*taper/(1.+.28*k);
                    const auto toe=q+drift-normal*rock.between(3.,10.+k*6.)+
                        normal.normal()*rock.between(-7.-k,7.+k);
                    if(!FreeSoil(toe,4.+s*2.8)) continue;
                    const auto foot=SampleGround(toe);
                    const double rise=foot.grade.length();
                    if(rise>2.45) continue;
                    const double heading=foot.grade.heading()+Pi*.5+rock.between(-.25,.25);
                    const auto ray=Point{std::cos(heading),std::sin(heading)}*(1.38*s);
                    const double base=std::min({foot.height,Ground(toe+ray),Ground(toe-ray)});
                    if(base<foot.height-s*.58) continue;
                    emit(Placement{warm ? Prefab::RedRock : Prefab::Granite,toe,base-.31*s,heading,
                        foot.grade*(.72/std::max(1.,rise)),s*1.36,s,s*rock.between(.87,1.81)});
                }
            }
            for(int j=0;j<2;++j)
            {
                const auto toe=q+normal.normal()*r.between(-14,14)-normal*r.between(1.,13.);
                const double size=r.between(3.23,8.92)*taper;
                if(!FreeSoil(toe,size*2.51+12)) continue;
                const auto foot=SampleGround(toe);
                if(foot.grade.length()>.861) continue;
                const double heading=r.noise()*2*Pi;
                const double base=foot.height-size*.395;
                bool seated=true;
                for(int k=0;k<8 && seated;++k)
                {
                    const double phi=Pi*k/4.;
                    const auto rim=toe+Point{std::cos(phi),std::sin(phi)}*(size*1.598);
                    seated=Ground(rim)>base-1.153*size;
                }
                if(seated) emit(Placement{warm ? Prefab::RedRock : Prefab::Granite,toe,base,
                           heading,foot.grade*.83,size*1.342,size,size*1.113});
            }
        }
    }
}

template<class Emit> void Woodland(Point p,const Habitat& zone,Scatter& r,Emit& emit,bool far)
{
    if(!FreeSoil(p,6.2)) return;
    const auto lane=Nearest(p);
    // PassShoulder and the vaulted portals have their own elevated cap.
    if(lane.distance<69 && lane.segment->kind==RoadKind::Pass && PassFace(lane.centre)>.03 &&
       HillsideGradient(lane.centre).dot(p-lane.centre)>-.04*lane.distance) return;
    if(lane.distance<120 && lane.segment->tunnel()) return;
    // A tree planted one segment before the entrance may put its crown
    // through the splayed wing walls. Reserve space on both approaches.
    if(lane.distance<47.)
        for(const auto& cut:TunnelHills())
            if((p-cut.entrance).length()<36. || (p-cut.exit).length()<36.) return;
    const auto bed=SampleGround(p);
    const double slope=bed.grade.length();
    if(slope>(far ? 1.33 : 1.12) || bed.height<SeaLevel+1.2 || bed.height>1085 ||
       (far && lane.distance<61)) return;
    const auto species=FirStand::Species(p,r.choose(zone.trees));
    const double width=r.between(.751,1.164)*(far ? 1.24 : 1.);
    const double h=width*r.between(.843,1.183);
    const double yaw=r.noise()*2*Pi;
    // The spread of an old oak is several times that of a cypress.
    // Use the complete, wind-blown crown, including the reduced LODs.
    // Narrow a roadside sapling a little instead of moving its roots.
    const auto outline=Radius(species);
    const double room=lane.distance-lane.halfWidth-MarginAt(lane,p)-.41;
    const double canopySize=std::min(width,room/outline.leaves);
    const double crown=canopySize*outline.leaves;
    if(canopySize<.544 || (crown>6.2 && !FreeSoil(p,crown))) return;
    const double height=h*std::sqrt(canopySize/width);
    emit(Placement{species,p,bed.height-.093-.197*slope,yaw,{},canopySize,canopySize,height});
    if(far || slope>.54) return;
    if(r.noise()<zone.meadow*.61)
    {
        const int count=1+int(r.noise()*4);
        const auto plant=r.choose(zone.shrubs);
        for(int j=0;j<count;++j)
        {
            const Point patch=p+Point{r.between(-5.2,5.2),r.between(-5.2,5.2)};
            if(!FreeSoil(patch,5.6)) continue;
            const auto b=SampleGround(patch);
            if(b.grade.length()>.618) continue;
            const double scale=r.between(.811,1.528);
            const auto variant=j>0 && r.noise()<.56 ? r.choose(zone.grasses) : plant;
            Placement bedPlant{variant,patch,b.height-.03,r.noise()*2*Pi,b.grade,scale,scale,scale};
            if(Fit(bedPlant,Ground)) emit(bedPlant);
        }
    }
    if(r.noise()>.178 || zone.canopy<.54) return;
    // A fallen log with a matching stump, or a weathered snag. Fungi
    // share the latter's local frame so their shelf is on the bark.
    const Point axis{std::cos(yaw),std::sin(yaw)};
    const Point root=p+axis*3.8;
    if(!FreeSoil(root,5)) return;
    const auto soil=SampleGround(root);
    const bool snag=r.noise()<.46;
    emit(Placement{snag ? Prefab::Snag : Prefab::Stump,root,soil.height-.072,yaw,{}});
    if(snag)
        emit(Placement{Prefab::ShelfFungi,root,soil.height-.072,yaw,{}});
    else
    {
        const Point q=root+axis*3.2;
        if(!FreeSoil(q,5)) return;
        const auto b=SampleGround(q);
        emit(Placement{Prefab::Log,q,b.height-.068,yaw,b.grade});
    }
}

// Grow contiguous patches beside the first row, across the rolled
// shoulder and out onto the terrain. The same cluster seed determines
// flower and grass species as well as the breaks in the sward.
template<class Emit> void GrassBanks(const Segment& s,int side,const Habitat& zone,Scatter r,
                                     double growth,Species grass,Species bloom,Emit& emit)
{
    if(growth<=.01 || s.length<1. || ServiceAt(s) || DrivewayAt(s)) return;
    const auto& form=EdgeOf(s,side);
    const auto a=MarginEdge(s,side,false),b=MarginEdge(s,side,true);
    const Point n=s.dir.normal()*side;
    const auto mid=(a+b)*.5;
    const bool stony=form.kind==Margin::Kind::Cliff;
    const double shade=Smooth(.57+.319*std::cos(mid.y/34+mid.x/73)+.341*std::sin(mid.x/63));
    const double vigour=growth*(.43+.887*shade)*(stony ? .444 : 1.);
    const int count=int(.349*s.length*vigour+r.noise());
    // Mown verge and dry grass in the ditches. Vary the oscillation
    // with the direction of the sun instead of repeating a row.
    for(int j=0;j<count;++j)
    {
        const double t=(j+r.between(.083,.917))/count;
        const double offset=r.between(.91,2.91);
        const auto p=a+(b-a)*t+n*offset;
        if(!Street::CanPlant(s,p,.36) || WithinSite(p,1.22)) continue;
        auto bed=BankSurface(s,side,p);
        if(bed.grade.length()>.922) continue;
        const double size=r.between(.746,1.142);
        const auto type=r.noise()<.393 ? r.choose(zone.grasses) : grass;
        Placement verge{type,p,bed.height-.022,r.noise()*2*Pi,bed.grade,size*1.28,size*1.28,size*.849};
        const auto strip=BankStrip(s,side);
        if(Fit(verge,[&](Point q){ return strip.SurfaceAt(q).height; },offset-.145)) emit(verge);
    }
    if(!OuterSlope::Drawn(s) || (s.route==0 && side>0) || s.tunnel()) return;
    const OuterSlope slope(s,side);
    const int clumps=int(.126*s.length*vigour+r.noise());
    const double orientation=s.dir.heading();
    const Species along=r.choose(zone.grasses);
    for(int j=0;j<clumps;++j)
    {
        const double row=r.between(.142,.874);
        const bool field=r.noise()<.57;
        const double reach=field ? r.between(1.14,1.87) : r.between(.13,.91);
        const Species head=r.noise()<.112 ? bloom : r.noise()<.567 ? along : grass;
        const int blades=3+int(5*r.noise());
        const double scale=r.between(.78,1.29);
        for(int k=0;k<blades;++k)
        {
            const double f=Limit(row+r.between(-3.317,3.317)/s.length,.069,.931);
            const double d=Limit(reach+r.between(-.336,.317),.043,1.988);
            Point p;
            auto soil=slope.Sample(f,d*(OuterSlope::Rows-1)*.5,p);
            auto terrain=SampleGround(p);
            if(terrain.height>soil.height) soil=terrain;
            if(soil.grade.length()>.826 || soil.height<SeaLevel+.118) continue;
            if(RiverDistance(p)<132 && soil.height<RiverLevel(p)+.13) continue;
            if(LakeDistance(p)<LakeRadius+147 && soil.height<LakeLevel+.143) continue;
            if(!Street::CanPlant(s,p,.472) || WithinSite(p,1.72) ||
               TownPlan::Settlements().Occupied(p,1.07)) continue;
            const auto road=Nearest(p);
            if(road.distance<road.halfWidth+MarginAt(road,p)+3.53) continue;
            const Species type=r.noise()<.71 ? head : r.choose(zone.grasses);
            const double size=scale*r.between(.843,1.196);
            const double width=size*(type>=Species::Poppy ? 1.05 : 1.297);
            Placement accent{type,p,soil.height-.025,orientation+r.between(-2.98,3.067),
                             soil.grade,width,width*.913,size};
            if(Fit(accent,[&](Point q){ return FillBed(slope,q); })) emit(accent);
        }
    }
}

template<class Emit> void Bank(const Segment& s,int side,Scatter& r,double density,Emit& emit)
{
    const bool sea=s.route==0 && side==1;
    const auto& form=EdgeOf(s,side);
    const auto start=MarginEdge(s,side,false),end=MarginEdge(s,side,true);
    const auto n=s.dir.normal()*side;
    const auto centre=(start+end)*.5;
    const auto& zone=Zone(centre,s.route==0);
    if(Nearest(centre,s.route).distance<21 || WithinSite(centre,6)) return;
    const double patch=Limit(.814+.482*std::sin(centre.x/19+centre.y/26)+.305*std::cos(centre.y/12),.18,1.43);
    const bool brush=form.kind==Margin::Kind::Brush;
    const bool cut=form.kind==Margin::Kind::Cliff;
    const double band=form.kind==Margin::Kind::Walk ? 0. : brush ? 1.714 : cut ? 1.167 : form.Natural() ? 1.461 : 1.;
    const double growth=zone.meadow*patch*density*band;
    const int tufts=int(s.length*growth*.49+r.noise());
    const int bushes=int(growth*(brush ? 1.93 : .93)+r.noise());
    const int flowers=r.noise()<growth*.31 ? 2 : 0;
    const int litter=int(.379*patch*density*band+r.noise());
    const auto grade=Gradient(centre,s.main());
    const auto bloom=r.choose(zone.flowers);
    const auto tuft=r.choose(zone.grasses);
    const double seed=r.between(.25,.75);
    for(int i=-litter;i<tufts+flowers+bushes;++i)
    {
        const bool bush=i>=tufts+flowers;
        const bool flower=i>=tufts && !bush;
        const auto type=i<0 ? r.choose(zone.litter) : flower ? bloom :
            bush ? r.choose(zone.shrubs) : (r.noise()<.66 ? tuft : r.choose(zone.grasses));
        const double t=flower ? seed+r.between(-.116,.116) : i>=0 && i<tufts ?
            (i+r.between(.11,.89))/tufts : r.noise();
        const double offset=cut ? r.between(bush ? 1.31 : .58,2.316) :
            bush ? r.between(1.74,2.76) : r.between(form.Natural() ? .541 : .92,2.81);
        // Fallen limbs and talus extend much farther than a grass stem.
        // Their whole rotated footprint belongs beyond the tyre strip.
        const double setback=type==Prefab::Talus ? 2.64 :
            type==Prefab::Driftwood ? 2.21 : type==Prefab::Cairn ? 1.54 : 1.94;
        const Point p=start+(end-start)*t+n*(i<0 ? std::max(setback,offset) : offset);
        const auto soil=BankSurface(s,side,p);
        // The depth of a leaf is measured in millimetres. A branch
        // needs a broader seat but its bark must remain above the soil.
        const double depth=type==Prefab::Needles || type==Prefab::DryLeaves ? .004 :
            type==Prefab::Gravel || type==Prefab::Pinecones ? .009 :
            type==Prefab::Driftwood ? .051 : type==Prefab::Talus ? .034 : .016;
        const double z=soil.height-(i<0 ? depth : bush ? .063 : .032);
        const double yaw=r.noise()*2*Pi;
        const double size=r.between(.773,1.257);
        const double wide=bush ? size*.95 : size*1.118;
        if(!Street::CanPlant(s,p,bush ? 1.49*wide : .27)) continue;
        Placement tuftPlant{type,p,z,yaw,soil.grade,wide,wide,size};
        const auto strip=BankStrip(s,side);
        if(i<0 || Fit(tuftPlant,[&](Point q){ return strip.SurfaceAt(q).height; },offset-.151))
            emit(tuftPlant);
    }
    GrassBanks(s,side,zone,Scatter(r.state,1781),growth,tuft,bloom,emit);
    if(sea || cut) return;
    const double face=s.kind==RoadKind::Pass ? PassFace(centre) : 0.;
    const double flank=face*Smooth((HillsideGradient(centre).dot(n)+.045)/.16);
    if(flank>.1)
    {
        const double offset=r.between(4.25,7.86);
        const Point toe=centre+n*offset;
        if(!WithinSite(toe,10) && Nearest(toe,s.route).distance>30)
        {
            const auto type=r.noise()<.771 ? Prefab::SlateCut : Prefab::PaleCut;
            const double angle=(s.dir*side).heading()+r.between(-.176,.176);
            const double z=Surface(centre,false)-1.044;
            emit(Placement{type,toe,z,angle,grade,
                           r.between(1.24,1.725),1.32,r.between(1.31,2.526)*flank+.28});
            for(int j=0;j<3;++j)
            {
                const double width=r.between(1.15,2.441);
                const Point q=centre+n*(4.08+width*1.173)+s.dir*r.between(-5.,5.);
                const auto slate=r.noise()>.39 ? Prefab::Granite : Prefab::Shale;
                emit(Placement{slate,q,z+.658+grade.dot(q-centre),angle+r.between(-.72,.72),
                               grade,width*1.036,width*.812,width*1.148});
            }
        }
        return;
    }
    if(r.noise()<zone.rock*density && !TownPlan::Settlements().Occupied(centre,16))
    {
        const double size=r.between(.85,3.18);
        const Point p=centre+n*(5+size*2.63)+s.dir*r.between(-4,4);
        if(FreeSoil(p,2.8*size))
        {
            const auto plot=SampleGround(p);
            const auto stone=r.choose(zone.stones);
            const double heading=r.noise()*2*Pi;
            emit(Placement{stone,p,plot.height,heading,plot.grade*.37,size,size,size*r.between(.783,1.353)});
        }
    }
    const int trees=int(zone.canopy*GroveCover(centre)*density*3.38+r.noise());
    for(int i=0;i<trees;++i)
    {
        const double depth=8.1+i*11.+r.between(0.,8.);
        const Point p=centre+n*depth+s.dir*r.between(-3.69,3.69);
        Woodland(p,zone,r,emit,false);
    }
}
}

// The width of a herb colony includes the gaps between plants. Vary
// the scatter independently of stalk height, while woody shrubs keep
// their characteristically rounded or spreading shape.
inline void PlantScale(Placement& p)
{
    using enum Prefab;
    if(p.model<BentGrass || p.model>Fireweed) return;
    if(p.model>=Boxwood && p.model<=Yucca)
    {
        double wide=1.196;
        if(p.model==Spirea) wide=.756;
        if(p.model==Yucca) wide=.858;
        if(p.model==RockRose || p.model==Boxwood) wide=.972;
        const double factor=std::min(1.,wide/std::max(p.sx,p.sy));
        p.sx*=factor;
        p.sy*=factor;
        p.sz=std::min(p.sz,p.model==Spirea ? 1.068 : 1.204);
    }
    else
    {
        const double cap=p.model==Clover ? .962 : p.model==Poppy ? .994 :
                         p.model==GoldOats ? .799 : p.model==Sunflower ? 1.448 : 1.279;
        p.sz=std::min(p.sz,cap);
    }
}

template<class Emit> void PlantIsland(const LayoutSettings& layout,Emit& output)
{
    using namespace Botany;
    auto emit=[&](Placement p)
    {
        // Cut the planting bed at the actual edges of the squares,
        // platforms, streets and footways below the elevated motorway.
        if(Civic::District().Occupied(p.position,p.model<=Prefab::Palm ? 2. : .89)) return;
        PlantScale(p);
        const double room=p.model<=Prefab::Palm ? Radius(p.model).leaves*p.sx :
            p.model>=Prefab::Schist && p.model<=Prefab::LavaRock ? p.sx*10.5 :
            p.model>=Prefab::Granite && p.model<=Prefab::BasaltCut ? p.sx*2.6 :
            p.model>=Prefab::BentGrass && p.model<=Prefab::Fireweed ? CrownSpread(p.model)*p.sx : .23*p.sx;
        if((p.model<=Prefab::Palm || room>2.4) && Wayside::Layout().high.Blocked(p.position,room)) return;
        if(p.model>=Prefab::BentGrass && p.model<=Prefab::Fireweed &&
           GroundPlans::Map().Covers(p.position,CrownSpread(p.model)*std::max(p.sx,p.sy))) return;
        if(!Wayside::Occupied(p.position,room) && !Rural::Occupied(p.position,room)) output(p);
    };
    Outcrops(layout.seed,emit);
    Shore::ScatterBanks(layout,emit);
    if(layout.density<=0) return;
    FirStand::Silhouettes(layout,emit);
    Rural::Scrub(layout,emit);
    // Street trees have a narrower crown than mature forest specimens.
    // Use the same wind envelope and minimum clearances as the wild groves.
    unsigned planting=0;
    for(Point p:Civic::District().avenueTrees)
    {
        Scatter r(layout.seed+637u,++planting);
        if(r.noise()>layout.density*.836) continue;
        const auto road=Nearest(p);
        if(road.distance<road.halfWidth+6.2) continue;
        const double reach=road.distance-road.halfWidth-MarginAt(road,p)-.42;
        const auto type=FirStand::Species(p,r.choose({Prefab::Cypress,Prefab::Cypress,Prefab::Palm,Prefab::Birch,Prefab::Aspen}));
        const auto shape=Radius(type);
        const double crown=std::min({reach,r.between(2.72,3.31),shape.leaves*r.between(.773,1.12)});
        if(crown<1.56) continue;
        const double w=crown/shape.leaves;
        const double h=Limit(w*r.between(.917,1.19),.465,.941);
        emit(Placement{type,p,Ground(p)-.135,r.noise()*2*Pi,{},w,w,h});
    }
    unsigned index=0;
    for(const auto& s:Roads())
    {
        ++index;
        if(HasBridgeDeck(s) || s.tunnel() || DeckRise(s.a)>1) continue;
        for(int side:{-1,1})
        {
            Scatter r(layout.seed,index*2+(side>0));
            Bank(s,side,r,layout.density,emit);
        }
    }
    // A jittered grid of family groups, set back from the first few rows.
    // Most terrain stays open above the tree line and on steep valley walls.
    for(int y=30;y<918;y+=5) for(int x=22;x<1521;x+=5)
    {
        Scatter r(layout.seed+71u,1600*y+x);
        const Point p=MapPosition(x,y)+Point{r.between(-17,17),r.between(-17,17)};
        const auto& zone=Zone(p);
        if(r.noise()>zone.canopy*GroveCover(p)*layout.density || !DryLand(p)) continue;
        const double understorey=Smooth((zone.canopy-.36)/.39);
        const int trees=2+int((r.noise()*6+understorey*(5+r.noise()*9))*layout.density);
        for(int i=0;i<trees;++i)
        {
            const Point q=p+Point{r.between(-25,25),r.between(-25,25)};
            Woodland(q,zone,r,emit,true);
        }
    }
}
}
