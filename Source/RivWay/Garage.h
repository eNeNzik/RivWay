#pragma once
#include "DriveModel.h"
#include "Graphics.h"
#include "Speedlist.h"
#include <array>
#include <cstdint>

namespace RivWay
{
// Production benchmarks and model years are documented in Docs/Cars.md.
// Handling is the steady cornering limit in g. See Docs/Cars.md for which
// readings are test data vs estimates. Armour and boost are game parameters.
struct Vehicle
{
    const char *make, *model, *mesh;
    int year;
    double top, sprint, handling, stop, armour, nitro;
    double wheelbase, track, tyre, roof;
    int paint, price;
};
constexpr Vehicle Fleet[]={
    {"Porsche","Cayman S","Cayman",2013,283,5.00,1.03,34.8,270,5.2,2.475,1.53,.333,1.295,3,0},
    {"BMW","M3 GTS","GTS",2010,305,4.40,1.01,33.0,315,4.8,2.761,1.55,.341,1.39,1,14500},
    {"Mercedes-Benz","SLS AMG Black Series","SLS",2013,315,3.60,.98,36.3,340,4.6,2.68,1.68,.348,1.26,5,18000},
    {"Audi","R8 V10 plus","R8",2013,317,3.50,.96,35.5,310,5.0,2.65,1.62,.34,1.25,6,24000},
    {"Ferrari","458 Spider","Spider",2011,320,3.40,1.04,32.8,260,5.6,2.65,1.64,.343,1.211,0,32000},
    {"Ferrari","599 GTO","GTO",2010,335,3.35,1.02,32.5,330,5.0,2.75,1.65,.35,1.326,4,40000},
    {"Lamborghini","Aventador LP 700-4","Aventador",2011,350,2.90,.95,32.7,320,5.1,2.70,1.71,.355,1.136,7,52000},
    {"Porsche","918 Spyder","Hybrid",2013,345,2.60,1.10,34.1,285,5.8,2.73,1.64,.35,1.167,8,64000},
    {"McLaren","P1","P1",2013,350,2.80,1.09,30.2,280,6.0,2.67,1.63,.346,1.188,2,72000},
    {"Lamborghini","Veneno","Veneno",2013,355,2.80,1.07,31.5,300,5.4,2.70,1.74,.352,1.165,9,125000}
};
constexpr int CarCount=sizeof(Fleet)/sizeof(Vehicle);
constexpr uint32_t Paints[]={0xec2825,0xff640f,0xffc800,0x30a8e8,0x9c172b,0xf2f3f5,0x2656e2,
    0x9ad633,0xadb8c3,0x354155,0x17191f,0x05a298,0x7942ce,0xff477b};
constexpr int PaintCount=sizeof(Paints)/sizeof(uint32_t);
constexpr int StatCount=6, MaxLevel=5;
enum class Gadget : int { Pulse, Turbo, Emp, Jammer, Mine, Shield, Spikes, Count };
constexpr int GadgetCount=int(Gadget::Count), TechLimit=4;
struct Setup
{
    int paint=0, rims=0, stripe=0;
    std::array<int,StatCount> levels{};
    std::array<Gadget,2> slots{Gadget::Pulse,Gadget::Turbo};
    std::array<int,GadgetCount> tech{1,1,0,0,0,0,0};
    std::array<char,8> plate{"RIVWAY"};
    bool owned=false;

    int Price(int part) const
    {
        if(part<0 || part>=StatCount || levels[part]>=MaxLevel) return 0;
        constexpr int costs[]={1500,3500,6500,11000,18000};
        return costs[levels[part]];
    }
    int TechPrice(int index) const
    {
        if(index<0 || index>=GadgetCount || tech[index]>=TechLimit) return 0;
        constexpr int costs[]={2500,4000,8000,14000};
        return costs[tech[index]];
    }
    bool Equip(int which,Gadget item)
    {
        if(which<0 || which>1 || int(item)<0 || item>=Gadget::Count || tech[int(item)]==0) return false;
        if(slots[1-which]==item) std::swap(slots[0],slots[1]);
        else slots[which]=item;
        return true;
    }
};

struct Performance
{
    double top, sprint, handling, stop, armour, nitro;
    Tuning tune;

    double Stat(int i) const
    {
        const double values[]={top,sprint,handling,stop,armour,nitro};
        return values[i];
    }
    double Bar(int i) const
    {
        const double values[]={(top-130)/260,2.05/sprint,(handling-.44)/.82,23/stop,armour/475,nitro/10};
        return Limit(values[i],0,1);
    }
};
inline Performance BuildPerformance(int id,const Setup& car)
{
    const auto& spec=Fleet[id];
    const auto& level=car.levels;
    Performance p{spec.top+6*level[0],spec.sprint*(1-.04*level[1]),
        spec.handling+.03*level[2],spec.stop*(1-.045*level[3]),spec.armour+25*level[4],
        spec.nitro+.8*level[5],{}};
    p.top*=balance.speed;
    p.armour*=balance.armour;
    p.sprint/=balance.accel;
    p.stop/=balance.brakes;
    auto& t=p.tune;
    t.production=true;
    t.axle=spec.wheelbase;
    t.top=p.top;
    constexpr double hundred=100/3.6;
    t.acceleration=hundred/p.sprint;
    t.brake=hundred*hundred/(2*p.stop);
    t.response=155+90*(p.handling-.85);
    t.drift=36-26*(p.handling-.9);
    t.grip=6+6*(p.handling-.9);
    t.lateral=9.81*p.handling/(12.8-.032*t.drift);
    t.turnFactor*=balance.steering;
    t.reverse*=balance.reverse;
    t.coast*=balance.coast;
    t.lock*=balance.lock;
    t.response*=balance.response;
    t.fade*=balance.fade;
    t.drift*=balance.drift;
    t.grip*=balance.grip;
    return p;
}

constexpr int RecordCount=116;
struct Career
{
    int points=0, medals=0, wins=0, busts=0, escapes=0, contract=0;
    int bestSpeed=0, bestZone=0;
    std::array<int,RecordCount> stars{}, bestMs{};
    Speedlist lists;
    bool Choose(bool cop,int id)
    {
        if(!lists.Choose(cop,id)) return false;
        contract=lists.Card(cop,id).event;
        return true;
    }
    int Rank(bool cop) const { return std::min(60,1+std::max(points/15000,lists.Completed(cop))); }
};
struct Preferences
{
    int language=0; // Ukrainian, English, Russian
    bool miles=false,glitch=true;
    int effects=6; // Ten steps, zero mutes all in-game sounds.
    int graphics=Graphics::Initial;
    int tint=60;
};
struct Profile
{
    Preferences settings;
    int bank=25000, selected=0;
    bool police=false;
    std::array<Setup,CarCount> cars;
    std::array<Career,2> careers{};
    Profile()
    {
        for(int i=0;i<CarCount;++i)
        {
            cars[i].paint=Fleet[i].paint;
            cars[i].owned=Fleet[i].price==0;
        }
    }
    Setup& Current() { return cars[selected]; }
    const Setup& Current() const { return cars[selected]; }
    Career& Driver() { return careers[int(police)]; }
    const Career& Driver() const { return careers[int(police)]; }
    Performance Specs() const { return BuildPerformance(selected,Current()); }
    bool Select(int id)
    {
        if(id<0 || id>=CarCount) return false;
        if(!cars[id].owned)
        {
            if(bank<Fleet[id].price) return false;
            bank-=Fleet[id].price;
            cars[id].owned=true;
        }
        selected=id;
        return true;
    }
    bool Improve(int part)
    {
        const int cost=Current().Price(part);
        if(!cost || bank<cost) return false;
        bank-=cost;
        ++Current().levels[part];
        return true;
    }
    bool Research(int item)
    {
        const int cost=Current().TechPrice(item);
        if(!cost || bank<cost) return false;
        bank-=cost;
        ++Current().tech[item];
        return true;
    }
};
}
