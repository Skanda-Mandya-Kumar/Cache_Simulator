#pragma once
#include "config.hpp"
#include <vector>
#include <random>
#include <tuple>
struct Line {
    bool valid=false;
    uint32_t tag=0;
    uint64_t inserted=0, used=0, frequency=0;
};
class Cache {
    Config c;
    std::vector<std::vector<Line>> sets;
    std::mt19937 rng;
    uint64_t clock=0;
public:
    uint64_t evictions=0;
    explicit Cache(Config cfg):c(cfg),rng(cfg.seed){
        c.validate(); sets.assign(c.sets,std::vector<Line>(c.ways));
    }
    bool lookup(uint32_t address){
        auto a=decode(address,c);
        for(auto& l:sets[a.set]) if(l.valid&&l.tag==a.tag){
            l.used=++clock; ++l.frequency; return true;
        }
        return false;
    }
    void fill(uint32_t address){
        auto a=decode(address,c); auto& s=sets[a.set];
        for(auto& l:s) if(l.valid&&l.tag==a.tag) return;
        unsigned victim=0; bool free=false;
        for(unsigned i=0;i<s.size();++i) if(!s[i].valid){victim=i;free=true;break;}
        if(!free){
            ++evictions;
            if(c.policy=="random") victim=std::uniform_int_distribution<unsigned>(0,c.ways-1)(rng);
            else for(unsigned i=1;i<s.size();++i){
                const auto& x=s[i]; const auto& y=s[victim];
                bool better=c.policy=="lru"?x.used<y.used:
                    c.policy=="fifo"?x.inserted<y.inserted:
                    c.policy=="lifo"?x.inserted>y.inserted:
                    std::tie(x.frequency,x.used)<std::tie(y.frequency,y.used);
                if(better) victim=i;
            }
        }
        ++clock; s[victim]={true,a.tag,clock,clock,1};
    }
    const std::vector<Line>& set(unsigned i) const {return sets.at(i);}
};
