#pragma once
#include "RoadSession.h"
#include "Pavement.h"

namespace RivWay
{
// Reproducible cases. The bot uses normal game controls and the live traffic
// simulation. Outcome flags are separate from invariants: losing is legal.
struct ScenarioBot
{
    static constexpr int Cases=EventCount+8;
    RoadSession game;
    Car player;
    RaceRoute freeRoute;
    int number=0,frequency=60,frame=0,recoveries=0,contacts=0,uses=0;
    double lastProgress=0,stalled=0,metres=0,maxCivil=0,maxPlayer=0,aimLane=0,think=0,pace=0;
    bool parked=false,reset=false,crashTest=false;
    int crashes=0;
    double reversing=0,reverseCooldown=0;
    const char* error=nullptr;
    bool done=false;

    explicit ScenarioBot(int id):number(id)
    {
        const int type=id%Cases,cycle=id/Cases;
        constexpr int events[]={0,1,2,3,4,5,7,8,9,10,11,12,13,14,15,16,17,18,4,1,2,8,3,6,
            19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,39,5,1,13};
        const int rates[]={30,60,120,45};
        frequency=rates[(cycle+type)%4];
        parked=type==18;
        reset=type==19;
        crashTest=type==20;
        constexpr int original=sizeof(events)/sizeof(int);
        static_assert(original==40+8);
        const int event=type<original ? events[type] : type-8;
        game.SetSeed(unsigned(id)*7919u+3433u);
        auto& p=game.profile;
        p.ChangeCareer(Events[event].Police());
        p.selected=FirstCar(p.police)+(7*type+3*cycle)%ModelsPerCareer;
        p.cars[p.selected].owned=true;
        auto& setup=p.Current();
        for(int i=0;i<StatCount;++i) setup.levels[i]=(id*5+i*7+cycle)%6;
        setup.tech.fill(1+cycle%TechLimit);
        setup.Equip(0,p.police ? Gadget::Emp : Gadget::Pulse);
        setup.Equip(1,p.police ? Gadget::Pulse :
            type==4 || type==8 ? Gadget::Jammer : Gadget((id%6)+1));
        game.Begin(event,player);
        if(!game.Mission().gates && !parked)
            freeRoute.Build(Lane::Under(player),9000,15);
    }
    void Fail(const char* why) { done=true; error=why; }
    // The traffic stress suite deliberately keeps its wide passes. For the
    // timed camera replay, stay in a clear lane beside parallel traffic.
    enum class Passing { Wide, HoldClearLane, ContactReview };
    void Drive(Passing line=Passing::Wide)
    {
        if(done) return;
        const double dt=1./frequency;
        ++frame;
        const Point before{player.x,player.y};
        const auto specs=game.profile.Specs();
        const auto status=game.phase;
        const bool intro=status==Phase::Intro;
        const bool cinematic=game.crash.Active();
        if(!intro && reset && game.elapsed>=7 && !recoveries)
        {
            game.Recover(player); ++recoveries; return;
        }
        if(intro || parked)
            game.Drive(player,dt,0,0,true,false,specs.tune);
        else
        {
            const bool race=game.Mission().gates>0;
            const auto& route=race ? game.route : freeRoute;
            const double s=race ? game.progress : freeRoute.Progress(player,std::min(14,int(lastProgress/600)));
            lastProgress=s;
            const Point ahead=player.Direction();
            const int target=game.NearbyRival(player,160);
            const double distance=target>=0 ? (game.bots[target].Pos()-before).length() : 1e5;
            if((target>=0 && game.profile.police && distance<135) || (!game.profile.police &&
                (game.lockOn>.05 || distance<23 || (game.pursuit && game.clock>1.8 && game.clock<2.2))))
            {
                for(int i=0;i<2;++i)
                {
                    if(game.ammo[i]<=0 || game.cooldown[i]>0) continue;
                    const auto item=game.profile.Current().slots[i];
                    if(item==Gadget::Pulse && game.profile.police && distance>25) continue;
                    if(item==Gadget::Emp && target>=0 && (game.bots[target].Pos()-before).dot(ahead)<=0) continue;
                    const int was=game.ammo[i];
                    game.Activate(i,player);
                    if(game.ammo[i]!=was) ++uses;
                }
            }
            if((think-=dt)<=0)
            {
                think=.10;
                pace=specs.top/3.6+8;
                // Leave enough grip for correcting the line while braking.
                // Delaying braking until turn-in sends heavier cars down the
                // side road at the eastern fork of the long pursuit.
                const double lateral=9.81*specs.handling*.76;
                const double braking=specs.tune.brake*.72;
                for(double d=0;d<650;d+=20)
                {
                    const Point curve=route.At(s+d+20).Dir()-route.At(s+d).Dir();
                    const double room=std::max(0.,d-std::max(0.,player.speed)*.38);
                    pace=std::min(pace,std::sqrt(lateral*20/std::max(.001,curve.length())+2*braking*room));
                }
                const double previousAim=aimLane;
                aimLane=0;
                if(game.profile.police && target>=0 && distance<85)
                {
                    aimLane=game.bots[target].lateral;
                    const auto& suspect=game.bots[target];
                    const double legalStop=std::sqrt(suspect.body.speed*suspect.body.speed+
                        1.6*specs.tune.brake*std::max(0.,distance-5.5));
                    pace=std::min(pace,legalStop);
                    if(distance<20 && (suspect.Pos()-before).dot(ahead)<0)
                    {
                        // An immobilised target behind another car cannot
                        // drive into arrest range. Leave the queue an exit.
                        if(distance<8.8 || suspect.body.speed>1.) pace=0;
                        else { aimLane=0; pace=std::min(12.,pace); }
                    }
                }
                else
                {
                    double closest=1e6;
                    for(const auto& b:game.bots)
                    {
                        if(!b.active || b.finished || (b.chasing && game.Kind()!=Event::Race)) continue;
                        const auto d=b.Pos()-before;
                        const double along=d.dot(ahead);
                        const bool oncoming=b.lane.Dir().dot(ahead)<-.4;
                        if(along< -3 || along>=closest ||
                            along>std::max(24.,player.speed*1.04+(oncoming ? b.body.speed : 0))) continue;
                        // The traffic car's right-hand side can be our left.
                        // Measure its position against the player's route.
                        const auto reference=route.At(s+std::max(0.,along));
                        const double side=(b.Pos()-reference.Centre()).dot(reference.Dir().normal());
                        if(std::abs(side)>4.4 || (reference.Road().main()!=b.body.mainRoad && DeckRise(before)>3)) continue;
                        // A car running beside us can already have a full lane of
                        // clearance. Swerving away hides the oncoming car from
                        // the nearest-obstacle check and puts us in its path.
                        if(line==Passing::HoldClearLane && !oncoming && std::abs(side)>2.85 && along<8. &&
                           b.body.Direction().dot(reference.Dir())>.93) continue;
                        closest=along;
                        // A patrol can weave across the centreline during a pass. Keep the
                        // chosen side until the patrol moves halfway into that lane.
                        // Repeatable camera passes use different clearances.
                        // The ordinary bot suite retains its original spacing.
                        const double gap=line==Passing::ContactReview ? (b.chasing ? 4.15 : 2.72) :
                            b.chasing ? 4.2 : line==Passing::HoldClearLane ? 3.2 : 2.8;
                        if(b.chasing && previousAim!=0 && std::abs(side)<gap*.5)
                            aimLane=std::copysign(gap,previousAim);
                        else aimLane=side>0 ? -gap : gap;
                        if(oncoming && std::abs(d.dot(ahead.normal()))<2.4 && along<25)
                            pace=std::min(pace,std::max(8.,along*1.45));
                    }
                }
            }
            const double look=std::max(12.,player.speed*.65);
            const Point goal=route.At(s+look).At(aimLane);
            const double err=std::remainder((goal-before).heading()-player.Course(),2*Pi);
            const bool ram=crashTest && game.elapsed>5 && game.elapsed<5.7;
            const int steer=ram ? 1 : (err>.009)-(err<-.009);
            reverseCooldown=std::max(0.,reverseCooldown-dt);
            if(!cinematic && stalled>1.15 && reverseCooldown<=0)
            {
                // Back out of a nose-to-nose standstill under engine power.
                // Counter-steer in reverse so the next approach faces the gap.
                reversing=.92; reverseCooldown=3.5;
            }
            if(reversing>0)
            {
                reversing-=dt;
                game.Drive(player,dt,-1,-steer,false,false,specs.tune);
            }
            else game.Drive(player,dt,player.speed<pace,steer,player.speed>pace+1,player.speed>29 && player.speed<pace-2,specs.tune);
        }
        const Point after{player.x,player.y};
        const double delta=(after-before).length();
        metres+=delta;
        maxPlayer=std::max(maxPlayer,std::abs(player.speed)*3.6);
        if(player.contact) ++contacts;
        if(!std::isfinite(delta+player.speed+game.nitro+game.health+game.progress)) return Fail("invalid_number");
        if(!cinematic && game.crash.Active()) ++crashes;
        if(delta>dt*145+2 && !cinematic && !game.crash.Active()) return Fail("jump");
        if(game.health<0 || game.health>specs.armour+.01 || game.nitro<0 || game.nitro>specs.nitro+.01)
            return Fail("resources");
        if(game.cleared>game.Mission().gates || game.Position()>game.grid+1) return Fail("ranking");
        if(frame%5==0)
        {
            const auto location=DrivingRoad(after,player.mainRoad);
            const bool flying=game.crash.Sliding() || (game.phase==Phase::Results && game.health<=0);
            if(flying ? location.distance>480. : BeyondBoundary(location,after)) return Fail("off_road");
            for(const auto& b:game.bots)
            {
                if(!b.active) continue;
                const double lateral=(b.Pos()-b.lane.Centre()).length();
                if(!std::isfinite(lateral+b.body.speed) || lateral>RecoveryDistance) return Fail("bot_lane");
                if(lateral>b.lane.Road().startWidth-2.9)
                {
                    // A legal service pass or gravel recovery can be several
                    // metres outside the lane used for steering. Verify the
                    // actual usable surface and that no body remains embedded.
                    // Three or more arms can meet. Neither of the two
                    // nearest centrelines is guaranteed to carry the car.
                    if(!Pavement::Mesh().Find(b.Pos(),b.body.mainRoad))
                        return Fail("bot_road");
                    const auto f=Point{std::cos(b.body.heading),std::sin(b.body.heading)};
                    if(RoadsideContact::Find(b.Pos(),b.Pos(),f,{b.model,b.Cop()},b.body.mainRoad).depth>.025)
                        return Fail("bot_penetration");
                }
                if(b.role==Role::Civilian)
                {
                    maxCivil=std::max(maxCivil,b.body.speed*3.6);
                    if(b.body.speed>CivilMax+.001 || b.body.speed< -TrafficReverse-.001 ||
                       (b.body.speed<-.06 && b.waiting<1. && b.held<0) || b.chasing) return Fail("civilian");
                }
            }
        }
        if(game.phase==Phase::Results)
        {
            if(parked && !game.result.busted) return Fail("arrest");
            if(game.result.busted && game.unbanked!=0) return Fail("bank");
            if(game.result.medal>0 && !game.RacePolice() && game.cleared!=game.Mission().gates)
                return Fail("skipped_gate");
            done=true;
        }
        else if(game.phase==Phase::Drive && game.clock>=24) done=true;
        else if(!intro)
        {
            stalled=!game.crash.Active() && std::abs(player.speed)<1. ? stalled+dt : 0.;
            if(!parked && stalled>7) return Fail("stalled");
            if(parked && game.clock>20) return Fail("no_arrest");
            if(game.clock>85+game.Mission().metres/18) return Fail("timeout");
        }
    }
};
}
