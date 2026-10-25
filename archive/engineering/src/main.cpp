#include "strategy.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>

using namespace compression;
int main(int argc,char** argv) {
    std::ios::sync_with_stdio(false);std::cin.tie(nullptr);
    try {
        Config cfg;
        for(int i=1;i<argc;++i) {
            std::string a=argv[i];
            if(i+1==argc) throw std::runtime_error("missing flag value");
            std::string v=argv[++i];
            if(a=="--method") cfg.method=v;
            else if(a=="--ms") cfg.milliseconds=std::stoi(v);
            else if(a=="--iterations") cfg.iterations=std::stoi(v);
            else if(a=="--nodes") cfg.node_limit=std::stoull(v);
            else if(a=="--states") cfg.state_limit=std::stoull(v);
            else throw std::runtime_error("unknown flag: "+a);
        }
        if(cfg.milliseconds<1 || cfg.iterations<1 || cfg.node_limit<1 || cfg.state_limit<1) throw std::runtime_error("limits must be positive");
        if(cfg.method!="auto" && cfg.method!="exact" && cfg.method!="dp" && cfg.method!="dual" && cfg.method!="greedy") throw std::runtime_error("unknown method");
        long long count;if(!(std::cin>>count) || count<0 || count>100000) throw std::runtime_error("invalid case count");
        std::ostringstream output;
        for(long long c=0;c<count;++c) {
            auto p=read_instance(std::cin);prune(p);Deadline dl(cfg.milliseconds);SearchResult r;
            if(cfg.method=="exact") r=exact(p,cfg,dl);
            else if(cfg.method=="dp") r=pareto_dp(p,cfg,dl);
            else if(cfg.method=="dual" || cfg.method=="greedy") {
                if(cfg.method=="greedy") cfg.iterations=1;
                r=heuristic(p,cfg,dl);
            } else {
                // Estimate the Cartesian product; select exact search only when
                // it fits the node budget. Large instances never recurse.
                long double product=1;
                for(auto& o:p.objects) {product*=static_cast<long double>(o.options.size());if(product>200000) break;}
                if(product<=200000 && p.objects.size()<=64) r=exact(p,cfg,dl);
                if(!r.complete && !dl.expired()) {
                    auto h=heuristic(p,cfg,dl);if(h.best) keep(p,*h.best,r.best);
                    r.work+=h.work;r.complete=h.complete;
                }
            }
            if(!r.best) throw std::runtime_error("NO_FEASIBLE_SOLUTION_FOUND case "+std::to_string(c+1)+" (search incomplete is not proof of infeasibility)");
            auto checked=evaluate(p,r.best->choice);
            if(!feasible(p,checked)) throw std::runtime_error("internal verification failed");
            write_solution(output,static_cast<int>(c+1),p,checked);
            std::cerr<<"case="<<c+1<<" cost="<<decimal(checked.cost)<<" size="<<decimal(checked.size)<<" time="<<decimal(checked.time)<<" proven_optimal="<<r.complete<<" work="<<r.work<<'\n';
        }
        // Transactional output: a later failure cannot leave a partial submission.
        std::string extra;if(std::cin>>extra)throw std::runtime_error("unexpected trailing input");
        std::cout<<output.str();return 0;
    } catch(const std::exception& e) {std::cerr<<"ERROR: "<<e.what()<<'\n';return 2;}
}
