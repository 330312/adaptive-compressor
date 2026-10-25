#include "strategy.hpp"
#include <istream>
#include <ostream>
#include <set>
#include <stdexcept>

namespace compression {
static long long number(std::istream& in) {
    long long v; if(!(in>>v) || v<0) throw std::runtime_error("expected nonnegative int64 token"); return v;
}
Instance read_instance(std::istream& in) {
        auto n=number(in); if(n>100000) throw std::runtime_error("N exceeds archived limit");
        Instance p; p.capacity=number(in);p.budget=number(in);
        Int wr=number(in),wc=number(in),ws=number(in);
        std::set<long long> ids;
        for(long long i=0;i<n;++i) {
            Object obj;obj.id=number(in);
            if(!ids.insert(obj.id).second) throw std::runtime_error("duplicate object ID");
            auto type=number(in);if(type>5) throw std::runtime_error("unknown data type");
            Int original=number(in),freq=number(in),priority=number(in),latency=number(in);
            auto m=number(in);if(m<1 || m>10) throw std::runtime_error("invalid option count");
            std::set<long long> option_ids;
            for(long long j=0;j<m;++j) {
                Option o{};o.id=number(in);auto stages=number(in);
                if(!option_ids.insert(o.id).second || stages>2) throw std::runtime_error("duplicate option ID or invalid stage count");
                o.size=original;bool valid=true;long long previous=-1;
                for(long long k=0;k<stages;++k) {
                    auto alg=number(in);Int input=number(in),output=number(in),t=number(in),d=number(in);
                    valid=valid && alg>=1 && alg<=3 && alg!=previous && input==o.size;
                    previous=alg;o.size=output;o.time=add(o.time,t);o.restore=add(o.restore,d);
                }
                if(!valid || o.restore>latency) continue;
                o.cost=add(add(mul(mul(mul(wr,priority),freq),o.restore),mul(wc,o.time)),mul(ws,o.size));
                obj.options.push_back(o);
            }
            if(obj.options.empty()) throw std::runtime_error("object has no legal option");
            p.objects.push_back(std::move(obj));
        } return p;
}
std::vector<Instance> read_instances(std::istream& in) {
    auto q=number(in); if(q>100000) throw std::runtime_error("too many cases");
    std::vector<Instance> cases;
    for(long long c=0;c<q;++c) cases.push_back(read_instance(in));
    std::string extra;if(in>>extra) throw std::runtime_error("unexpected trailing input");
    return cases;
}
void write_solution(std::ostream& out,int id,const Instance& p,const Solution& s) {
    auto checked=evaluate(p,s.choice);
    if(!feasible(p,checked)) throw std::runtime_error("refusing to output infeasible solution");
    out<<"Case #"<<id<<":\n";
    for(std::size_t i=0;i<p.objects.size();++i) out<<p.objects[i].id<<' '<<p.objects[i].options[s.choice[i]].id<<'\n';
}
}
