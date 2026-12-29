#pragma once
#include "LandCover.h"

namespace RivWay::Wildland
{
using Understory::Type;
using Understory::Plot;

// Between the small shoots on each terrain triangle and the main forest
// there is a second scale of vegetation. Each parcel can grow one family
// with a loose fringe. Small copses persist across quality changes.
struct Patch
{
    Point centre;
    Type habitat;
    Scatter r;
    double amount;
    const LayoutSettings layout;
    explicit Patch(const Plot& plot,const LayoutSettings& settings) :
        centre(plot.Root(.5,.5).p),habitat(plot.type),
        r(settings.seed+7217u,unsigned(centre.x+11000.)+unsigned(centre.y+11000.)*23741u),
        amount(settings.density),layout(settings) {}

    static bool Dry(Point p,double z,double water)
    {
        if(z<SeaLevel+water) return false;
        if(z<LakeLevel+water && LakeDistance(p)<LakeRadius+120.) return false;
        if(RiverDistance(p)<162. && z<RiverLevel(p)+water) return false;
        return true;
    }

    static bool Space(Point p,double radius)
    {
        const auto lane=Nearest(p);
        const auto& s=*lane.segment;
        const double gap=lane.distance-lane.halfWidth-MarginAt(lane,p);
        // Even the lowest branches and tilted boulders remain beyond the
        // shoulder. Reserve the entire swept width of aprons and portals.
        if(gap<radius+5.72 || Understory::Garden(p,radius+.3) || Rural::Occupied(p,radius+.17)) return false;
        if(gap<radius+ServiceBay::Width+3. && (ServiceAt(s) || DrivewayAt(s))) return false;
        if(lane.distance<radius+91. && s.tunnel()) return false;
        if(lane.distance<radius+44.)
            for(const auto& cut:TunnelHills())
                if((p-cut.entrance).length()<radius+33. || (p-cut.exit).length()<radius+33.) return false;
        if(lane.distance<radius+66. && s.kind==RoadKind::Pass && PassFace(lane.centre)>.06 &&
            HillsideGradient(lane.centre).dot(p-lane.centre)>-.048*lane.distance) return false;
        return true;
    }

    template<class Emit> bool Tree(Point p,Prefab model,double width,double height,Emit& emit)
    {
        const auto bed=SampleGround(p);
        if(bed.grade.dot(bed.grade)>1.31 || bed.height>1073. || !Dry(p,bed.height,.793)) return false;
        model=FirStand::Species(p,model);
        const double crown=Botany::Radius(model).leaves*width;
        if(!Space(p,crown+.55) || Wayside::Layout().high.Blocked(p,crown+.55)) return false;
        // Keep trunks upright. Only the buried roots follow the grade.
        emit(Placement{model,p,bed.height-.116-.166*bed.grade.length(),
                       r.noise()*2.*Pi,{},width,width,height});
        return true;
    }

    template<class Emit> bool Shrub(Point p,Prefab model,double scale,Emit& emit)
    {
        const auto bed=SampleGround(p);
        if(bed.grade.dot(bed.grade)>1.98 || bed.height>1124. ||
           !Dry(p,bed.height,.242) || !Space(p,2.88*scale)) return false;
        Placement shrub{model,p,bed.height-.048*scale,r.noise()*2.*Pi,bed.grade*.64,
                        scale,scale*r.between(.811,1.14),scale*r.between(.789,1.23)};
        PlantScale(shrub);
        if(!Botany::Fit(shrub,Ground)) return false;
        emit(shrub);
        return true;
    }

    template<class Emit> bool Block(Point p,Prefab model,double size,double yaw,Emit& emit)
    {
        const auto bed=SampleGround(p);
        if(!Dry(p,bed.height,.066) || !Space(p,size*3.26+.61)) return false;
        const double slope=bed.grade.length();
        if(slope>6.1) return false;
        // The buried centre pins the stone to the face even above a
        // gorge. Align long axes across the fall line, never into it.
        const double depth=size*r.between(.145,.381);
        const double high=size*r.between(.654,1.428);
        const double wide=size*r.between(.83,1.22);
        const auto axis=slope>.52 ? bed.grade.heading()+Pi*.5+r.between(-.34,.34) : yaw;
        emit(Placement{model,p,bed.height-depth,axis,bed.grade*r.between(.717,.982),
                       wide,size*r.between(.613,1.048),high});
        return true;
    }

    template<class Emit> void GrowTalus(Point p,double power,bool dry,bool pale,Emit& emit)
    {
        using enum Prefab;
        const double yaw=r.noise()*Pi*2.;
        const Point d{std::cos(yaw),std::sin(yaw)};
        const auto kind=dry ? (pale ? r.choose({Sandstone,Limestone,Sandstone}) :
                                   r.choose({Sandstone,RedRock,RedRock,RedRock})) :
                        pale ? r.choose({Shale,Quartz,Granite,Limestone}) :
                               r.choose({Granite,Basalt,Shale,MossStone});
        const double size=power*r.between(.63,1.757);
        const int n=1+int(r.noise()*2.76);
        Block(p,kind,size,yaw,emit);
        Point drift=d;
        if(size>1.)
        {
            const auto fall=SampleGround(p).grade;
            if(fall.dot(fall)>.119) drift=fall*(-1./fall.length());
        }
        for(int j=1;j<=n;++j)
        {
            const double s=size*r.between(.169,.744);
            const Point q=p+drift*(size*(1.177+j*.789))+drift.normal()*r.between(-2.785,2.785);
            if(s>.27 || j==1) Block(q,kind,s,yaw+r.between(-.76,.76),emit);
        }
    }

    template<class Emit> void GrowGrove(Point p,const Botany::Habitat& zone,Emit& emit)
    {
        using enum Prefab;
        const double moist=Relief::Noise(p*(1./82.));
        const bool dense=habitat==Type::Forest;
        const int count=1+int(r.noise()*(dense ? 3.83 : 2.19));
        const double h=r.between(.547,1.077);
        const auto dominant=r.choose(zone.trees);
        const double angle=r.noise()*2.*Pi;
        for(int i=0;i<count;++i)
        {
            const double a=angle+i*2.399963;
            const auto q=p+Point{std::cos(a),std::sin(a)}*(std::sqrt(double(i))*r.between(4.1,7.8));
            const auto species=i && r.noise()<.421 ? r.choose(zone.trees) : dominant;
            const double falloff=i ? r.between(.481,.855) : 1.;
            Tree(q,species,h*falloff,h*falloff*r.between(.931,1.216),emit);
        }
        if(moist<-.474) return;
        const auto shrub=moist>.387 && dense ? WoodFern : r.choose(zone.shrubs);
        const double scale=r.between(.711,1.134);
        for(int j=0;j<(dense ? 3 : 2);++j)
            Shrub(p+Point{r.between(-6.,6.),r.between(-4.,4.)},shrub,scale,emit);
    }

    // Separate the dry wash from the chalky crest. Ocotillo canes
    // mingle with pears on shallow fans, while small barrel cacti
    // gather on gravel under the broken faces.
    template<class Emit> void Arroyo(Point p,double hill,bool sand,double near,Emit& emit)
    {
        using enum Prefab;
        const double erosion=Relief::Noise(p*(1./57.)+Point{-9.,8.});
        const double band=Relief::Noise(p*(1./157.)+Point{17.,-1.9});
        const double density=Smooth(.453+.442*erosion+.427*band);
        Scatter dry(r.state+7813u);
        if(dry.noise()>amount*(.14+.297*density+.253*near+.11*std::min(hill,1.))) return;
        if(hill>.582 || dry.noise()<.121+.295*(1.-density))
        {
            const double foot=near*.274+std::min(1.,hill*.827);
            const double span=dry.between(1.4,4.81)+3.752*foot+1.492*std::abs(band);
            const double yaw=erosion*Pi*.46+band*2.71;
            const Point axis{std::cos(yaw),std::sin(yaw)};
            const auto stone=sand ? dry.choose({Sandstone,Limestone,Sandstone}) :
                                   dry.choose({RedRock,Sandstone,RedRock});
            if(Block(p,stone,span,yaw,emit))
                for(int k=0;k<4;++k)
                {
                    const auto q=p+axis*(span*((k&1) ? -1. : 1.)*(.68+.35*k))+
                                   axis.normal()*(span*dry.between(-.77,.56));
                    Block(q,stone,span*dry.between(.132,.631),yaw+dry.between(-.36,.48),emit);
                }
            if(hill>.739 || dry.noise()<.47) return;
            p=p+axis*(span*2.322);
        }
        const auto dominant=hill>.341 ? BarrelCactus : erosion<-.19 ? Ocotillo : PricklyPear;
        const int n=2+int(dry.noise()*(1.76+3.21*density));
        const double phase=dry.noise()*Pi*2.;
        for(int k=0;k<n;++k)
        {
            const double a=phase+2.399963*k;
            const auto q=p+Point{std::cos(a),std::sin(a)}*(std::sqrt(double(k))*2.16);
            const auto bed=SampleGround(q);
            if(bed.grade.dot(bed.grade)>.673 || !Dry(q,bed.height,.29) || FirStand::Belt(q) || !Space(q,2.13)) continue;
            const auto sp=k && dry.noise()<.448 ? dry.choose({BarrelCactus,PricklyPear,Ocotillo}) : dominant;
            const double w=dry.between(.53,1.279);
            const double height=w*dry.between(.877,1.151);
            const double sink=.086*w+.117*bed.grade.length();
            emit(Placement{sp,q,bed.height-sink,a,bed.grade*(sp==Ocotillo ? .344 : .824),w,w,height});
        }
    }

    template<class Emit> void Wetland(Point p,double hill,Emit& emit)
    {
        using enum Prefab;
        const bool stream=RiverDistance(p)<161.;
        const double level=stream ? RiverLevel(p) : LakeLevel;
        const double rise=Ground(p)-level;
        const double shade=Relief::Noise(p*(1./63.)+Point{36.3,-5.7});
        if(rise<-.14 || r.noise()>amount*(.39+.31*shade+.151*Smooth((16.-rise)/12.))) return;
        if(hill>.551 || (shade<-.32 && rise<6.))
        {
            GrowTalus(p,r.between(.76,2.7),false,false,emit);
            return;
        }
        if(rise>1.86 && shade>-.216 && r.noise()<.61)
            GrowGrove(p,Botany::Zone(p),emit);
        const auto bed=SampleGround(p);
        const auto neighbour=bed.grade.normal()*(1./std::max(.008,hill));
        const int n=3+int(r.noise()*4.);
        for(int j=0;j<n;++j)
        {
            const Point q=p+neighbour*(j*2.13-4.71)+neighbour.normal()*r.between(-1.97,1.37);
            const double z=Ground(q);
            const double dy=z-(stream ? RiverLevel(q) : LakeLevel);
            if(dy<-.156 || !Space(q,1.97)) continue;
            if(dy>1.87) Shrub(q,r.choose({WoodFern,Hazel,Bramble,Briar}),r.between(.717,1.156),emit);
            else
            {
                const auto tuft=dy<.71 ? Reed : r.choose({Sedge,DitchGrass,Reed});
                const double s=r.between(.739,1.33);
                Placement v{tuft,q,z,r.noise()*Pi*2.,{},s,s,s};
                PlantScale(v);
                if(Botany::Fit(v,Ground)) emit(v);
            }
        }
    }

    template<class Emit> bool Farm(Point p,Emit& emit)
    {
        using enum Prefab;
        const auto grid=Ecology::Furrows(Plan(p));
        const double cross=std::remainder(grid.x,43.)*Scale;
        const double along=std::remainder(grid.y,26.)*Scale;
        const bool boundary=std::min(std::abs(cross),std::abs(along))<7.93;
        const bool orchard=habitat==Type::Orchard;
        // Shelter and hedgerows follow surveyed field boundaries. Fruit
        // tree spacing follows the long axis of the local crop.
        if(!boundary && (!orchard || std::abs(std::remainder(grid.y*Scale,43.))>5.9)) return false;
        const bool east=std::abs(cross)>std::abs(along) || !boundary;
        const Point dir=east ? Point{1.,.03} : Point{-.06,1.};
        const double offset=boundary ? (east ? along : -cross) : std::remainder(grid.y*Scale,43.);
        const Point q=p+dir.normal()*(r.between(-.381,.381)-offset);
        if(SampleGround(q).grade.length()>.574) return false;
        if(!boundary)
        {
            const auto model=Ecology::Field(int(grid.x/43.),int(grid.y/26.))==2 ? Beech : Oak;
            const auto size=r.between(.279,.421);
            for(int i=-1;i<=1;++i)
                Tree(q+dir*(5.893*i),model,size,size*r.between(.71,.89),emit);
        }
        else
        {
            const auto hedge=r.choose({Hawthorn,Boxwood,Briar,Hazel});
            if(r.noise()<.429)
            {
                const auto tree=r.choose({Cypress,Cypress,Aspen,Birch,Beech});
                Tree(q,tree,r.between(.551,.883),r.between(.724,1.08),emit);
            }
            for(int i=0;i<6;++i)
            {
                const auto root=q+dir*(2.554*i-6.36)+dir.normal()*r.between(-.495,.495);
                Shrub(root,i==4 && r.noise()<.52 ? Bramble : hedge,r.between(.784,1.172),emit);
            }
        }
        return true;
    }

    // The projected area of a cell shrinks on steep slopes. Extend
    // fractured beds along the contour, exposing more rock on the
    // steeper faces. Vary the dip across an entire spur so neighbouring
    // outcrops share the same geology without repeating one silhouette.
    template<class Emit> void Crags(Point p,double hill,bool desert,Emit& emit) const
    {
        using enum Prefab;
        if(hill<.85 || hill>5.6) return;
        Scatter fault(layout.seed+10533u,r.state);
        const double band=Relief::Noise(p*(1./51.)+Point{4.2,21.9});
        const double tilt=Smooth((hill-.85)/.83);
        const double weight=(.143+.509*tilt)*(.806+.605*band);
        if(fault.noise()>=weight*amount) return;
        const auto bed=SampleGround(p);
        const Point normal=bed.grade*(1./hill);
        const Point strike=normal.normal();
        const double bend=Relief::Noise(p*(1./113.)+Point{18.2,71.3});
        const double width=fault.between(.831,1.682)*(.96+.27*tilt);
        if(!Space(p,width*12.6) || !Dry(p,bed.height,7.)) return;
        const bool warm=desert || Ecology::Climate(p).arid>.494;
        const bool pale=bed.height>1121. || bend<-.312;
        const bool lava=bed.height<680. && bend>.34;
        const double dip=.284*bend+.159*band;
        auto expose=[&](Point q,double span,double lift) {
            const auto base=SampleGround(q);
            const double slope=base.grade.length();
            if(base.grade.dot(normal)<.726*slope) return 0.;
            if(slope<.741 || slope>5.6 || !Dry(q,base.height,6.) || !Space(q,span*12.6)) return 0.;
            const auto model=warm ? fault.choose({SandCut,Mesa,Banded,DuneRock}) :
                pale ? fault.choose({PaleCut,Gneiss,Chalk,PaleCut}) :
                lava ? fault.choose({BasaltCut,LavaRock,Schist}) :
                       fault.choose({Schist,Fold,SlateCut,Schist});
            const double depth=span*Limit(1.019-.157*slope,.419,.799);
            const double height=(depth*2.73*slope+lift)/6.21;
            const double axis=base.grade.heading()-Pi*.5+dip*.54+fault.between(-.087,.087);
            Placement shelf{model,q,base.height-1.73*height,axis,{},span/Botany::ShelfWidth(model),depth,height};
            if(!Botany::SeatShelf(shelf)) return 0.;
            emit(shelf);
            return shelf.sx*Botany::ShelfWidth(model);
        };
        const double height=fault.between(3.14,8.92);
        const double core=expose(p,width,height);
        if(core>.46)
        {
            const double side=fault.noise()<.5 ? 1. : -1.;
            const int neighbours=fault.noise()<.27+.41*tilt ? 2 : 1;
            for(int i=0;i<neighbours;++i)
            {
                const double span=width*fault.between(.489,.887);
                const double step=(core+span)*fault.between(3.76,5.69)*(i ? -side : side);
                expose(p+strike*step+normal*(step*dip+fault.between(-1.7,1.7)),
                       span,height*fault.between(.478,.976));
            }
        }

        const auto debris=warm ? fault.choose({RedRock,Sandstone}) :
            pale ? fault.choose({Limestone,Granite,Shale}) : fault.choose({Granite,Basalt,Shale});
        const int blocks=1+int(fault.noise()*2.86);
        const double size=fault.between(1.12,3.06)*(core>0. ? 1. : 1.4);
        for(int j=0;j<blocks;++j)
        {
            const double scale=size/(1.+.64*j);
            const Point q=(!j && core==0.) ? p :
                p+strike*(width*fault.between(-6.45,6.45))-normal*(j*1.82+fault.between(1.8,4.7));
            const auto soil=SampleGround(q);
            const double gradient=soil.grade.length();
            if(gradient>5.6 || !Dry(q,soil.height,.4) || !Space(q,scale*3.47)) continue;
            const double yaw=soil.grade.heading()+Pi*.5+fault.between(-.213,.213);
            const Point end=Point{std::cos(yaw),std::sin(yaw)}*(scale*1.23);
            const double z=std::min({soil.height,Ground(q+end),Ground(q-end)});
            if(z<soil.height-.91*scale) continue;
            emit(Placement{debris,q,z-.33*scale,yaw,soil.grade*(.82/std::max(1.,gradient)),
                           scale*1.26,scale,scale*fault.between(.779,1.704)});
        }
    }

    template<class Emit> void Grow(Emit& emit)
    {
        using enum Prefab;
        if(amount<=0.) return;
        FirStand::Grove(centre,layout,true,emit);
        const Point p=centre+Point{r.between(-6.3,6.3),r.between(-6.3,6.3)};
        const auto soil=SampleGround(p);
        if(!Dry(p,soil.height,.064)) return;
        const auto hill=soil.grade.length();
        const bool sand=habitat==Type::Sand,desert=sand || habitat==Type::Badlands;
        const bool coast=habitat==Type::Strand,water=habitat==Type::Reeds;
        const bool snow=habitat==Type::Snow,high=habitat==Type::Alpine;
        const bool loose=habitat==Type::Scree || hill>1.179;
        const bool wood=habitat==Type::Forest,orchard=habitat==Type::Orchard;
        const bool crop=orchard || habitat==Type::Barley;
        const double shade=Relief::Noise(p*(1./101.)+Point{51.,-18.});
        const double wet=Runoff(int(std::round(p.x/Grid)),int(std::round(p.y/Grid)));
        if(crop && r.noise()<amount*.956 && Farm(p,emit)) return;

        // The major objects in each biome follow the low-frequency beds.
        // A low but nonzero baseline splits very large featureless areas.
        const double sky=.63+.484*shade;
        const double odds=snow ? .236 : loose ? .318 : sand ? .137 : desert ? .222 :
                          coast ? .226 : water ? .341 : high ? .226 : wood ? .273 : crop ? .053 : .149;
        double chance=odds*(.414+.739*sky+wet*.478);
        const auto road=Nearest(p);
        const double near=Smooth((140.-road.distance)/95.);
        if(loose || high || snow) Crags(p,hill,desert,emit);
        if(desert) Arroyo(p,hill,sand,near,emit);
        if(water) Wetland(p,hill,emit);
        chance+=near*(crop ? .066 : .209)+near*Smooth((hill-.135)/.652)*.188;
        // One independently jittered location per 64 m square is favoured.
        // It has a chance to grow even in an otherwise dry wind shadow.
        const int i=int(centre.x/Grid+640.),j=int(centre.y/Grid+640.);
        const int favoured=std::min(15,int((Relief::Seed(i>>2,j>>2)+1.)*8.));
        const bool fallback=favoured==((i&3)+4*(j&3));
        if(r.noise()>=amount*(fallback ? .96 : chance*(.531+.391*near))) return;
        if(road.distance<road.halfWidth+6.2) return;
        if(snow || loose || (high && (hill>.759 || soil.height>1048.)))
        {
            const double power=snow ? 2.97 : desert ? 2.48 : 2.161;
            GrowTalus(p,power,desert,high || snow || sand,emit);
            if(snow || hill>1.427 || r.noise()<.38) return;
            Shrub(p-(soil.grade*(3./std::max(.1,hill))),desert ? Sage : JuniperBush,1.09,emit);
        }
        else if(desert)
        {
            const double sun=Relief::Noise(p*(1./57.)+Point{-9.,8.});
            if(hill>.465 || r.noise()<.484+.226*sun)
            {
                GrowTalus(p,(sand ? 1.283 : 1.684)+1.677*std::min(.94,hill),true,sand,emit);
                if(r.noise()<.52) return;
            }
            if(sun>.128 && r.noise()<(sand ? .039 : .168))
                Tree(p,sand ? Palm : Juniper,r.between(.47,.86),r.between(.497,.96),emit);
            const auto thorn=r.choose({Yucca,Sage,Chamise,Manzanita,Yucca});
            const int n=2+int(r.noise()*2.934);
            for(int k=0;k<n;++k)
            {
                const Point at=p+Point{r.between(-4.51,4.51),r.between(-3.64,3.64)};
                Shrub(at,k==1 ? Yucca : thorn,r.between(.747,1.19),emit);
            }
        }
        else if(coast || water)
        {
            if(hill>.48 || r.noise()<(coast ? .63 : .295))
                GrowTalus(p,r.between(.654,2.646),false,coast,emit);
            else if(r.noise()<.723) GrowGrove(p,Botany::Zone(p,coast),emit);
            else
            {
                Shrub(p,water ? WoodFern : Chamise,1.16,emit);
                if(Space(p,4.1))
                {
                    Placement v{water ? Reed : Driftwood,p,soil.height-.055,r.noise()*Pi,soil.grade};
                    if(!water || Botany::Fit(v,Ground)) emit(v);
                }
            }
        }
        else if(hill>.937 || (high && r.noise()<.55))
            GrowTalus(p,r.between(.928,2.741),false,high,emit);
        else
        {
            const auto& zone=Botany::Zone(p);
            if(!crop && r.noise()<(wood ? .623 : high ? .551 : .249))
                GrowGrove(p,zone,emit);
            else
            {
                const auto plant=crop ? Hawthorn : r.choose(zone.shrubs);
                const int size=1+int(r.noise()*(wood ? 4.114 : 2.95));
                for(int k=0;k<size;++k)
                {
                    const auto q=p+Point{r.between(-3.54,3.54),r.between(-3.54,3.54)};
                    Shrub(q,k==2 ? r.choose(zone.shrubs) : plant,r.between(.744,1.269),emit);
                }
                if(r.noise()<(wood ? .286 : .126))
                    Block(p,wood ? MossStone : Limestone,r.between(.462,1.713),r.noise()*Pi,emit);
            }
        }
    }
};

template<class Emit> void Plant(const LayoutSettings& settings,Emit emit)
{
    if(settings.density<=0.) return;
    Understory::Hills([&](const Plot& tile) {
        Patch(tile,settings).Grow(emit);
    });
}
}
