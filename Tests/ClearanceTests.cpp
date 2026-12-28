// Run Tools/measure_world.py in Blender first. Clip actual solid LOD 0
// triangles against the swept height range over every triangle of asphalt,
// shared junctions, service bays and drivable shoulders.
#include "../Source/RivWay/Scenery.h"
#include "../Source/RivWay/Pavement.h"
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
    bool Read(const char* name)
    {
        std::ifstream file(std::string("Saved/Scenery/Clearance/")+name+".mesh",std::ios::binary);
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
struct Volume
{
    Plane sides[5];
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
    constexpr double trim=.06;
    bool blocked=false;
    RoadsideContact::World().Visit(p,p,[&](const RoadsideContact::Solid& s) {
        if(blocked || (s.upper!=upper && DeckRise(p)>3.1)) return;
        const auto d=p-s.middle;
        if(s.Round()) blocked=d.dot(d)<(s.width+trim)*(s.width+trim);
        else blocked=std::abs(d.dot(s.axis))<s.length+trim && std::abs(d.dot(s.axis.normal()))<s.width+trim;
    });
    return blocked;
}

int Inspect(unsigned seed,const std::array<Tree,int(Prefab::Count)>& models)
{
    const auto& road=Pavement::Mesh();
    std::array<int,int(Prefab::Count)> issues{};
    int placed=0,reviewed=0,problems=0;
    std::vector<int> visited(road.faces.size());
    AssembleIsland({seed,1.},[&](const Placement& p) {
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
                const Volume prism(frame,face);
                auto hit=[&](V local)
                {
                    const auto world=frame.World(local);
                    const Point at{world.x,world.y};
                    const auto floor=road.Find(at,face.upper);
                    if(!floor || world.z-floor.height<.094 || Covered(at,face.upper)) return false;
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
    });
    for(int i=0;i<int(Prefab::Count);++i)
        if(issues[i]) std::printf("found %-14s %d\n",Prefabs[i].name,issues[i]);
    std::printf("seed %u, %d solid placements, %d candidate faces, %d unprotected overlaps\n",seed,placed,reviewed,problems);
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
    int issues=0;
    if(argc==1) issues=Inspect(392,models);
    for(int i=1;i<argc;++i) issues+=Inspect(unsigned(std::atoi(argv[i])),models);
    std::puts(issues ? "Clearance FAIL" : "Clearance PASS");
    return int(issues>0);
}
