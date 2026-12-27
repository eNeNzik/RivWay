#include "../Source/RivWay/ScenarioBot.h"
#include <atomic>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>

static int number(const char* text)
{
    int value=-1;
    auto end=text+std::strlen(text);
    const auto parsed=std::from_chars(text,end,value);
    return parsed.ec==std::errc{} && parsed.ptr==end ? value : -1;
}

int main(int argc,char** argv)
{
    const int count=argc>1 ? number(argv[1]) : RivWay::ScenarioBot::Cases;
    const int first=argc>2 ? number(argv[2]) : 0;
    if(count<1 || count>100000 || first<0 || first>10000000)
    { std::printf("Test-Scenarios.cmd [count=%d] [first case=0]\n",RivWay::ScenarioBot::Cases); return 2; }
    char path[160];
    std::snprintf(path,sizeof(path),"Saved/Tests/cases-%d-%d.csv",first,first+count-1);
    FILE* out=nullptr;
    if(fopen_s(&out,path,"w")!=0 || !out) return 2;
    std::fprintf(out,"case,event,model,hz,sec,distance_m,checkpoints,place,medal,busted,busts,tech,contacts,crashes,max_kmh,civilian_kmh,x,y,result,time_with_penalty,penalty\n");
    std::printf("Running %d cases from %d. Report: %s\n",count,first,path);
    std::atomic<int> next{first};
    int errors=0,medals=0,completed=0;
    std::mutex output;
    auto drive=[&] {
        int id;
        while((id=next.fetch_add(1))<first+count)
        {
            RivWay::ScenarioBot run(id);
            while(!run.done) run.Drive();
            const auto& g=run.game;
            std::lock_guard<std::mutex> guard(output);
            const auto model=RivWay::Fleet[g.profile.selected].mesh;
            std::fprintf(out,"%d,%d,%s,%d,%.2f,%.1f,%d,%d,%d,%d,%d,%d,%d,%d,%.2f,%.2f,%.2f,%.2f,%s,%.3f,%.3f\n",
                id,g.event,model,run.frequency,g.clock,run.metres,g.cleared,g.result.place,g.result.medal,
                int(g.result.busted),g.busts,run.uses,run.contacts,run.crashes,run.maxPlayer,run.maxCivil,run.player.x,run.player.y,
                run.error ? run.error : "PASS",g.result.seconds,g.penalty);
            std::fflush(out);
            if(run.error)
            {
                ++errors;
                std::printf("FAIL case %d   %s   event %d   %s   t=%.1f   gate=%d   pos=%.1f,%.1f\n",
                    id,run.error,g.event,model,g.clock,g.cleared,run.player.x,run.player.y);
            }
            medals+=int(g.result.medal>0);
            if(++completed%24==0) std::printf("Completed %d / %d\n",completed,count);
            std::fflush(stdout);
        }
    };
    std::vector<std::thread> pool;
    for(int i=0;i<std::min(4,count);++i) pool.emplace_back(drive);
    for(auto& worker:pool) worker.join();
    std::fclose(out);
    std::printf("RivWay scenarios %s   cases=%d failures=%d medals=%d\n",errors ? "FAIL" : "PASS",count,errors,medals);
    return errors ? 1 : 0;
}
