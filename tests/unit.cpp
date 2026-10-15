#include "strategy.hpp"
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <limits>
using namespace compression;
static void require(bool b){if(!b) throw std::runtime_error("unit assertion failed");}
int main(){
    auto big=mul(Int(1000000000000LL),Int(1000000000000LL));
    require(decimal(big)=="1000000000000000000000000");
    bool overflow=false;try{mul(big,big);}catch(const std::overflow_error&){overflow=true;}require(overflow);
    std::istringstream raw("1 1 100 10 0 0 0 7 0 100 1 1 5 5 9 0 8 1 1 100 50 2 5 2 2 1 100 60 1 1 2 59 30 1 1 3 2 1 100 60 1 1 1 60 30 1 1 4 1 2 100 40 1 6");
    auto p=read_instances(raw)[0];require(p.objects[0].options.size()==2);
    Config cfg;Deadline dl(10000);auto a=exact(p,cfg,dl);auto b=pareto_dp(p,cfg,dl);
    require(a.complete && b.complete && a.best && b.best);
    require(p.objects[0].options[a.best->choice[0]].id==8);
    require(!better(p,*a.best,*b.best) && !better(p,*b.best,*a.best));
    // Exact same objective and resource totals: smaller option ID wins even if
    // it appears later in input. Dominance must preserve this rule.
    Instance tie{10,10,{{1,{{9,5,2,1,0},{2,5,2,1,0},{1,5,2,2,0}}}}};
    prune(tie);require(tie.objects[0].options.size()==1 && tie.objects[0].options[0].id==2);
    Instance impossible{0,0,{{1,{{0,1,0,0,0}}}}};
    auto no=exact(impossible,cfg,dl);require(no.complete && !no.best);
    // A feasible pair exchange exists, though no one-object objective descent does.
    Instance exchange{10,10,{{1,{{0,5,5,0,10},{1,3,7,0,1}}},{2,{{0,5,5,0,10},{1,7,3,0,1}}}}};
    auto ex=exact(exchange,cfg,dl);require(ex.best && ex.best->cost==2);
    auto h=heuristic(exchange,cfg,dl);require(h.best && h.best->cost==2);
    std::cout<<"unit tests passed\n";
}
