// Run Tools/measure_world.py in Blender first. Clip actual solid LOD 0
// triangles against the swept height range over every triangle of asphalt,
// shared junctions, service bays and drivable shoulders.
#include "../Source/RivWay/Scenery.h"
#include "../Source/RivWay/Wildland.h"
#include "../Source/RivWay/Ridge.h"
#include "../Source/RivWay/Pavement.h"
#include "../Source/RivWay/PadLayout.h"
#include <unordered_map>
#include <fstream>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace
{
using namespace RivWay;
struct V
{
    double x=0,y=0,z=0;
    V operator+(V b) const { return {x+b.x,y+b.y,z+b.z}; }
    V operator-(V b) const { return {x-b.x,y-b.y,z-b.z}; }
    V operator*(double t) const { return {x*t,y*t,z*t}; }
    V abs() const { return {std::abs(x),std::abs(y),std::abs(z)}; }
    double dot(V b) const { return x*b.x+y*b.y+z*b.z; }
    V cross(V b) const { return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x}; }
    V unit() const { return *this*(1./std::sqrt(dot(*this))); }
};
struct Basis
{
    V pos,x,y,z;
    explicit Basis(const Placement& p)
    {
        const Point d{std::cos(p.heading),std::sin(p.heading)};
        pos={p.position.x,p.position.y,p.height};
        x=V{d.x,d.y,d.dot(p.grade)}.unit();
        z=V{-p.grade.x,-p.grade.y,1}.unit();
        y=z.cross(x)*p.sy;
        x=x*p.sx; z=z*p.sz;
    }
    V World(V v) const { return pos+x*v.x+y*v.y+z*v.z; }
    V Size(V v) const { return x.abs()*v.x+y.abs()*v.y+z.abs()*v.z; }
};
struct Bounds
{
    V centre,extent;
    V Axis() const
    {
        if(extent.x>extent.y && extent.x>extent.z) return {1,0,0};
        return extent.y>extent.z ? V{0,1,0} : V{0,0,1};
    }
};
struct Triangle { V a,b,c; };
struct Node
{
    Bounds bounds;
    int start,end,child=-1;
};
struct Tree
{
    std::vector<Triangle> faces;
    std::vector<Node> nodes;
    void Build(int k,int start,int end)
    {
        V low{1e8,1e8,1e8},high{-1e8,-1e8,-1e8};
        for(int i=start;i<end;++i)
        {
            const auto& f=faces[i];
            for(auto p:{f.a,f.b,f.c})
            {
                low={std::min(p.x,low.x),std::min(p.y,low.y),std::min(p.z,low.z)};
                high={std::max(p.x,high.x),std::max(p.y,high.y),std::max(p.z,high.z)};
            }
        }
        const Bounds box{(high+low)*.5,(high-low)*.5};
        nodes[k]={box,start,end};
        if(end-start<=8) return;
        const auto axis=box.Axis();
        const int split=(start+end)/2;
        std::nth_element(faces.begin()+start,faces.begin()+split,faces.begin()+end,[&](const Triangle& a,const Triangle& b) {
            return (a.a+a.b+a.c).dot(axis)<(b.a+b.b+b.c).dot(axis);
        });
        const int next=int(nodes.size());
        nodes[k].child=next;
        nodes.resize(next+2);
        Build(next,start,split);
        Build(next+1,split,end);
    }
    bool Read(const char* name,const char* folder="")
    {
        std::ifstream file(std::string("Saved/Scenery/Clearance/")+folder+name+".mesh",std::ios::binary);
        uint32_t data[3]{};
        file.read(reinterpret_cast<char*>(data),sizeof(data));
        if(!file || data[0]!=0x31305752 || data[1]>1000000 || data[2]>1000000) return false;
        std::vector<V> points;
        for(unsigned i=0;i<data[1];++i)
        {
            float p[3]{};
            file.read(reinterpret_cast<char*>(p),sizeof(p));
            points.push_back({p[0],p[1],p[2]});
        }
        for(unsigned i=0;i<data[2];++i)
        {
            uint32_t p[3]{};
            file.read(reinterpret_cast<char*>(p),sizeof(p));
            faces.push_back({points.at(p[0]),points.at(p[1]),points.at(p[2])});
        }
        if(!file || faces.empty()) return false;
        nodes.resize(1);
        Build(0,0,int(faces.size()));
        return true;
    }
};
struct Plane
{
    V v;
    double w;
    double F(V p) const { return p.dot(v)+w; }
    bool Outside(const Bounds& b) const { return F(b.centre)+b.extent.dot(v.abs())<0; }
};
constexpr double FastenerAllowance=.06;
struct Volume
{
    // If an entire mesh subtree projects into one of the matching
    // contact boxes, every point cut by the road prism will already be
    // covered. Use half-spaces in mesh coordinates to prove inclusion.
    Plane cover[4];
    bool masked=false;
    void Mask(const Basis& frame,V centre,bool upper)
    {
        Point p{centre.x,centre.y};
        double best=1.e9;
        RoadsideContact::World().Visit(p,p,[&](const RoadsideContact::Solid& s) {
            if(s.Round() || s.upper!=upper) return;
            const auto d=p-s.middle;
            const Point a=s.axis,b=s.axis.normal();
            const double gap=std::max(std::abs(d.dot(a))-s.length,std::abs(d.dot(b))-s.width);
            if(gap>=best || gap>.73) return;
            best=gap;
            auto side=[&](int k,Point n,double extent) {
                const V v={n.x,n.y,0};
                const V d0={frame.pos.x-s.middle.x,frame.pos.y-s.middle.y,0};
                const double margin=extent+FastenerAllowance-1.e-6;
                const V direction={v.dot(frame.x),v.dot(frame.y),v.dot(frame.z)};
                cover[k]={direction,margin+v.dot(d0)};
                cover[k+1]={direction*(-1.),margin-v.dot(d0)};
            };
            side(0,a,s.length);
            side(2,b,s.width);
            masked=true;
        });
    }
    bool Enclosed(const Bounds& box) const
    {
        for(const auto& side:cover)
            if(side.F(box.centre)<box.extent.dot(side.v.abs())) return false;
        return true;
    }
    Plane sides[6]{{},{},{},{},{},{{},1.}};
    Volume(const Basis& frame,Point p,double low,double high,double trim)
    {
        const V delta=frame.pos-V{p.x,p.y,0};
        auto load=[&](int k,V n,double w) {
            sides[k]={{n.dot(frame.x),n.dot(frame.y),n.dot(frame.z)},w+n.dot(delta)};
        };
        load(0,{0,0,1},-low); load(1,{0,0,-1},high);
        load(2,{1,0,0},trim); load(3,{-1,0,0},trim);
        load(4,{0,1,0},trim); load(5,{0,-1,0},trim);
    }
    Volume(const Basis& frame,const Pavement::Face& deck)
    {
        const V delta=frame.pos-V{deck.origin.p.x,deck.origin.p.y,deck.origin.z};
        auto load=[&](int k,Point n,double z,double w) {
            const V normal{n.x,n.y,z};
            sides[k]={{normal.dot(frame.x),normal.dot(frame.y),normal.dot(frame.z)},w+normal.dot(delta)};
        };
        load(0,deck.grade*(-1),1.,-.095);
        load(1,deck.grade,-1.,1.90);
        load(2,deck.u,0.,0.);
        load(3,deck.v,0.,0.);
        load(4,(deck.u+deck.v)*(-1),0.,1.);
    }
    template<class Callback> bool Clip(const Triangle& f,Callback& hit) const
    {
        V a[10]={f.a,f.b,f.c},b[10];
        V* p=a,*q=b;
        int n=3;
        for(const auto& plane:sides)
        {
            int m=0;
            auto last=p[n-1];
            double from=plane.F(last);
            for(int j=0;j<n;++j)
            {
                const double to=plane.F(p[j]);
                if((from<0)!=(to<0))
                    q[m++]=last+(p[j]-last)*(from/(from-to));
                if(to>=0) q[m++]=p[j];
                last=p[j]; from=to;
            }
            if(!m) return false;
            std::swap(p,q);
            n=m;
        }
        for(int j=0;j<n;++j) if(hit(p[j])) return true;
        return false;
    }
    template<class Callback> bool Any(const Tree& model,Callback& hit,int index=0) const
    {
        const auto& node=model.nodes[index];
        for(const auto& side:sides) if(side.Outside(node.bounds)) return false;
        if(masked && Enclosed(node.bounds)) return false;
        if(node.child>=0) return Any(model,hit,node.child) || Any(model,hit,node.child+1);
        for(int k=node.start;k<node.end;++k) if(Clip(model.faces[k],hit)) return true;
        return false;
    }
};

// Forecourt pump islands, crash barrels, rail ends and their existing
// contact sections may legitimately occupy part of the drivable polygon.
// The tolerance covers fasteners and rounded edging on the contacting face.
bool Covered(Point p,bool upper)
{
    constexpr double trim=FastenerAllowance;
    bool blocked=false;
    RoadsideContact::World().Visit(p,p,[&](const RoadsideContact::Solid& s) {
        if(blocked || (s.upper!=upper && DeckRise(p)>3.1)) return;
        const auto d=p-s.middle;
        if(s.Round()) blocked=d.dot(d)<(s.width+trim)*(s.width+trim);
        else blocked=std::abs(d.dot(s.axis))<s.length+trim && std::abs(d.dot(s.axis.normal()))<s.width+trim;
    });
    return blocked;
}

// Converse of the driving-clearance test. Start at the physical edge
// and look for a visible contact surface. Only objects that also render
// in the shipping driving mode participate. A tall sign or the landscape
// behind a gap must not pass as a guardrail.
struct Sight
{
    using Grid=RoadsideContact::Grid;
    struct Item { const Tree* mesh; Basis frame; };
    std::vector<Item> items;
    std::unordered_map<uint32_t,std::vector<size_t>> cells;
    Tree unit,ground[2];
    void Add(const Tree& model,const Placement& pose)
    {
        const Basis frame(pose);
        const auto& box=model.nodes[0].bounds;
        const auto extent=frame.Size(box.extent)+V{.15,.15,.15},centre=frame.World(box.centre);
        for(int y=Grid::Cell(centre.y-extent.y);y<=Grid::Cell(centre.y+extent.y);++y)
        for(int x=Grid::Cell(centre.x-extent.x);x<=Grid::Cell(centre.x+extent.x);++x)
            cells[Grid::Key(x,y)].push_back(items.size());
        items.push_back({&model,frame});
    }
    Sight(const std::array<Tree,int(Prefab::Count)>& models,int level)
    {
        for(double sign:{-.5,.5})
        {
            for(int k=0;k<3;++k)
            {
                auto pt=[&](double x,double y) {
                    return k==0 ? V{x,y,sign} : k==1 ? V{x,sign,y} : V{sign,x,y};
                };
                const auto a=pt(-.5,-.5),b=pt(.5,-.5),c=pt(.5,.5),d=pt(-.5,.5);
                unit.faces.push_back({a,b,c});
                unit.faces.push_back({a,d,c});
            }
        }
        unit.nodes.resize(1);
        unit.Build(0,0,int(unit.faces.size()));
        BuildPad([&](const Part& p) {
            if(p.physicsOnly || p.kind!=0 || p.height>1.2) return;
            const auto a=p.yaw*Pi/180.;
            const Point pitch=Point{std::cos(a),std::sin(a)}*std::tan(p.pitch*Pi/180.);
            Add(unit,Placement{Prefab::Count,{p.x,p.y},p.z,a,pitch,p.length,p.width,p.height});
        },false);
        auto place=[&](const Placement& p) {
            if(p.model==Prefab::CrashDrum || p.model==Prefab::Fuel ||
               p.model==Prefab::WorkStrip || p.model==Prefab::HazardStrip ||
               (p.model>=Prefab::WBeam && p.model<=Prefab::SlateWall))
                Add(models[int(p.model)],p);
        };
        for(const auto& p:SiteSockets()) place(p);
        VergeKit::Build(place);
        for(const auto& p:Wayside::Layout().parts) place(p);
        for(const auto& p:Street::Components()) place(p);
        if(level) return;
        // Express the rendered bank triangles in height above crossfall.
        for(const auto& s:Roads()) for(int side:{-1,1})
        {
            if(!EdgeOf(s,side).Raised()) continue;
            auto& faces=ground[s.main()].faces;
            BankStrip(s,side).Each([&](int,const auto& a,const auto& b) {
                auto v=[](auto x){ return V{x.p.x,x.p.y,x.rise}; };
                const double lip=RoadsideContact::Lip;
                for(int k=0;k<BankStrip::Steps;++k)
                {
                    const auto a0=v(a.row[k]),a1=v(a.row[k+1]),b0=v(b.row[k]),b1=v(b.row[k+1]);
                    auto add=[&](V l,V m,V n) {
                        if(std::min({l.z,m.z,n.z})<=lip && std::max({l.z,m.z,n.z})>=lip)
                            faces.push_back({l,m,n});
                    };
                    add(a0,b0,b1);
                    add(a0,a1,b1);
                }
            });
        }
        for(auto& tree:ground) if(!tree.faces.empty())
        {
            tree.nodes.resize(1);
            tree.Build(0,0,int(tree.faces.size()));
        }
    }
    bool Seen(Point p,const RoadsideContact::Solid& wall,double trim) const
    {
        auto hit=[](V) { return true; };
        if(wall.kind==RoadsideContact::PartKind::Bank)
        {
            const auto& model=ground[wall.upper];
            const Basis frame(Placement{Prefab::Count,{},0,0});
            const double lip=RoadsideContact::Lip;
            return !model.nodes.empty() && Volume(frame,p,lip-.001,lip+.001,trim).Any(model,hit);
        }
        const auto cell=cells.find(Grid::Key(Grid::Cell(p.x),Grid::Cell(p.y)));
        if(cell==cells.end()) return false;
        const auto z=Pavement::Height(p,wall.upper);
        for(auto j:cell->second)
        {
            const auto& obj=items[j];
            if(Volume(obj.frame,p,z+.079,z+1.9,trim).Any(*obj.mesh,hit)) return true;
        }
        return false;
    }
};

int ConfirmContacts(const std::array<Tree,int(Prefab::Count)>& models,int level=0)
{
    using enum RoadsideContact::PartKind;
    constexpr const char* names[]={"Rail","End","Wall","Bank","Curb","Divider","Barrel","Island","Column","Pump","Post"};
    std::printf("Testing visible contacts at LOD %d\n",level);
    const Sight shown(models,level);
    auto unchanged=[level](auto type) { return level && (type==Bank || type==Curb); };
    int count[std::size(names)]{},issues[std::size(names)]{},problems=0;
    for(const auto& s:RoadsideContact::World().blocks)
    {
        if(unchanged(s.kind)) continue;
        const int k=int(s.kind);
        const auto f=s.axis,n=f.normal();
        auto check=[&](Point p) {
            ++count[k];
            if(shown.Seen(p,s,s.kind==Bank ? .002 : .05)) return;
            if(++issues[k]<=6)
                std::printf("unseen %s at %.3f %.3f delta %.3f %.3f half %.3f %.3f z %.3f layer %d\n",names[k],
                    p.x,p.y,(p-s.middle).dot(f),(p-s.middle).dot(n),s.length,s.width,Pavement::Height(p,s.upper),s.upper);
            ++problems;
        };
        if(s.Round())
        {
            for(int j=0;j<16;++j) check(s.middle+Point{std::cos(Pi*j/8),std::sin(Pi*j/8)}*s.width);
            continue;
        }
        auto line=[&](Point a,Point axis,double radius) {
            const int steps=1+int(radius*11.);
            for(int j=0;j<=steps;++j) check(a+axis*((2.*j/steps-1)*std::max(0.,radius-.023)));
        };
        // Banks, walls and beams face one side. All faces of a free
        // standing fixture, a crash cushion or a pump are approachable.
        line(s.middle-n*s.width,f,s.length);
        if(s.kind==Rail || s.kind==Wall || s.kind==Bank) continue;
        line(s.middle+n*s.width,f,s.length);
        for(double sign:{-1.,1.}) line(s.middle+f*(sign*s.length),n,s.width);
    }
    for(int j=0;j<int(std::size(names));++j)
    {
        if(unchanged(RoadsideContact::PartKind(j))) continue;
        std::printf("visible %-10s %d probes, %d misses\n",names[j],count[j],issues[j]);
        if(!count[j]) ++problems;
    }
    return problems;
}

int Inspect(unsigned seed,const std::array<Tree,int(Prefab::Count)>& models,bool fixed)
{
    const auto& road=Pavement::Mesh();
    std::array<int,int(Prefab::Count)> issues{};
    int placed=0,reviewed=0,problems=0;
    std::vector<int> visited(road.faces.size());
    auto check=[&](const Placement& p) {
        const int model=int(p.model);
        const auto& tree=models[model];
        if(tree.nodes.empty()) return;
        ++placed;
        const Basis frame(p);
        const auto& box=tree.nodes[0].bounds;
        const auto extent=frame.Size(box.extent),centre=frame.World(box.centre);
        const int left=road.Cell(centre.x-extent.x),right=road.Cell(centre.x+extent.x);
        const int bottom=road.Cell(centre.y-extent.y),top=road.Cell(centre.y+extent.y);
        for(int y=bottom;y<=top;++y)
        for(int x=left;x<=right;++x)
        {
            const auto key=road.Key(x,y);
            for(int i=road.heads[road.Bucket(key)];i>=0;i=road.slots[i].previous)
            {
                const auto& link=road.slots[i];
                if(link.cell!=key || visited[link.id]==placed) continue;
                visited[link.id]=placed;
                const auto& face=road.faces[link.id];
                if(std::abs(face.origin.z-centre.z)>extent.z+21.) continue;
                ++reviewed;
                Volume prism(frame,face);
                if(tree.faces.size()>64) prism.Mask(frame,centre,face.upper);
                auto hit=[&](V local)
                {
                    const auto world=frame.World(local);
                    const Point at{world.x,world.y};
                    if(Covered(at,face.upper)) return false;
                    const auto floor=road.Find(at,face.upper);
                    if(!floor || world.z-floor.height<.094) return false;
                    const auto near=DrivingRoad(at,face.upper);
                    if(issues[model]++<4)
                        std::printf("clip %-16s origin %.2f %.2f point %.3f %.3f height %.3f offset %.3f route %d surface %d\n",
                            Prefabs[model].name,p.position.x,p.position.y,at.x,at.y,world.z-floor.height,
                            near.distance-near.halfWidth,near.segment->route,int(face.kind));
                    ++problems;
                    return true;
                };
                if(prism.Any(tree,hit)) return;
            }
        }
    };
    if(fixed) BuildFixedIsland(check);
    else
    {
        PlantIsland({seed,1.},check);
        Wildland::Plant({seed,1.},check);
        Ridge::Mantles([&](const Understory::Plot& sheet,int,bool portal){
            Ridge::Grow(sheet,portal,{seed,1.},check);
        });
    }
    for(int i=0;i<int(Prefab::Count);++i)
        if(issues[i]) std::printf("found %-14s %d\n",Prefabs[i].name,issues[i]);
    if(fixed) std::printf("fixed scenery");
    else std::printf("seed %u",seed);
    std::printf(", %d solid placements, %d candidate faces, %d unprotected overlaps\n",placed,reviewed,problems);
    return problems;
}
}
int main(int argc,char** argv)
{
    std::array<Tree,int(Prefab::Count)> models;
    std::setvbuf(stdout,nullptr,_IONBF,0);
    for(int i=0;i<int(Prefab::Count);++i)
    {
        const auto& model=Prefabs[i];
        if(std::string(model.group)=="Ground") continue;
        if(!models[i].Read(model.name))
        {
            std::printf("Missing mesh %s, first run Tools/measure_world.py in Blender\n",model.name);
            return 1;
        }
    }
    int issues=ConfirmContacts(models);
    for(int level:{1,2})
    {
        std::array<Tree,int(Prefab::Count)> simplified;
        for(int k=0;k<int(Prefab::Count);++k)
        {
            const auto model=Prefab(k);
            if(model!=Prefab::Fuel && model!=Prefab::CrashDrum &&
               model!=Prefab::WorkStrip && model!=Prefab::HazardStrip &&
               (model<Prefab::WBeam || model>Prefab::SlateWall)) continue;
            if(!simplified[k].Read(Prefabs[k].name,level==1 ? "LOD1/" : "LOD2/"))
            {
                std::printf("Missing contact LOD %d for %s, run Tools/measure_world.py\n",level,Prefabs[k].name);
                return 1;
            }
        }
        issues+=ConfirmContacts(simplified,level);
    }
    issues+=Inspect(0,models,true);
    if(argc==1) issues+=Inspect(392,models,false);
    for(int i=1;i<argc;++i) issues+=Inspect(unsigned(std::atoi(argv[i])),models,false);
    std::puts(issues ? "Clearance FAIL" : "Clearance PASS");
    return int(issues>0);
}
