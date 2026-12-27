#pragma once
#include <cstdint>
#include <unordered_map>
#include <vector>
struct Miss {uint64_t ready; std::vector<uint64_t> consumers;};
class MSHR {
    unsigned limit;
public:
    std::unordered_map<uint32_t,Miss> pending;
    explicit MSHR(unsigned n):limit(n){}
    bool full() const {return pending.size()>=limit;}
    bool merge(uint32_t block,uint64_t id){
        auto i=pending.find(block);
        if(i==pending.end()) return false;
        i->second.consumers.push_back(id);return true;
    }
    bool allocate(uint32_t block,uint64_t ready,uint64_t id){
        if(full())return false;
        return pending.emplace(block,Miss{ready,{id}}).second;
    }
};
