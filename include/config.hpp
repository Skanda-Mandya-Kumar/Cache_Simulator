#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>
struct Config {
    unsigned sets=64, ways=4, line=64, mshrs=8, hit=1, memory=100;
    unsigned seed=42;
    std::string policy="lru";
    void validate() const {
        auto power2=[](unsigned n){return n && !(n&(n-1));};
        if(!power2(sets)||!power2(line)||!ways||!mshrs||!hit||!memory)
            throw std::invalid_argument("sets and line must be powers of two; other sizes and latencies positive");
        if(uint64_t(sets)*ways*line > (1ull<<30))
            throw std::invalid_argument("capacity exceeds 1 GiB");
        if(policy!="lru"&&policy!="fifo"&&policy!="lifo"&&policy!="lfu"&&policy!="random")
            throw std::invalid_argument("unknown policy");
    }
    uint64_t capacity() const {return uint64_t(sets)*ways*line;}
};
struct Address {uint32_t block,set,tag,offset;};
inline Address decode(uint32_t a,const Config& c){
    auto b=a/c.line;
    return {b,b%c.sets,b/c.sets,a%c.line};
}
