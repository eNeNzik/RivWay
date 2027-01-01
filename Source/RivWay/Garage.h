#pragma once
#include "DriveModel.h"
#include "Graphics.h"
#include "Speedlist.h"
#include "CivilFleet.h"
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
    int cylinders, redline;
    double resonance;
};
constexpr Vehicle Fleet[]={
    // Racer hideout. The first vehicle in each career is issued free.
    {"Dodge","Challenger R/T Scat Pack","Challenger",2020,270,5.1,0.98,35.9,320,4.9,2.951,1.653,0.361,1.459,1,0,8,6400,1.012},
    {"BMW","M4 Competition","M4",2021,290,3.9,1.03,33.2,305,5.1,2.857,1.612,0.343,1.393,6,60000,6,7200,1.093},
    {"Porsche","911 GT3","GT3",2022,318,3.4,1.16,30.6,285,5.4,2.457,1.589,0.35,1.279,3,100000,6,9000,1.171},
    {"Audi","RS 5 Sportback Competition","RS5",2023,290,3.8,1.04,33.5,335,5.4,2.826,1.593,0.335,1.399,0,145000,6,6800,1.105},
    {"Chevrolet","Corvette Stingray Z51","Stingray",2020,296,3.1,1.03,32.5,312,5.5,2.722,1.617,0.347,1.234,2,220000,8,6600,1.077},
    {"Pagani","Huayra Roadster BC","Huayra",2020,350,3,1.1,31.7,282,5.6,2.795,1.686,0.36,1.169,5,330000,12,6700,0.874},
    {"Ferrari","F8 Tributo","F8",2020,340,2.9,1.08,32,303,5.7,2.65,1.647,0.351,1.206,0,480000,8,8000,1.177},
    {"McLaren","750S","M750",2024,332,2.8,1.11,30.8,290,5.9,2.67,1.637,0.344,1.193,1,680000,8,8500,1.118},
    {"Bugatti","Chiron Super Sport","Chiron",2022,440,2.4,1.05,33.7,350,5.4,2.711,1.694,0.352,1.212,8,960000,16,7100,0.832},
    {"Lamborghini","Revuelto","Revuelto",2024,350,2.5,1.12,30.9,337,6,2.779,1.711,0.367,1.16,1,1400000,12,9500,0.973},
    // Mobile command post, in the same manufacturer order.
    {"Dodge","Charger Scat Pack","Charger",2020,282,4.5,0.98,35.2,340,4.8,3.048,1.659,0.361,1.478,5,0,8,6400,0.989},
    {"BMW","M5 Competition","M5",2021,305,3.3,1.02,33.7,318,5,2.982,1.611,0.351,1.469,6,60000,8,7200,0.934},
    {"Porsche","Panamera Turbo S","Panamera",2021,315,3.1,1.01,33.1,326,5.3,2.95,1.663,0.357,1.427,4,100000,8,6800,1.011},
    {"Audi","RS 6 Avant","RS6",2021,305,3.6,1,34.5,345,5.4,2.929,1.66,0.366,1.487,0,145000,8,6800,0.907},
    {"Chevrolet","Corvette ZR1","ZR1",2019,341,3,1.13,31.5,317,5.5,2.71,1.606,0.34,1.234,2,220000,8,6600,1.054},
    {"Pagani","Utopia","Utopia",2024,350,3,1.08,31.9,292,5.6,2.795,1.68,0.36,1.169,9,330000,12,6700,0.902},
    {"Ferrari","812 Competizione","F812",2022,340,2.85,1.11,30.9,310,5.8,2.72,1.658,0.354,1.276,2,480000,12,9500,1.032},
    {"McLaren","Senna","Senna",2019,335,2.8,1.21,29.6,295,6,2.67,1.653,0.34,1.195,1,680000,8,8500,1.099},
    {"Bugatti","Divo","Divo",2020,380,2.4,1.12,32.3,350,5.6,2.711,1.694,0.352,1.212,9,960000,16,6700,0.804},
    {"Lamborghini","Huracán STO","STO",2021,310,3,1.15,30,314,5.9,2.62,1.658,0.343,1.22,3,1400000,10,8500,1.192}
};
constexpr int CarCount=sizeof(Fleet)/sizeof(Vehicle);
constexpr int ModelsPerCareer=10;
static_assert(CarCount==2*ModelsPerCareer);
constexpr int BodyCount=CarCount+CivilModels;
constexpr double AxleSpacing(int model)
{
    return model<CarCount ? Fleet[model].wheelbase : CivilFleet[model-CarCount].wheelbase;
}
constexpr double RollingRadius(int model)
{
    return model<CarCount ? Fleet[model].tyre : CivilFleet[model-CarCount].tyre;
}
constexpr int FirstCar(bool police) { return police ? ModelsPerCareer : 0; }
constexpr bool InGarage(bool police,int id)
{
    return id>=FirstCar(police) && id<FirstCar(police)+ModelsPerCareer;
}
// The two career ranges have separate purchase records and tuning.
constexpr int GarageSize(bool) { return ModelsPerCareer; }
constexpr bool CanDrive(bool police,int id) { return InGarage(police,id); }
constexpr int GarageIndex(bool police,int model) { return model-FirstCar(police); }
constexpr int GarageCar(bool police,int slot) { return FirstCar(police)+slot; }
constexpr int BrowseCar(bool police,int id,int step)
{
    if(!CanDrive(police,id)) return FirstCar(police);
    const int slot=GarageIndex(police,id);
    return GarageCar(police,slot+std::clamp(step,-slot,GarageSize(police)-1-slot));
}
constexpr uint32_t Paints[]={0xec2825,0xff640f,0xffc800,0x30a8e8,0x9c172b,0xf2f3f5,0x2656e2,
    0x9ad633,0xadb8c3,0x354155,0x17191f,0x05a298,0x7942ce,0xff477b};
constexpr int PaintCount=sizeof(Paints)/sizeof(uint32_t);
constexpr int StatCount=6, MaxLevel=5;
enum class Gadget : int { Pulse, Turbo, Emp, Jammer, Mine, Shield, Spikes, Count };
constexpr int GadgetCount=int(Gadget::Count), TechLimit=4;
constexpr int PursuitLimit=3;
constexpr bool PursuitItem(int id) { return id==int(Gadget::Pulse) || id==int(Gadget::Spikes); }
struct Setup
{
    int paint=0, rims=0, stripe=0;
    std::array<int,StatCount> levels{};
    std::array<Gadget,2> slots{Gadget::Pulse,Gadget::Turbo};
    std::array<int,GadgetCount> tech{1,1,0,0,0,0,0};
    std::array<char,8> plate{"RIVWAY"};
    bool owned=false;

    void PatrolKit()
    {
        // Old profiles shipped with a free turbo and a placeholder pulse.
        if(!PursuitItem(int(slots[0])) || !PursuitItem(int(slots[1])))
        {
            slots={Gadget::Pulse,Gadget::Spikes};
            if(tech[0]==1) tech[0]=0;
        }
        for(auto item:slots) tech[int(item)]=std::min(PursuitLimit,tech[int(item)]);
    }
    int Price(int part) const
    {
        if(part<0 || part>=StatCount || levels[part]>=MaxLevel) return 0;
        constexpr int costs[]={1500,3500,6500,11000,18000};
        return costs[levels[part]];
    }
    int TechPrice(int index) const
    {
        if(index<0 || !PursuitItem(index) || tech[index]>=PursuitLimit) return 0;
        constexpr int costs[PursuitLimit]={2500,4000,8000};
        return costs[tech[index]];
    }
    bool Equip(int which,Gadget item)
    {
        if(which<0 || which>1 || !PursuitItem(int(item)) || tech[int(item)]==0) return false;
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
        // Leave room for the final level on the quickest-launching,
        // highest-grip and shortest-stopping production models.
        const double values[]={(top-130)/340,1.90/sprint,(handling-.44)/.94,22.5/stop,armour/475,nitro/10};
        return Limit(values[i],0,1);
    }
};
inline Performance BuildPerformance(int id,const Setup& car)
{
    const auto& spec=Fleet[id];
    const auto& level=car.levels;
    Performance p{spec.top+6*level[0],spec.sprint*(1-.04*level[1]),
        spec.handling+.03*level[2],spec.stop*(1-.045*level[3]),spec.armour+25*level[4],
        (spec.nitro+.8*level[5])*(InGarage(true,id) ? 1. : .5),{}};
    p.top*=balance.speed;
    p.armour*=balance.armour;
    p.sprint/=balance.accel;
    p.stop/=balance.brakes;
    auto& t=p.tune;
    t.production=true;
    t.axle=spec.wheelbase;
    t.wheelRadius=RollingRadius(id);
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
    // A time set on the shorter course is still visible until this event
    // is finished on its new route. Keep medals and career progress intact.
    std::array<unsigned,(RecordCount+31)/32> shortCourse{};
    bool PreviousTime(int id) const { return (shortCourse[id/32]&(1u<<(id%32)))!=0; }
    bool RecordTime(int id,int ms)
    {
        if(!PreviousTime(id) && bestMs[id] && ms>=bestMs[id]) return false;
        shortCourse[id/32]&=~(1u<<(id%32));
        bestMs[id]=ms;
        return true;
    }
    Speedlist lists;
    bool Choose(bool cop,int id)
    {
        if(!lists.Choose(cop,id)) return false;
        contract=lists.Card(cop,id).event;
        return true;
    }
    int Rank(bool cop) const { return 1+lists.Unlocked(cop); }
};
struct Preferences
{
    int language=0; // Ukrainian, English, Russian
    bool miles=false,glitch=true;
    int effects=6; // Ten steps for effects. Music has a separate mixer.
    int graphics=Graphics::Initial;
    int tint=60;
};
struct Profile
{
    Preferences settings;
    int bank=25000, selected=0, standby=FirstCar(true);
    bool police=false;
    std::array<Setup,CarCount> cars;
    std::array<Career,2> careers{};
    Profile()
    {
        for(int i=0;i<CarCount;++i)
        {
            cars[i].paint=Fleet[i].paint;
            if(InGarage(true,i)) cars[i].PatrolKit();
            cars[i].owned=Fleet[i].price==0;
        }
    }
    Setup& Current() { return cars[selected]; }
    const Setup& Current() const { return cars[selected]; }
    Career& Driver() { return careers[int(police)]; }
    const Career& Driver() const { return careers[int(police)]; }
    Performance Specs() const { return BuildPerformance(selected,Current()); }
    void ChangeCareer(bool onDuty)
    {
        if(police==onDuty) return;
        std::swap(selected,standby);
        police=onDuty;
    }
    bool Select(int id)
    {
        if(!CanDrive(police,id)) return false;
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
        if(!police) return false;
        const int cost=Current().TechPrice(item);
        if(!cost || bank<cost) return false;
        bank-=cost;
        ++Current().tech[item];
        return true;
    }
};
}
