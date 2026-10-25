#include "strategy.hpp"
#include <algorithm>
#include <stdexcept>
#include <tuple>

namespace compression {
static constexpr Int MAX = static_cast<Int>((~__uint128_t(0)) >> 1);
Int add(Int a, Int b) {
    if(a<0 || b<0 || a>MAX-b) throw std::overflow_error("nonnegative int128 addition out of range");
    return a+b;
}
Int mul(Int a, Int b) {
    if(a<0 || b<0 || (b && a>MAX/b)) throw std::overflow_error("nonnegative int128 product out of range");
    return a*b;
}
std::string decimal(Int v) {
    if(!v) return "0";
    std::string s; while(v) {s.push_back(char('0'+v%10)); v/=10;}
    std::reverse(s.begin(),s.end()); return s;
}
Solution evaluate(const Instance& p,const std::vector<int>& x) {
    if(x.size()!=p.objects.size()) throw std::runtime_error("wrong decision count");
    Solution s; s.choice=x;
    for(std::size_t i=0;i<x.size();++i) {
        if(x[i]<0 || static_cast<std::size_t>(x[i])>=p.objects[i].options.size()) throw std::runtime_error("invalid option index");
        auto& o=p.objects[i].options[x[i]];
        s.size=add(s.size,o.size); s.time=add(s.time,o.time);
        s.restore=add(s.restore,o.restore); s.cost=add(s.cost,o.cost);
    } return s;
}
bool feasible(const Instance& p,const Solution& s) {return s.size<=p.capacity && s.time<=p.budget;}
bool better(const Instance& p,const Solution& a,const Solution& b) {
    auto ka=std::tie(a.cost,a.size,a.time,a.restore),kb=std::tie(b.cost,b.size,b.time,b.restore);
    if(ka!=kb) return ka<kb;
    for(std::size_t i=0;i<a.choice.size();++i) {
        auto x=p.objects[i].options[a.choice[i]].id,y=p.objects[i].options[b.choice[i]].id;
        if(x!=y) return x<y;
    } return false;
}
void keep(const Instance& p,const Solution& s,std::optional<Solution>& best) {
    if(feasible(p,s) && (!best || better(p,s,*best))) best=s;
}
void prune(Instance& p) {
    for(auto& obj:p.objects) {
        std::vector<Option> kept;
        for(std::size_t j=0;j<obj.options.size();++j) {
            auto& b=obj.options[j]; bool dominated=false;
            for(std::size_t k=0;k<obj.options.size();++k) if(k!=j) {
                auto& a=obj.options[k];
                // Resource dominance plus lexicographically better contribution.
                // Lower restore is needed only after cost, size and time all tie.
                if(a.size<=b.size && a.time<=b.time &&
                   std::tie(a.cost,a.size,a.time,a.restore,a.id)<std::tie(b.cost,b.size,b.time,b.restore,b.id)) {
                    dominated=true; break;
                }
            }
            if(!dominated) kept.push_back(b);
        } obj.options=std::move(kept);
    }
}
}
