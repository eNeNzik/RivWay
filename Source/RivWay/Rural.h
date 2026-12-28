#pragma once
#include "FirStand.h"

namespace RivWay::Rural
{
// Orthogonal distances in metres on the two slightly oblique field axes.
// The inverse of Ecology::Furrows lets rows follow the painted soil even
// where a boundary is interrupted by a gully, a hamlet or a road.
inline Point Corner(double u,double v)
{
    return MapPosition((u-.06*v)/1.0018,(v+.03*u)/1.0018);
}

inline bool Open(Point p,double radius)
{
    const auto hit=Nearest(p);
    if(hit.distance<hit.halfWidth+MarginAt(hit,p)+radius+6. ||
       (hit.distance<radius+96. && hit.segment->tunnel()) ||
       (hit.distance<radius+52. && (ServiceAt(*hit.segment) || DrivewayAt(*hit.segment)))) return false;
    if(WithinSite(p,radius+2.) || TownPlan::Settlements().Occupied(p,radius+.45) ||
       ((p-CityHub).length()<754. && Civic::District().Occupied(p,radius)) ||
       Wayside::Occupied(p,radius) || Wayside::Layout().high.Blocked(p,radius)) return false;
    if(Ground(p)<SeaLevel+3. || (LakeDistance(p)<LakeRadius+134. && Ground(p)<LakeLevel+2.)) return false;
    return RiverDistance(p)>145. || Ground(p)>RiverLevel(p)+6.;
}

struct Fields
{
    std::vector<Placement> parts;
    Wayside::Reservations beds;
    static bool Arable(Point p,double gradient)
    {
        const Ecology::Climate c(p);
        const auto grade=SampleGround(p).grade;
        return c.crops>.58 && c.arid<.23 && c.garden<.18 &&
               grade.dot(grade)<gradient*gradient;
    }

    // The winding-wheel tower is vertical. Check the four plinths and
    // the trough separately. Only the bottom of the plinth can be buried.
    bool Pump(Point p,double bearing)
    {
        if(!Arable(p,.109) || !Open(p,7.33) || beds.Blocked(p,6.)) return false;
        const double h=Ground(p);
        const Point f{std::cos(bearing),std::sin(bearing)},n=f.normal();
        for(double i:{-1.55,1.55}) for(double j:{-1.55,1.55})
            if(std::abs(Ground(p+f*i+n*j)-h)>.233) return false;
        for(double k:{-1.,0.,1.})
            if(std::abs(Ground(p+n*2.17+f*k)-h)>.112) return false;
        parts.push_back({Prefab::WindPump,p,h,bearing});
        parts.push_back({Prefab::PumpRotor,p-n*.823,h+10.547,bearing,{},1.,1.,1.,p,h});
        beds.Reserve(p,5.18);
        return true;
    }

    // Join each span at the two surveyed endpoints, retaining the same
    // plan length on a grade. A high mid-span is skipped. A low one has
    // its whole base lowered together, never leaving a foot suspended.
    bool Row(Prefab model,Point p,Point dir,double half,double depth)
    {
        if(!Arable(p,.394) || !Open(p,half+.91)) return false;
        const auto start=p-dir*half,end=p+dir*half;
        const double a=Ground(start),b=Ground(end),rise=(b-a)/(2.*half);
        const double mean=(a+b)*.5;
        double bury=.0,up=0.;
        for(int k=-4;k<=4;++k)
        {
            const double x=half*k*.25;
            for(double y:{-depth,depth})
            {
                const double rest=mean+rise*x-Ground(p+dir*x+dir.normal()*y);
                bury=std::max(bury,rest);
                up=std::max(up,-rest);
            }
        }
        if(bury+up>(model==Prefab::FieldWall ? .329 : .265)) return false;
        const double native=model==Prefab::FieldWall ? 3. : 3.871;
        parts.push_back({model,p,mean-bury-.016,dir.heading(),dir*rise,
                         half*std::hypot(1.,rise)/native,1.,1.});
        for(int t=-2;t<=2;++t) beds.Reserve(p+dir*(half*.5*t),1.18);
        return true;
    }

    void Hay(Point p,double yaw,double size)
    {
        const auto soil=SampleGround(p);
        if(!Arable(p,.208) || !Open(p,2.1) || beds.Blocked(p,1.2)) return;
        const Point d{std::cos(yaw),std::sin(yaw)};
        double seat=0.;
        for(double x:{-.72,0.,.72}) for(double y:{-.11,.11})
        {
            const Point q=(d*x+d.normal()*y)*size;
            const double drop=soil.height+soil.grade.dot(q)-Ground(p+q);
            if(std::abs(drop)>.106) return;
            seat=std::max(drop,seat);
        }
        parts.push_back({Prefab::HayRoll,p,soil.height-seat-.027,yaw,soil.grade,size,size,size});
        beds.Reserve(p,1.24*size);
    }

    void Parcel(int i,int j)
    {
        using enum Prefab;
        const Point o=Corner(43.*i,26.*j),mid=Corner(43.*i+21.5,26.*j+13.);
        if(mid.x<1830. || mid.x>9480. || mid.y<-4500. || mid.y>1570.) return;
        const auto ux=Corner(43.*(i+1),26.*j)-o,uy=Corner(43.*i,26.*(j+1))-o;
        const Point f=ux*(1./ux.length()),n=uy*(1./uy.length());
        Scatter dice(5683u,unsigned(i+j*97));
        const int farm=Ecology::Field(i,j);
        // A small wind pump at a sheltered corner, well outside vine rows.
        if(dice.noise()<.617)
            for(int k=0;k<12;++k)
            {
                const Point foot=o+f*dice.between(11.,23.)+n*dice.between(18.,264.);
                if(Pump(foot,dice.between(-1.66,-.62))) break;
            }
        for(int side=0;side<2;++side)
        {
            if(dice.noise()<.41) continue;
            const auto axis=side ? n : f;
            const int count=side ? 47 : 79;
            const int gap=int(dice.between(6.,count-8.));
            const int first=int(dice.between(1.,9.));
            const int last=count-int(dice.between(1.,12.));
            for(int t=first;t<last;++t)
            {
                // Leave an opening at field access points.
                if(std::abs(t-gap)<=1 || dice.noise()<.016) continue;
                const Point p=o+axis*(6.*t+5.);
                if(!beds.Blocked(p,1.26)) Row(FieldWall,p,axis,3.,.37);
            }
        }
        if(farm==0 || farm==2)
        {
            // Offset blocks leave a headland, an access path at the ends
            // and a central break. Repeat the trellis, not the landscape.
            const int blocks=2+int(dice.between(0.,3.));
            for(int b=0;b<blocks;++b)
            {
                const bool cross=dice.noise()<.391;
                const Point along=cross ? n : f,across=cross ? f : n;
                const Point start=o+f*(41.+b*106.+dice.between(0.,14.))+n*dice.between(14.,124.);
                const int count=8+int(dice.between(0.,4.)),rows=8+int(dice.between(0.,9.));
                const double step=dice.between(3.48,4.71);
                for(int row=0;row<rows;++row)
                {
                    const int line=cross ? count+3 : count;
                    const int cut=int(dice.between(0.,2.26));
                    for(int k=0;k<line-cut;++k)
                    {
                        if(k==6 && cross) continue;
                        const Point p=start+along*(k*7.742)+across*(step*row);
                        Row(GrapeTrellis,p,along,3.871,.263);
                    }
                }
            }
        }
        if(farm==1 || farm==3 || farm==4)
        {
            const double pitch=dice.between(17.,36.),angle=f.heading()+.5*Pi;
            const double spacing=dice.between(29.,57.);
            for(int row=0;row<8;++row) for(int k=0;k<12;++k)
            {
                if(dice.noise()<.282) continue;
                const double u=39.+spacing*k+dice.between(-6.,6.),v=26.+pitch*row+dice.between(-2.,2.);
                if(u>472. || v>282.) continue;
                const Point p=o+f*u+n*v;
                const double scale=dice.between(.892,1.219);
                Hay(p,angle+dice.between(-.23,.25),scale);
                if(dice.noise()<.12) Hay(p+n*3.63,angle+.086,scale);
            }
        }
    }

    Fields()
    {
        for(int i=22;i<=38;++i) for(int j=10;j<=31;++j) Parcel(i,j);
    }
};

inline const Fields& Layout()
{
    static const Fields fields;
    return fields;
}

inline bool Occupied(Point p,double radius)
{
    return p.x>1600. && Layout().beds.Blocked(p,radius);
}

// Arid scrub grows in washes and loose stands. A dominant tree or old
// snag is visible on every setting. The small colony around it is seeded
// separately so adding plants does not shuffle the skyline.
template<class Emit> void DryStand(Point p,unsigned cell,const LayoutSettings& settings,Emit&& emit)
{
    using enum Prefab;
    const Ecology::Climate c(p);
    if(c.arid<.341 || c.peaks>.371 || c.garden>.38 || FirStand::Belt(p)) return;
    const auto soil=SampleGround(p);
    const double gradient=soil.grade.length();
    if(soil.height<SeaLevel+4. || gradient>.802) return;
    const double wash=Relief::Noise(p*(1./112.)+Point{64.,82.1});
    const double lee=Relief::Noise(p*(1./43.)+Point{19.4,-11.9});
    const double thick=Smooth(.516+.593*wash+.387*lee);
    const auto route=Nearest(p);
    const double road=Smooth((120.-route.distance)/95.);
    Scatter r(916721u+settings.seed,cell);
    const double chance=(.191+.391*thick+.246*road)*(1.-.36*c.dunes);
    if(r.noise()>chance*settings.density || !Open(p,4.69) || Occupied(p,4.69)) return;
    const double hue=Relief::Noise(p*(1./343.)+Point{-49.,7.3});
    const auto main=r.noise()<.083 ? SilverSnag : r.noise()<.54+.4*hue ? JoshuaTree : Saguaro;
    const double size=r.between(.688,1.349);
    const double w=size*r.between(.717,1.093),h=size*r.between(.912,1.164);
    const double bearing=r.noise()*2.*Pi;
    emit(Placement{main,p,soil.height-.124*size,bearing,{},w,w,h});
    for(int i=0;i<3;++i)
    {
        if(r.noise()>.211+.44*thick) continue;
        const double a=bearing+i*2.39996;
        const auto at=p+Point{std::cos(a),std::sin(a)}*r.between(5.7,11.);
        const auto bed=SampleGround(at);
        if(bed.grade.length()>.714 || FirStand::Belt(at) || !Open(at,2.71) || Occupied(at,2.71)) continue;
        const auto sp=r.noise()<.38 ? JoshuaTree : Saguaro;
        const auto young=size*r.between(.39,.79);
        emit(Placement{sp,at,bed.height-.135*young,r.noise()*2.*Pi,{},young,young,young});
    }
}

template<class Emit> void Scrub(const LayoutSettings& settings,Emit&& emit)
{
    if(settings.density<=0.) return;
    for(int y=-267;y<-67;++y) for(int x=-117;x<=296;++x)
    {
        const unsigned cell=unsigned(x+117+(y+267)*414);
        Scatter r(settings.seed+19137u,cell);
        const Point p=Point{x+r.between(.082,.918),y+r.between(.082,.918)}*32.;
        if(TerrainSample(x*2,y*2)<SeaLevel-35.) continue;
        DryStand(p,cell,settings,emit);
    }
}
}
