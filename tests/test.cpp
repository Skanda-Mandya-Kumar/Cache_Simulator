#include "simulator.hpp"
#include <stdexcept>
#include <iostream>
void check(bool b){if(!b)throw std::runtime_error("test failed");}
int main(){
    Config c;c.sets=1;c.ways=2;
    for(auto policy:{"lru","fifo","lifo","lfu","random"}){
        c.policy=policy;Cache x(c);
        x.fill(0);x.fill(64);check(x.lookup(0));x.fill(128);
        check(x.lookup(128));check(x.evictions==1);
        if(c.policy=="lru"||c.policy=="lfu"||c.policy=="lifo")check(x.lookup(0)&&!x.lookup(64));
        if(c.policy=="fifo")check(!x.lookup(0)&&x.lookup(64));
    }
    c.policy="lru";c.mshrs=1;c.memory=10;
    Simulator s(c);s.access(0,0);s.access(1,4);
    check(s.mshr.pending.size()==1);check(s.stats.completed==0);
    s.access(2,64);s.finish();
    check(s.stats.merged==1&&s.stats.requests==2&&s.stats.completed==3);
    check(s.stats.stall_cycles==9&&s.stats.cycles==22);
    s.access(23,64);check(s.stats.hits==1);
    auto a=decode(0x12345678,Config{});
    check(a.set==25&&a.offset==56&&a.tag==0x12345);
    std::cout<<"All directed tests passed\n";
}
