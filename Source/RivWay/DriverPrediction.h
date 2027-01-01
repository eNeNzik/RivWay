#pragma once
#include "GroupDrive.h"

namespace RivWay::Group
{
enum class Check : uint8_t { Off,Lenient,Normal,Strict };

// Contact reports are hints only. Never apply a peer's reported impulse,
// inventory, damage or coordinates to the authoritative simulation.
struct Report
{
    Commands input{};
    float impact=0;
    int32_t body=-2; // -2 none, -1 owner, 0..BotCount-1 traffic, -3 road, -4 other guest
    uint64_t neighbour=0;
    uint32_t seen=0;
    bool Valid() const
    {
        return input.link.guest.Valid() && impact>=0 && impact<400 && body>=-4 && body<BotCount &&
               (body==-4 ? neighbour!=0 : neighbour==0);
    }
};
struct Audit
{
    double nextHello=0.,lastTime=-1.,lastAction=-1.,lastHit=-1.,lastSpeed=0.,lastX=0.,lastY=0.;
    unsigned corrections=0;
    uint32_t lastFrame=0;
    // Compare to the host's car rather than trusting the guest's time step.
    // Uncertain frames trigger reconciliation, never an automatic ban.
    bool Plausible(const Report& msg,const Convoy& link,const RoadSession& world,
                   const Car& owner,const Car* neighbour,Check mode,double now)
    {
        if(!msg.Valid()) return false;
        const auto& p=msg.input.link.guest;
        const auto& actual=link.pair.other;
        const auto& controls=msg.input;
        if(mode==Check::Off || (!msg.seen && !lastFrame && link.pair.sent<45) || link.first || link.parked || link.support.crash.Active() ||
           world.phase==Phase::Intro || link.awaitingCareer)
        {
            lastTime=-1.;
            return true;
        }
        const double scale=mode==Check::Strict ? .62 : mode==Check::Lenient ? 1.9 : 1.;
        const auto spec=link.support.profile.Specs();
        const auto tune=actual.TyreTune(spec.tune);
        const double lag=Limit((double(link.pair.sent)-msg.seen)/30.,0.,.35);
        const double margin=scale*(3.+.06*std::abs(actual.speed))+lag*std::abs(actual.speed);
        const double elapsed=now-lastTime;
        bool valid=msg.seen && msg.seen<=link.pair.sent && msg.seen>=lastFrame &&
            controls.style.model==link.friendStyle.model &&
            std::hypot(p.x-actual.x,p.y-actual.y)<=margin &&
            std::abs(std::remainder(p.heading-actual.heading,2.*Pi))<scale*.83+lag*4.;
        const bool hit=actual.impactTime>0 || actual.contact || link.support.impactShake>0;
        const bool request=controls.request.serial!=link.key.serial;
        if(request)
        {
            if(now-lastAction<.085/scale) valid=false;
            lastAction=now;
        }
        if(msg.body!=-2)
        {
            const auto* b=msg.body>=0 ? &world.bots[msg.body] : nullptr;
            const Car* other=b ? &b->body : msg.body==-1 ? &owner : neighbour;
            if(msg.body==-3)
            {
                if((!hit && actual.railSpeed<=0. && msg.impact>3.*scale) ||
                   msg.impact>std::max(std::abs(lastSpeed),std::abs(actual.speed))+actual.railSpeed+14.*scale) valid=false;
            }
            else if(!other || (b && !b->active && !b->Retained()) ||
                    std::hypot(other->x-actual.x,other->y-actual.y)>7.+margin+std::abs(other->speed)*(.10+lag) ||
                    msg.impact>std::abs(actual.speed)+std::abs(other->speed)+12.*scale) valid=false;
        }
        if(hit) lastHit=now;
        if(!hit && now-lastHit>.32)
        {
            const double maxThrust=tune.acceleration*(controls.boost ? 3. : 1.5)+10.;
            const double tolerance=scale*4.+maxThrust*lag;
            if(std::abs(p.speed-actual.speed)>tolerance+3. || p.speed>tune.top/3.6+16.+tolerance) valid=false;
            if(lastTime>=0. && elapsed>0 && elapsed<.6 &&
               (p.speed-lastSpeed>maxThrust*elapsed+tolerance ||
                std::hypot(p.x-lastX,p.y-lastY)>elapsed*std::abs(actual.speed)+margin)) valid=false;
        }
        if(valid)
        {
            lastTime=now; lastSpeed=p.speed; lastX=p.x; lastY=p.y; lastFrame=msg.seen;
        }
        else { ++corrections; lastTime=-1.; }
        return valid;
    }
};

struct Prediction
{
    Car predicted{};
    bool active=false;
    int event=-1;
    uint8_t correction=0;
    Report report{};
    void Predict(RoadSession& local,Convoy& link,Car& guest,Input input,double dt)
    {
        if(!link.Ready() || link.waiting || local.crash.Active() || local.health<=0 ||
           (local.phase!=Phase::Drive && local.phase!=Phase::Running))
        {
            active=false; report={}; return;
        }
        const auto& truth=link.pair.localTarget;
        if(!active || event!=local.event || link.frame.correction!=correction ||
           std::hypot(predicted.x-truth.x,predicted.y-truth.y)>9.)
        {
            predicted=truth; active=true; event=local.event; correction=link.frame.correction;
            report={};
        }
        const int model=local.profile.selected;
        const bool police=local.profile.police;
        const auto spec=local.profile.Specs();
        auto tune=spec.tune;
        predicted.flatMask=guest.flatMask; predicted.flatTime=guest.flatTime; predicted.flatLevel=guest.flatLevel;
        if(input.nitro && input.gas>0 && local.nitro>0 && local.disabled<=0)
            tune.boost=Nitrous::Power()*(police ? 2. : 1.);
        const int steps=std::max(1,int(std::ceil(dt*90.)));
        for(int i=0;i<steps;++i)
        {
            const double h=dt/steps;
            predicted.Update(h,input.gas,input.Steering(),input.brake,predicted.TyreTune(tune),
                             input.handbrake,input.pedal,{model,police});
            Hit(-3,predicted.railSpeed,0);
            ContactWith(link.pair.other,link.friendStyle.model,model,h,-1,0,police,police);
            for(int j=0;j<BotCount;++j)
            {
                const auto& b=local.bots[j];
                if(b.active || b.Retained()) ContactWith(b.body,b.model,model,h,j,0,police,b.Cop());
            }
        }
        // Correct towards the newest authoritative pose, without advancing
        // the interpolated remote traffic twice or changing any score.
        const double alpha=1.-std::exp(-dt*8.);
        const auto ahead=truth.Direction()*(truth.speed*Limit(link.pair.silence+.025,0.,.12));
        predicted.x+=alpha*(truth.x+ahead.x-predicted.x);
        predicted.y+=alpha*(truth.y+ahead.y-predicted.y);
        predicted.heading=std::remainder(predicted.heading+alpha*std::remainder(truth.heading-predicted.heading,2*Pi),2*Pi);
        predicted.speed+=alpha*(truth.speed-predicted.speed);
        predicted.dents=guest.dents;
        predicted.impressions=guest.impressions;
        predicted.wearRevision=guest.wearRevision;
        guest=predicted;
    }
    void Hit(int body,double closing,uint64_t id)
    {
        if(closing>report.impact && closing>1.)
        { report.body=body; report.impact=float(closing); report.neighbour=id; }
    }
    void ContactWith(const Car& other,int target,int model,double dt,int body,uint64_t id,bool police,bool patrol)
    {
        if(std::abs(predicted.x-other.x)>10. || std::abs(predicted.y-other.y)>10.) return;
        auto copy=other;
        Contact contact;
        if(Contact::PairImpact(predicted,model,copy,target,dt,&contact,police,patrol)) Hit(body,contact.closing,id);
    }
    Report PacketFor(Convoy& link,const RoadSession& run,const Car& car,Input keys)
    {
        report.input=link.SendKeys(run,car,keys);
        report.input.link.guest=Pose::Pack(car);
        report.seen=link.pair.received;
        const auto packet=report;
        report={};
        return packet;
    }
};
}
