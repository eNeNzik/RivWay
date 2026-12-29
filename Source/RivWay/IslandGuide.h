#pragma once
#include "RoadSession.h"
#include <queue>

namespace RivWay
{
struct IslandGuide
{
    static constexpr int Count=EventCount+StationCount;
    static constexpr int Filters=8;
    static Lane At(int id,bool police=false)
    {
        return id<EventCount ? StartLine(id,police) : Roadside()[GarageCount+id-EventCount].lane;
    }
    static Point Location(int id,bool police=false)
    {
        return id>=EventCount ? ServiceBays()[id-EventCount].Pump() : At(id,police).Centre();
    }
    static bool Matches(const Profile& p,int filter,int id)
    {
        if(id<0 || id>=Count) return false;
        if(id>=EventCount) return filter==0 || filter==6;
        const auto& e=Events[id];
        if(!e.Available(p.police)) return false;
        switch(filter)
        {
            case 1: return p.police ? e.kind==Event::Intercept : e.kind==Event::Race || e.kind==Event::Duel;
            case 2: return e.kind==Event::Sweep || e.kind==Event::Pursuit;
            case 3: return e.kind==Event::Trial || e.kind==Event::Response;
            case 4: return p.police ? e.tier==3 : e.kind==Event::Escape;
            case 5: return e.kind==Event::Cruise;
            case 6: return false;
            case 7: return e.kind!=Event::Cruise && !p.Driver().stars[id];
            default: return true;
        }
    }
    int pin=0,filter=0;
    Point centre{},target{};
    double zoom=1.22,desired=1.22,age=0;
    bool atPlayer=false,patrol=false,freeAim=false;
    Point cursor{},displayed{};
    double selection=1.;
    double settle=0;
    bool RouteOnly() const { return pin>=EventCount || Events[pin].kind==Event::Cruise; }
    // Offsets are display-only. Navigation, trigger radii and GPS stay on
    // the exact centreline. Compute the same layout for drawing and picking.
    struct Marker
    {
        int id;
        Point anchor,pos;
        double size,radius;
    };
    struct Layout
    {
        std::array<Marker,Count> pins{};
        int count=0;
    };
    Layout Arrange(const Profile& p,Point focus) const
    {
        Layout result;
        const double detail=Smooth((zoom-.48)/.49);
        for(int id=0;id<Count;++id)
        {
            if(!Matches(p,filter,id) || (id==pin && !atPlayer && !freeAim)) continue;
            const auto centreline=(Plan(Location(id,p.police))-centre)*zoom;
            if(atPlayer && (centreline-focus).length()<16) continue;
            const bool service=id>=EventCount;
            const bool house=!service && Events[id].kind==Event::Cruise;
            const double size=(service ? 9.75 : house ? 14 : 12)*(.78+.22*detail);
            const double radius=size+(house || p.Driver().contract==id ? 4 : 1.5);
            result.pins[result.count++]={id,centreline,centreline,size,radius};
        }
        // Resolve close pairs symmetrically. With no accumulated displacement
        // the layout is deterministic during continuous pans and zooms.
        for(int pass=0;pass<6;++pass)
        {
            bool adjusted=false;
            for(int i=0;i<result.count;++i)
            {
                auto& a=result.pins[i];
                for(int j=0;j<i;++j)
                {
                    auto& b=result.pins[j];
                    const double gap=a.radius+b.radius+1.5;
                    const Point delta=a.pos-b.pos;
                    if(delta.dot(delta)>=gap*gap) continue;
                    const double length=delta.length();
                    const auto move=length>.01 ? delta*(.5*(gap-length)/length) : Point{gap*.5,0};
                    a.pos=a.pos+move;
                    b.pos=b.pos-move;
                    adjusted|=length<gap-.03;
                }
                const auto from=a.pos-focus;
                const double clear=a.radius+23+6*detail;
                if(!freeAim && from.dot(from)<clear*clear)
                {
                    const auto length=from.length();
                    a.pos=focus+(length>.01 ? from*(clear/length) : Point{clear,0});
                    adjusted|=length<clear-.03;
                }
            }
            if(!adjusted) break;
        }
        return result;
    }
    void Focus(int id)
    {
        if(id<0 || id>=Count) return;
        freeAim=false;
        settle=0;
        pin=id;
        atPlayer=false;
        cursor=target=Plan(Location(id,patrol));
        age=0;
    }
    void Open(int id,const Car* car,bool police=false)
    {
        patrol=police;
        filter=0;
        Focus(id);
        if(car) { atPlayer=true; target=Plan({car->x,car->y}); }
        displayed=cursor=centre=target;
        selection=1.;
        zoom=.64;
        desired=1.24;
    }
    bool ChangeFilter(const Profile& p,int next)
    {
        next=(next+Filters)%Filters;
        int best=-1;
        double distance=1e9;
        for(int i=0;i<Count;++i) if(Matches(p,next,i))
        {
            const double d=(Plan(Location(i,p.police))-target).length();
            if(d<distance) { distance=d; best=i; }
        }
        if(best<0) return false;
        filter=next;
        Focus(best);
        return true;
    }
    void Step(const Profile& p,int direction)
    {
        int n=pin;
        for(int j=0;j<Count;++j)
        {
            n=(n+direction+Count)%Count;
            if(Matches(p,filter,n)) { Focus(n); return; }
        }
    }
    // Cursor and edge scrolling share the same screen-speed at all zooms.
    void Aim(double x,double y,double dt)
    {
        const double length=std::hypot(x,y);
        if(length<.01) return;
        if(!freeAim) cursor=displayed;
        freeAim=true;
        atPlayer=false;
        settle=.12;
        const double step=360.*dt/(zoom*std::max(1.,length));
        cursor.x=Limit(cursor.x+x*step,0.,1536.);
        cursor.y=Limit(cursor.y+y*step,0.,1024.);
        const Point gap=cursor-centre;
        target={cursor.x-Limit(gap.x,-236./zoom,236./zoom),
                cursor.y-Limit(gap.y,-138./zoom,138./zoom)};
    }
    bool Snap(const Profile& profile,double dt)
    {
        if(!freeAim || settle<=0) return false;
        settle-=dt;
        if(settle>0) return false;
        const auto aim=(cursor-centre)*zoom;
        const auto layout=Arrange(profile,aim);
        double nearest=32.;
        int id=-1;
        for(int n=0;n<layout.count;++n)
        {
            const auto& mark=layout.pins[n];
            const double gap=(mark.pos-aim).length();
            if(gap<nearest) { nearest=gap; id=mark.id; }
        }
        if(id<0) return false;
        Focus(id);
        return true;
    }
    void Pan(double dx,double dy)
    {
        settle=0.;
        target.x=Limit(target.x+dx/zoom,0,1536);
        target.y=Limit(target.y+dy/zoom,0,1024);
    }
    void Magnify(double factor)
    {
        desired=Limit(desired*factor,.48,3.7);
    }
    void Update(double dt)
    {
        age+=dt;
        // A separate display position lets snap and Enter use exact map
        // coordinates while the ring glides to the newly selected pin.
        displayed=displayed+(cursor-displayed)*(1.-std::exp(-dt*(freeAim ? 21. : 13.)));
        selection+=((freeAim ? 0. : 1.)-selection)*(1.-std::exp(-dt*14.));
        centre=centre+(target-centre)*(1-std::exp(-dt*10.8));
        const double gap=(target-centre).length();
        const double z=desired-(desired-.48)*Smooth(gap/410)*.65;
        zoom+=(z-zoom)*(1-std::exp(-dt*10));
    }
};

// A route is made of actual lane segments. A* only changes roads at shared
// junctions, using the same elevation-aware topology as the traffic planner.
struct Guidance
{
    std::vector<Point> path;
    int goal=-1;
    double length=0,refresh=0;
    bool patrol=false,direct=false;
    Lane finishLane;
    bool Build(Lane origin,int destination,bool police=false)
    {
        patrol=police;
        direct=false;
        if(destination<0 || destination>=IslandGuide::Count) { *this={}; return false; }
        return FindRoad(origin,IslandGuide::At(destination,patrol),destination);
    }
    // A free-roam finish is a lane coordinate, never a fake island pin.
    bool ToFinish(Lane origin,Lane end)
    {
        patrol=false;
        direct=true;
        finishLane=end;
        return FindRoad(origin,end,-1);
    }
private:
    bool FindRoad(Lane origin,Lane end,int destination)
    {
        path.clear();
        length=0;
        goal=-1;
        refresh=direct ? .72 : 1.4;
        const auto finish=end.Centre();
        const int count=int(Roads().size())*2;
        std::vector<int> parent(count,-1);
        std::vector<double> cost(count,1.e12);
        using Node=std::pair<double,int>;
        std::priority_queue<Node,std::vector<Node>,std::greater<Node>> open;
        const auto begin=origin.Centre();
        for(int i=0;i<2;++i)
        {
            cost[origin.edge]=-origin.offset;
            open.emplace(-origin.offset,origin.edge);
            origin.Reverse();
        }
        while(!open.empty())
        {
            auto [key,edge]=open.top(); open.pop();
            const Lane l{edge};
            if(key>cost[edge]+(l.Centre()-finish).length()+.0001) continue;
            if(edge/2==end.edge/2)
            {
                const double offset=edge==end.edge ? end.offset : l.Road().length-end.offset;
                if(cost[edge]+offset<-.0001) continue;
                goal=destination;
                length=std::max(0.,cost[edge]+offset);
                path.push_back(finish);
                for(int here=edge;parent[here]>=0;here=parent[here])
                    path.push_back(Lane{here}.Centre());
                path.push_back(begin);
                std::reverse(path.begin(),path.end());
                if(destination>=EventCount)
                {
                    // Start turning at the mouth, not across the divider.
                    const auto& bay=ServiceBays()[destination-EventCount];
                    const Point shift=bay.Pump()-finish;
                    if(length<70)
                    {
                        // Coming from beside the splitter, follow the road to
                        // the near end of the fence before returning via the bay.
                        const auto lane=IslandGuide::At(destination,patrol);
                        const double sign=bay.Along(begin)>0 ? 1. : -1.;
                        path={begin,lane.Ahead(sign*52).Centre(),lane.Ahead(sign*71).At(bay.edge+1),
                              lane.Ahead(sign*48).At(bay.edge+6),bay.Pump()};
                    }
                    else
                    {
                        double remaining=0;
                        for(size_t i=path.size()-1;i>0 && remaining<110;--i)
                        {
                            const double span=(path[i]-path[i-1]).length();
                            path[i]=path[i]+shift*Smooth((100-remaining)/68);
                            remaining+=span;
                        }
                    }
                    length=0;
                    for(size_t i=1;i<path.size();++i) length+=(path[i]-path[i-1]).length();
                }
                return true;
            }
            const double distance=cost[edge]+l.Road().length;
            for(const int next:l.Options())
                if(distance+.0001<cost[next])
                {
                    parent[next]=edge;
                    cost[next]=distance;
                    open.emplace(distance+(Lane{next}.Centre()-finish).length(),next);
                }
        }
        return false;
    }
public:
    bool Active() const { return (direct || goal>=0) && path.size()>1; }
    // A turn cue follows the road ahead. A distant final destination may
    // lie on the other side of a mountain or beyond several switchbacks.
    Point Ahead(double metres) const
    {
        if(path.empty()) return {};
        if(metres<=0) return path.front();
        for(size_t i=1;i<path.size();++i)
        {
            const Point delta=path[i]-path[i-1];
            const double span=delta.length();
            if(metres<=span) return path[i-1]+delta*(metres/span);
            metres-=span;
        }
        return path.back();
    }
    void Update(const Car& driver,double dt)
    {
        if(!Active()) return;
        refresh-=dt;
        const auto p=Point{driver.x,driver.y};
        const auto end=direct ? finishLane : IslandGuide::At(goal,patrol);
        const bool bay=goal>=EventCount;
        const double gapToEnd=(p-(direct ? end.Centre() : IslandGuide::Location(goal,patrol))).length();
        if(!direct && (bay ? Roadside()[GarageCount+goal-EventCount].AtPump(driver)
               : gapToEnd<33 && (driver.mainRoad==end.Road().main() || DeckRise(p)<4)))
        {
            *this={};
            return;
        }
        if(bay && gapToEnd<70)
        {
            const auto& pump=ServiceBays()[goal-EventCount];
            if((p-pump.origin).dot(pump.forward.normal())>pump.edge+1.4)
            {
                path={p,pump.Pump()};
                length=gapToEnd;
                return;
            }
        }
        if(refresh<=0)
        {
            if(direct) ToFinish(Lane::Aligned(driver),finishLane);
            else Build(Lane::Under(driver),goal,patrol);
            return;
        }
        // Keep the ribbon attached to the road below the car between A* runs.
        // Search a short prefix only, so a later crossing cannot skip a loop.
        double nearest=20,used=0,walk=0;
        size_t segment=0;
        Point closest=path.front();
        for(size_t i=1;i<path.size() && walk<205;++i)
        {
            const auto delta=path[i]-path[i-1];
            const auto dist=delta.length();
            if(dist<.001) continue;
            const double t=Limit((p-path[i-1]).dot(delta)/(dist*dist),0,1);
            const Point q=path[i-1]+delta*t;
            const double gap=(p-q).length();
            if(gap<nearest)
            {
                nearest=gap;
                used=walk+dist*t;
                segment=i-1;
                closest=q;
            }
            walk+=dist;
        }
        if(direct && nearest>=20. && refresh<.55)
        {
            ToFinish(Lane::Aligned(driver),finishLane);
            return;
        }
        if(used>.001)
        {
            path.erase(path.begin(),path.begin()+segment);
            path.front()=closest;
            length=std::max(0.,length-used);
        }
    }
};
}
