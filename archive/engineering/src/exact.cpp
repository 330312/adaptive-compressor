#include "strategy.hpp"
#include <algorithm>
#include <functional>
#include <tuple>

namespace compression {
SearchResult exact(const Instance& p,const Config& cfg,const Deadline& deadline) {
    SearchResult r;auto n=p.objects.size();std::vector<Int> ms(n+1),mt(n+1),mj(n+1);
    for(std::size_t i=n;i-->0;) {
        auto& os=p.objects[i].options;Int s=os[0].size,t=os[0].time,j=os[0].cost;
        for(auto& o:os){s=std::min(s,o.size);t=std::min(t,o.time);j=std::min(j,o.cost);}
        ms[i]=add(ms[i+1],s);mt[i]=add(mt[i+1],t);mj[i]=add(mj[i+1],j);
    }
    std::vector<int> x(n);bool stopped=false;
    std::function<void(std::size_t,Int,Int,Int)> dfs=[&](std::size_t i,Int s,Int t,Int j) {
        if(stopped) return;
        if(++r.work>cfg.node_limit || ((r.work&1023)==0 && deadline.expired())) {stopped=true;return;}
        if(add(s,ms[i])>p.capacity || add(t,mt[i])>p.budget || (r.best && add(j,mj[i])>r.best->cost)) return;
        if(i==n) {keep(p,evaluate(p,x),r.best);return;}
        for(std::size_t k=0;k<p.objects[i].options.size();++k) {
            auto& o=p.objects[i].options[k];x[i]=static_cast<int>(k);
            dfs(i+1,add(s,o.size),add(t,o.time),add(j,o.cost));
        }
    };
    // Avoid recursive stack exhaustion when explicitly invoked on large inputs.
    if(n>256) return r;
    dfs(0,0,0,0);r.complete=!stopped;return r;
}
SearchResult pareto_dp(const Instance& p,const Config& cfg,const Deadline& deadline) {
    SearchResult r;
    // Sparse exact DP, retaining only the best prefix at equal (size,time).
    // Abort at the cap, never discard a state and then claim optimality.
    std::vector<Solution> states(1);
    for(auto& obj:p.objects) {
        std::vector<Solution> next;
        for(auto& s:states) for(std::size_t k=0;k<obj.options.size();++k) {
            if(++r.work%1024==0 && deadline.expired()) return r;
            auto& o=obj.options[k];Solution v=s;
            v.size=add(v.size,o.size);v.time=add(v.time,o.time);
            if(!feasible(p,v)) continue;
            v.cost=add(v.cost,o.cost);v.restore=add(v.restore,o.restore);v.choice.push_back(static_cast<int>(k));
            next.push_back(std::move(v));
            if(next.size()>cfg.state_limit) return r;
        }
        // Prefix comparison uses only already selected input positions.
        std::sort(next.begin(),next.end(),[&](const Solution& a,const Solution& b){
            if(std::tie(a.size,a.time)!=std::tie(b.size,b.time)) return std::tie(a.size,a.time)<std::tie(b.size,b.time);
            return better(p,a,b);
        });
        states.clear();
        for(auto& s:next) if(states.empty() || s.size!=states.back().size || s.time!=states.back().time) states.push_back(std::move(s));
        if(states.empty()){r.complete=true;return r;}
    }
    for(auto& s:states) keep(p,s,r.best);
    r.complete=true;return r;
}
}
