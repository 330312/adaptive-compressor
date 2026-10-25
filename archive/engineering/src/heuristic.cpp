#include "strategy.hpp"
#include <algorithm>
#include <cmath>
#include <tuple>

namespace compression {
namespace {
long double real(Int x){return static_cast<long double>(x);}
long double violation(const Instance& p,const Solution& s) {
    return std::max(0.0L,real(s.size-p.capacity))/std::max(1.0L,real(p.capacity))+
           std::max(0.0L,real(s.time-p.budget))/std::max(1.0L,real(p.budget));
}
void change(const Instance& p,Solution& s,std::size_t i,int k) {
    auto& a=p.objects[i].options[s.choice[i]];auto& b=p.objects[i].options[k];
    s.size=add(s.size-a.size,b.size);s.time=add(s.time-a.time,b.time);
    s.cost=add(s.cost-a.cost,b.cost);s.restore=add(s.restore-a.restore,b.restore);s.choice[i]=k;
}
struct Move {std::size_t i;int k;Int ds,dt,dj,dd;};
// Scalar trial totals deliberately do not copy O(N) choices for every candidate.
Solution trial(const Solution& s,const Move& m) {
    auto shift=[](Int value,Int delta) {return delta>=0?add(value,delta):value-(-delta);};
    Solution v;v.size=shift(s.size,m.ds);v.time=shift(s.time,m.dt);v.cost=shift(s.cost,m.dj);v.restore=shift(s.restore,m.dd);return v;
}
std::vector<Move> pool(const Instance& p,const Solution& s,int cap,bool repairing) {
    std::vector<Move> moves;
    for(std::size_t i=0;i<p.objects.size();++i) {
        auto& a=p.objects[i].options[s.choice[i]];
        for(std::size_t k=0;k<p.objects[i].options.size();++k) if(static_cast<int>(k)!=s.choice[i]) {
            auto& b=p.objects[i].options[k];moves.push_back({i,static_cast<int>(k),b.size-a.size,b.time-a.time,b.cost-a.cost,b.restore-a.restore});
        }
    }
    auto key=[&](const Move& m) {
        return repairing ? violation(p,trial(s,m))-violation(p,s) : real(m.dj);
    };
    // Reserve representatives of space releasing, time releasing and objective
    // improving moves: a single objective-sorted pool misses useful exchanges.
    std::vector<Move> selected;
    auto take=[&](auto less) {
        auto count=std::min(moves.size(),static_cast<std::size_t>(std::max(1,cap/3)));
        std::partial_sort(moves.begin(),moves.begin()+static_cast<std::ptrdiff_t>(count),moves.end(),less);
        selected.insert(selected.end(),moves.begin(),moves.begin()+static_cast<std::ptrdiff_t>(count));
    };
    auto tie=[](const Move& a,const Move& b){return std::tie(a.i,a.k)<std::tie(b.i,b.k);};
    take([&](auto& a,auto& b){return a.ds!=b.ds?a.ds<b.ds:tie(a,b);});
    take([&](auto& a,auto& b){return a.dt!=b.dt?a.dt<b.dt:tie(a,b);});
    take([&](auto& a,auto& b){auto x=key(a),y=key(b);return x!=y?x<y:tie(a,b);});
    std::sort(selected.begin(),selected.end(),tie);
    selected.erase(std::unique(selected.begin(),selected.end(),[](auto& a,auto& b){return a.i==b.i && a.k==b.k;}),selected.end());
    return selected;
}
bool pair_step(const Instance& p,Solution& s,int cap,bool repairing,const Deadline& dl) {
    if(dl.expired()) return false;
    auto moves=pool(p,s,cap,repairing);bool found=false;Move am{},bm{};long double bv=violation(p,s);
    std::optional<Solution> best;
    // Compare at most four changed positions rather than copying N choices
    // per trial. All other option IDs are identical in both complete solutions.
    auto lex_less=[&](const Move& a,const Move& b,const Move& c,const Move& d) {
        std::vector<std::size_t> indices{a.i,b.i,c.i,d.i};std::sort(indices.begin(),indices.end());
        auto id=[&](std::size_t i,const Move& x,const Move& y) {
            int k=s.choice[i];if(i==x.i) k=x.k;if(i==y.i) k=y.k;return p.objects[i].options[k].id;
        };
        for(auto i:indices){auto x=id(i,a,b),y=id(i,c,d);if(x!=y)return x<y;}return false;
    };
    for(auto& a:moves) for(auto& b:moves) if(a.i!=b.i) {
        if(dl.expired()) return false;
        auto v=trial(trial(s,a),b);
        if(repairing) {
            auto vv=violation(p,v);
            if(vv<bv) {bv=vv;am=a;bm=b;found=true;}
        } else if(feasible(p,v)) {
            auto vk=std::tie(v.cost,v.size,v.time,v.restore),sk=std::tie(s.cost,s.size,s.time,s.restore);
            Move unchangedA=a,unchangedB=b;unchangedA.k=s.choice[a.i];unchangedB.k=s.choice[b.i];
            if(vk>sk || (vk==sk && !lex_less(a,b,unchangedA,unchangedB))) continue;
            if(!best || vk<std::tie(best->cost,best->size,best->time,best->restore) ||
               (vk==std::tie(best->cost,best->size,best->time,best->restore) && lex_less(a,b,am,bm))) {
                best=std::move(v);am=a;bm=b;found=true;
            }
        }
    }
    if(found){change(p,s,am.i,am.k);change(p,s,bm.i,bm.k);}return found;
}
void repair(const Instance& p,Solution& s,const Config& cfg,const Deadline& dl) {
    for(int pass=0;pass<cfg.repair_passes && !feasible(p,s) && !dl.expired();++pass) {
        bool progress=false;
        for(std::size_t i=0;i<p.objects.size() && !feasible(p,s);++i) {
            if(i%256==0 && dl.expired()) return;
            int best=s.choice[i];auto bv=violation(p,s);auto& a=p.objects[i].options[s.choice[i]];
            for(std::size_t k=0;k<p.objects[i].options.size();++k) {
                auto& b=p.objects[i].options[k];Move m{i,static_cast<int>(k),b.size-a.size,b.time-a.time,0,0};
                auto vv=violation(p,trial(s,m));
                if(vv<bv) {bv=vv;best=static_cast<int>(k);}
            }
            if(best!=s.choice[i]) {change(p,s,i,best);progress=true;}
        }
        if(!feasible(p,s) && !pair_step(p,s,cfg.pool_size,true,dl) && !progress) break;
    }
}
void improve(const Instance& p,Solution& s,const Config& cfg,const Deadline& dl) {
    for(int pass=0;pass<3 && !dl.expired();++pass) {
        bool changed=false;
        for(std::size_t i=0;i<p.objects.size();++i) {
            if(i%256==0 && dl.expired()) return;
            int best=s.choice[i];auto& a=p.objects[i].options[s.choice[i]];
            for(std::size_t k=0;k<p.objects[i].options.size();++k) {
                auto& b=p.objects[i].options[k];auto& c=p.objects[i].options[best];
                if(s.size-a.size+b.size<=p.capacity && s.time-a.time+b.time<=p.budget &&
                   std::tie(b.cost,b.size,b.time,b.restore,b.id)<std::tie(c.cost,c.size,c.time,c.restore,c.id)) best=static_cast<int>(k);
            }
            if(best!=s.choice[i]) {change(p,s,i,best);changed=true;}
        }
        if(!pair_step(p,s,cfg.pool_size,false,dl) && !changed) break;
    }
}
}
SearchResult heuristic(const Instance& p,const Config& cfg,const Deadline& dl) {
    SearchResult result;
    // If the componentwise unconstrained optimum is feasible, it is also the
    // constrained global optimum, including every level of the tie order.
    std::vector<int> independent(p.objects.size());
    for(std::size_t i=0;i<p.objects.size();++i) {
        auto& os=p.objects[i].options;
        for(std::size_t k=1;k<os.size();++k) {
            auto& a=os[k];auto& b=os[independent[i]];
            if(std::tie(a.cost,a.size,a.time,a.restore,a.id)<std::tie(b.cost,b.size,b.time,b.restore,b.id)) independent[i]=static_cast<int>(k);
        }
    }
    auto unconstrained=evaluate(p,independent);
    if(feasible(p,unconstrained)){result.best=std::move(unconstrained);result.complete=true;return result;}
    // Feasibility-only support search. Ignore objective prices initially:
    // minimizing S + rho*T traces the resource trade-off frontier.
    // For positive rho a minimizer cannot exceed BOTH budgets if a feasible
    // assignment exists. Bisection is useful but unsupported feasible points
    // remain possible; this is not a general feasibility certificate.
    long double low=0,high=0,rho=0;
    for(int it=0;it<40 && !dl.expired();++it) {
        std::vector<int> x(p.objects.size());
        for(std::size_t i=0;i<p.objects.size();++i) {
            auto& os=p.objects[i].options;long double best=0;
            for(std::size_t k=0;k<os.size();++k) {
                auto& a=os[k];auto& b=os[x[i]];
                auto value=real(a.size)+rho*real(a.time);
                if(k==0 || value<best || (value==best && std::tie(a.cost,a.size,a.time,a.restore,a.id)<std::tie(b.cost,b.size,b.time,b.restore,b.id))) {
                    x[i]=static_cast<int>(k);best=value;
                }
            }
        }
        auto s=evaluate(p,x);++result.work;
        if(feasible(p,s)){keep(p,s,result.best);break;}
        if(s.size>p.capacity && s.time>p.budget) break;
        if(s.size>p.capacity) high=rho;else low=rho;
        rho=high>0?(low+high)/2:(rho>0?rho*2:1);
    }
    Int maxcost=1;
    for(auto& obj:p.objects) for(auto& o:obj.options) maxcost=std::max(maxcost,o.cost);
    long double cs=real(maxcost)*std::max<std::size_t>(1,p.objects.size());
    long double ss=std::max(1.0L,real(p.capacity)),ts=std::max(1.0L,real(p.budget));
    long double ls=0,lt=0;
    for(int iteration=0;iteration<cfg.iterations && !dl.expired();++iteration) {
        std::vector<int> x(p.objects.size());
        for(std::size_t i=0;i<p.objects.size();++i) {
            auto& os=p.objects[i].options;long double bv=0;
            for(std::size_t k=0;k<os.size();++k) {
                auto& o=os[k];long double v=real(o.cost)/cs+ls*real(o.size)/ss+lt*real(o.time)/ts;
                // Diverse initial seeds, without assumptions about A/B/C ranking.
                if(iteration==1) v=real(o.size)/ss;
                if(iteration==2) v=real(o.time)/ts;
                auto& b=os[x[i]];
                if(k==0 || v<bv || (v==bv && std::tie(o.cost,o.size,o.time,o.restore,o.id)<std::tie(b.cost,b.size,b.time,b.restore,b.id))) {bv=v;x[i]=static_cast<int>(k);}
            }
        }
        auto s=evaluate(p,x);++result.work;
        keep(p,s,result.best);
        auto step=2.0L/std::sqrt(static_cast<long double>(iteration+1));
        ls=std::max(0.0L,ls+step*real(s.size-p.capacity)/ss);
        lt=std::max(0.0L,lt+step*real(s.time-p.budget)/ts);
        if(iteration<4 || iteration%6==0 || iteration+1==cfg.iterations) {
            if(!feasible(p,s)) repair(p,s,cfg,dl);
            keep(p,s,result.best);
        }
    }
    if(result.best) {
        auto s=*result.best;improve(p,s,cfg,dl);keep(p,evaluate(p,s.choice),result.best);
    }
    return result;
}
}
