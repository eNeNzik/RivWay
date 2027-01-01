#pragma once
#include "RoadEdges.h"
#include <cstdint>

// Heights for the suspension, skid marks and lane paint. The road profile
// describes the survey points. Tyres touch the flat triangles between them.
// All world and local coordinates here are in metres.
namespace RivWay::Pavement
{
enum class Kind { Road,Apron,Join,Gravel,Entrance };
struct Vertex { Point p; double z; };

inline Vertex Node(Point p,bool upper,double bias=0.) { return {p,Surface(p,upper)+bias}; }

// Control the painted outer edge with the road's true entry and exit
// tangents. Subdivide only on broad, protected shoulders. Straight runs,
// merges, station mouths and bridge abutments keep their exact corners.
struct Bend
{
    const Segment& road;
    int side=0;
    int steps=1;
    explicit Bend(const Segment& s) : road(s)
    {
        const int i=int(&s-Roads().data());
        for(int direction:{-1,1})
        {
            const double k=Margin::Curvature(s,direction);
            if(k<.0027 || !CurvingBeam(i,direction)) continue;
            const auto& edge=EdgeOf(s,direction);
            if(std::min(edge.start,edge.end)<1.15) continue;
            side=direction;
            steps=std::clamp(int(std::ceil(std::sqrt(k/.0021)*s.length*.144)),2,9);
        }
    }
    Vertex Stripe(int sign,double t) const
    {
        const auto a=road.edge(sign,false),b=road.edge(sign,true);
        if(t<=0.) return Node(a,road.main());
        if(t>=1.) return Node(b,road.main());
        auto p=a+(b-a)*t;
        if(sign==side)
        {
            const double left=-road.leftJoin.dot(road.dir);
            const double right=road.rightJoin.dot(road.dir);
            const double u=t*(1.-t)*(left*(1.-t)+right*t);
            p=p+road.dir.normal()*((b-a).dot(road.dir)*u);
        }
        return {p,Surface(a,road.main())*(1.-t)+Surface(b,road.main())*t};
    }
    // Keep both shoulders welded. Where a wide diagonal would cut through
    // the surveyed crown, sample smaller ribbons across the carriageway.
    double Crown(Vertex a,Vertex b) const
    {
        const auto p=(a.p+b.p)*.5;
        const double error=Surface(p,road.main())-(a.z+b.z)*.5;
        return Smooth((std::abs(error)-.002)/.014);
    }
    Vertex Across(Vertex a,Vertex b,double t,double crown) const
    {
        if(t<=0.) return a;
        if(t>=1.) return b;
        const auto p=a.p+(b.p-a.p)*t;
        const double line=a.z+(b.z-a.z)*t;
        return {p,line+crown*(Surface(p,road.main())-line)};
    }
    template<class Emit> void Panels(Emit emit) const
    {
        auto a=Stripe(-1,0.),b=Stripe(1,0.);
        double start=Crown(a,b);
        const double finish=Crown(Stripe(-1,1.),Stripe(1,1.));
        const bool refine=start>0. || finish>0. || road.kind==RoadKind::Pass;
        const int count=refine ? std::max(steps,3) : steps;
        for(int i=1;i<=count;++i)
        {
            const double t=double(i)/count;
            const auto c=Stripe(1,t),d=Stripe(-1,t);
            const double end=i==count ? finish : refine ? Crown(d,c) : 0.;
            const int strips=refine ? 4 : 1;
            auto l=a,v=d;
            for(int j=1;j<=strips;++j)
            {
                const double y=double(j)/strips;
                const auto r=Across(a,b,y,start),u=Across(d,c,y,end);
                emit(l,r,u,v,double(i-1)/count,t,double(j-1)/strips,y);
                l=r; v=u;
            }
            start=end;
            a=d;
            b=c;
        }
    }
};
template<class Emit> void Deck(const Segment& s,Emit emit)
{
    Bend(s).Panels([&](Vertex a,Vertex b,Vertex c,Vertex d,double,double,double,double){
        emit(a,b,c);
        emit(a,c,d);
    });
}

template<class Emit> void Apron(const Segment& s,int side,Emit emit)
{
    const Point a=s.edge(side,false),b=s.edge(side,true);
    const Point c=BayEdge(s,side,true),d=BayEdge(s,side,false);
    const bool start=(d-a).length()>.0001,end=(c-b).length()>.0001;
    if(!start && !end) return;
    auto face=[&](Point p,Point q,Point r) { emit(Node(p,s.main()),Node(q,s.main()),Node(r,s.main())); };
    if(side>0)
    {
        if(start) face(a,d,c);
        if(end) face(c,b,a);
    }
    else
    {
        if(end) face(b,c,d);
        if(start) face(d,a,b);
    }
}

template<class Emit> void Corner(const Intersection::Seam& joint,Emit emit)
{
    if(std::abs(Intersection::Turn(joint.a,joint.b,joint.hub))<.001) return;
    emit(Node(joint.a,joint.main),Node(joint.b,joint.main),Node(joint.hub,joint.main,-.017));
}

// Follow the same curve that defines the coloured wheel stop. At a
// cambered driveway the first vertices must be interpolated on the long
// edge of the road triangle. Re-evaluating the terrain opens a hairline.
template<class Emit> void Entrance(const Segment& s,Emit emit)
{
    const auto* plot=DrivewayAt(s);
    if(!plot) return;
    const int side=plot->side;
    const auto from=Node(s.edge(side,false),s.main()),to=Node(s.edge(side,true),s.main());
    const auto along=to.p-from.p,across=plot->forward.normal();
    auto row=[&](Point p)
    {
        const double distance=plot->Extra(plot->Along(p));
        const auto start=p-across*distance;
        const double t=Limit((start-from.p).dot(along)/along.dot(along),0.,1.);
        const double road=from.z+(to.z-from.z)*t;
        const double slope=plot->grade.dot(across);
        const double join=Limit((plot->front-start).dot(across),.48,1.54);
        const double correction=plot->Floor(start)+.023-road;
        std::array<Vertex,3> v{};
        for(int i=0;i<3;i++)
        {
            const double step=i==0 ? 0. : i==1 ? std::min(join,distance) : distance;
            v[i]={start+across*step,road+slope*step+Smooth(step/join)*correction};
        }
        return v;
    };
    SiteEdges(s,side,[](Point,Point){},[&](Point p,Point q)
    {
        const auto a=row(p),b=row(q);
        auto face=[&](Vertex x,Vertex y,Vertex z)
        {
            const double cross=Intersection::Turn(x.p,y.p,z.p);
            if(cross<-.00000001) emit(x,y,z);
            if(cross>.00000001) emit(x,z,y);
        };
        for(int j=0;j<2;++j)
        {
            face(a[j],a[j+1],b[j+1]);
            face(a[j],b[j+1],b[j]);
        }
    });
}

template<class Emit> void Shoulder(const Segment& s,int side,Emit emit)
{
    const auto& rim=EdgeOf(s,side);
    if(!rim.Loose()) return;
    const Bend curve(s);
    const int pieces=curve.side==side ? curve.steps : 1;
    auto a=Node(BayEdge(s,side,false),s.main());
    const auto first=Node(MarginEdge(s,side,false),s.main(),rim.start>0 ? rim.Bed(0,0) : 0.);
    const auto last=Node(MarginEdge(s,side,true),s.main(),rim.end>0 ? rim.Bed(1,0) : 0.);
    auto d=first;
    for(int i=1;i<=pieces;++i)
    {
        const double t=double(i)/pieces;
        const auto b=i==pieces ? Node(BayEdge(s,side,true),s.main()) : curve.Stripe(side,t);
        const auto c=i==pieces ? last :
            Vertex{first.p+(last.p-first.p)*t,first.z+(last.z-first.z)*t};
        if(side>0)
        {
            if(rim.start>0) emit(a,d,c);
            if(rim.end>0) emit(a,c,b);
        }
        else
        {
            if(rim.start>0) emit(a,c,d);
            if(rim.end>0) emit(a,b,c);
        }
        a=b;
        d=c;
    }
}

// Barycentric rows double as a support plane. A layer check excludes the
// other carriageway when there is an overpass. At a merge use the top face.
struct Face
{
    Vertex origin;
    Point u,v,grade;
    bool upper;
    Kind kind;
    bool Contains(Point delta) const
    {
        const double a=delta.dot(u),b=delta.dot(v);
        return a>=-1.e-7 && b>=-1.e-7 && a+b<=1.0000001;
    }
};
struct Contact
{
    double height=-1.e6;
    const Face* surface=nullptr;
    explicit operator bool() const { return surface!=nullptr; }
};

struct Index
{
    struct Link { uint32_t cell; int id,previous; };
    std::vector<Face> faces;
    std::vector<Link> slots;
    std::vector<int> heads;
    static int Cell(double metres) { return int(std::floor(metres/12.)); }
    static uint32_t Key(int x,int y) { return (uint32_t(y)<<16)|(uint32_t(x)&65535u); }
    static uint32_t Bucket(uint32_t key) { return (key*2654435761u)>>15; }
    void Add(Vertex a,Vertex b,Vertex c,bool upper,Kind kind)
    {
        const Point ab=b.p-a.p,ac=c.p-a.p;
        const double det=ab.normal().dot(ac);
        if(std::abs(det)<1.e-8) return;
        const Point u=ac.normal()*(-1./det),v=ab.normal()*(1./det);
        const int id=int(faces.size());
        faces.push_back({a,u,v,u*(b.z-a.z)+v*(c.z-a.z),upper,kind});
        const int x0=Cell(std::min({a.p.x,b.p.x,c.p.x})-.00001),x1=Cell(std::max({a.p.x,b.p.x,c.p.x})+.00001);
        const int y0=Cell(std::min({a.p.y,b.p.y,c.p.y})-.00001),y1=Cell(std::max({a.p.y,b.p.y,c.p.y})+.00001);
        for(int y=y0;y<=y1;++y)
        for(int x=x0;x<=x1;++x)
        {
            const auto cell=Key(x,y);
            auto& first=heads[Bucket(cell)];
            slots.push_back({cell,id,first});
            first=int(slots.size())-1;
        }
    }
    Index():heads(1<<17,-1)
    {
        faces.reserve(90000);
        slots.reserve(550000);
        for(const auto& s:Roads())
        {
            Deck(s,[&](Vertex a,Vertex b,Vertex c) { Add(a,b,c,s.main(),Kind::Road); });
            if(const auto* bay=ServiceAt(s))
                Apron(s,bay->side,[&](Vertex a,Vertex b,Vertex c) { Add(a,b,c,s.main(),Kind::Apron); });
            Entrance(s,[&](Vertex a,Vertex b,Vertex c) { Add(a,b,c,s.main(),Kind::Entrance); });
            if(!s.bridge()) for(int side:{-1,1})
                Shoulder(s,side,[&](Vertex a,Vertex b,Vertex c) { Add(a,b,c,s.main(),Kind::Gravel); });
        }
        for(const auto& j:Intersection::Layout().links)
            Corner(j,[&](Vertex a,Vertex b,Vertex c) { Add(a,b,c,j.main,Kind::Join); });
    }
    Contact Find(Point p,bool upper) const
    {
        Contact result;
        const auto cell=Key(Cell(p.x),Cell(p.y));
        for(int i=heads[Bucket(cell)];i>=0;i=slots[i].previous)
        {
            const auto& item=slots[i];
            if(item.cell!=cell) continue;
            const auto& f=faces[item.id];
            const auto delta=p-f.origin.p;
            if(!f.Contains(delta) || (f.upper!=upper && DeckRise(p)>3.1)) continue;
            const double height=f.origin.z+f.grade.dot(delta);
            if(height>result.height) result={height,&f};
        }
        return result;
    }
};
inline const Index& Mesh()
{
    static const Index world;
    return world;
}
inline double Height(Point p,bool upper)
{
    const auto hit=Mesh().Find(p,upper);
    return hit ? hit.height : Surface(p,upper);
}
inline Point Grade(Point p,bool upper)
{
    // Estimate the sprung body's attitude across a wheelbase. The tyres
    // still use the exact triangle at each individual footprint.
    auto slope=[&](Point step) {
        return (Height(p+step,upper)-Height(p-step,upper)+
               .5*(Height(p+step*2.,upper)-Height(p-step*2.,upper)))/5.;
    };
    return {slope({1.25,0.}),slope({0.,1.25})};
}
// The spring moves along the car's local vertical. Find its intersection
// with the triangle rather than moving a wheel straight up a bank.
inline double Travel(Point patch,double base,Point up,double vertical,bool upper)
{
    const auto hit=Mesh().Find(patch,upper);
    if(!hit) return 0.;
    const double slope=vertical-hit.surface->grade.dot(up);
    if(slope<.5) return 0.;
    double travel=(hit.height-base)/slope;
    // A pointed crown can put the corrected contact on the next triangle.
    // One extra projection removes the step at the seam.
    if(std::abs(travel)>.008)
    {
        const auto next=Mesh().Find(patch+up*travel,upper);
        if(next && next.surface!=hit.surface)
            travel+=(next.height-base-vertical*travel)/std::max(.5,vertical-next.surface->grade.dot(up));
    }
    return Limit(travel,-.15,.15);
}
}
