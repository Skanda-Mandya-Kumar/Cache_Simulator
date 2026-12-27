#include "simulator.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <limits>
#include <iomanip>
unsigned number(const std::string& s){
    size_t pos=0; auto n=std::stoull(s,&pos,0);
    if(pos!=s.size()||n>std::numeric_limits<unsigned>::max())throw std::invalid_argument("invalid number: "+s);
    return static_cast<unsigned>(n);
}
int main(int argc,char** argv){
    try{
        Config c;std::string trace; unsigned count=64,capacity=0,lines=0;
        bool explicit_sets=false;
        for(int i=1;i<argc;++i){
            std::string k=argv[i];
            if(k=="--help"){
                std::cout<<"--sets N --ways N --line-size N --capacity BYTES --lines N --policy lru|fifo|lifo|lfu|random --mshrs N --hit N --memory N --seed N --trace FILE --count N\n";
                return 0;
            }
            if(i+1==argc)throw std::invalid_argument("missing option value");
            std::string v=argv[++i];
            if(k=="--policy")c.policy=v;
            else if(k=="--trace")trace=v;
            else if(k=="--sets"){c.sets=number(v);explicit_sets=true;}
            else if(k=="--ways")c.ways=number(v);
            else if(k=="--line-size")c.line=number(v);
            else if(k=="--capacity")capacity=number(v);
            else if(k=="--lines")lines=number(v);
            else if(k=="--mshrs")c.mshrs=number(v);
            else if(k=="--hit")c.hit=number(v);
            else if(k=="--memory")c.memory=number(v);
            else if(k=="--seed")c.seed=number(v);
            else if(k=="--count")count=number(v);
            else throw std::invalid_argument("unknown option "+k);
        }
        if(!c.line||!c.ways)throw std::invalid_argument("zero line size or ways");
        if(capacity&&lines&&uint64_t(lines)*c.line!=capacity)throw std::invalid_argument("inconsistent capacity and lines");
        uint64_t bytes=capacity?capacity:uint64_t(lines)*c.line;
        if(bytes){
            uint64_t unit=uint64_t(c.line)*c.ways;
            if(bytes%unit||bytes/unit>std::numeric_limits<unsigned>::max()||(explicit_sets&&c.sets!=bytes/unit))
                throw std::invalid_argument("inconsistent geometry");
            c.sets=static_cast<unsigned>(bytes/unit);
        }
        c.validate();Simulator sim(c);
        if(trace.empty()){
            for(unsigned i=0;i<count;++i)sim.access(i,(i%16)*c.line);
        }else{
            std::ifstream in(trace);if(!in)throw std::runtime_error("cannot open trace");
            std::string row;uint64_t previous=0;
            while(std::getline(in,row)){
                auto comment=row.find('#');if(comment!=std::string::npos)row.resize(comment);
                std::istringstream ss(row);std::string t,a,extra;
                if(!(ss>>t))continue;
                if(!(ss>>a)||ss>>extra)throw std::runtime_error("expected cycle address");
                size_t pos=0;auto cycle=std::stoull(t,&pos,10);
                if(pos!=t.size()||t[0]=='-'||cycle<previous||cycle>std::numeric_limits<uint64_t>::max()/2)throw std::runtime_error("invalid cycle");
                previous=cycle;sim.access(cycle,number(a));
            }
        }
        sim.finish();const auto& s=sim.stats;auto total=s.hits+s.misses;
        std::cout<<"capacity_bytes="<<c.capacity()<<" sets="<<c.sets<<" ways="<<c.ways<<" line_bytes="<<c.line<<" policy="<<c.policy<<"\n";
        std::cout<<"hits="<<s.hits<<" misses="<<s.misses<<" merged="<<s.merged<<" memory_requests="<<s.requests<<" evictions="<<sim.cache.evictions<<"\n";
        std::cout<<"completed="<<s.completed<<" cycles="<<s.cycles<<" mshr_stall_cycles="<<s.stall_cycles<<"\n";
        std::cout<<std::fixed<<std::setprecision(3)<<"hit_rate="<<(total?100.0*s.hits/total:0)<<"% mean_response_cycles="<<(total?double(s.latency)/total:0)<<"\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
