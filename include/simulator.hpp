#pragma once
#include "cache.hpp"
#include "mshr.hpp"
#include <queue>
#include <functional>
#include <utility>
#include <algorithm>
struct Stats {
    uint64_t hits=0,misses=0,merged=0,requests=0,stall_cycles=0,completed=0,latency=0,cycles=0;
};
class Simulator {
    Config c;
    using Event=std::pair<uint64_t,uint32_t>;
    std::priority_queue<Event,std::vector<Event>,std::greater<Event>> events;
    std::vector<uint64_t> arrivals;
    uint64_t now=0;
public:
    Cache cache;
    MSHR mshr;
    Stats stats;
    explicit Simulator(Config cfg):c(cfg),cache(cfg),mshr(cfg.mshrs){}
    void advance(uint64_t t){
        while(!events.empty()&&events.top().first<=t){
            auto [ready,block]=events.top();events.pop();
            cache.fill(block*c.line);
            auto i=mshr.pending.find(block);
            for(auto id:i->second.consumers){
                ++stats.completed;stats.latency+=ready-arrivals.at(id);
            }
            mshr.pending.erase(i);
            stats.cycles=std::max(stats.cycles,ready);
        }
        now=std::max(now,t);
    }
    void access(uint64_t cycle,uint32_t address){
        auto id=arrivals.size();arrivals.push_back(cycle);
        advance(std::max(cycle,now));
        auto block=decode(address,c).block;
        for(;;){
            if(cache.lookup(address)){
                ++stats.hits;++stats.completed;
                stats.latency+=now+c.hit-cycle;
                stats.cycles=std::max(stats.cycles,now+c.hit);return;
            }
            if(mshr.merge(block,id)){++stats.misses;++stats.merged;return;}
            if(!mshr.full()){
                auto ready=now+c.hit+c.memory;
                mshr.allocate(block,ready,id);events.emplace(ready,block);
                ++stats.misses;++stats.requests;return;
            }
            auto next=events.top().first;
            stats.stall_cycles+=next-now;advance(next);
        }
    }
    void finish(){while(!events.empty())advance(events.top().first);}
};
