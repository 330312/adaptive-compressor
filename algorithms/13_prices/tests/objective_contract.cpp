// Independent contracts for final objective optimization, including temporarily costly prefixes.
#define HYBRID_LIBRARY
#include "../13.cpp"
#include <cassert>

int main() {
    mt19937 rng(20261030);
    // Neither the profitable move nor either helper can be taken alone.
    // After the first helper the trial costs MORE than the saved feasible solution.
    // The second helper repays that expense; the complete exchange saves five.
    for (int trial=0;trial<200;++trial) {
        Solver v; v.n=3; v.obj.resize(3); v.capacity=v.budget=300;
        vector<int> p={0,1,2}; shuffle(p.begin(),p.end(),rng);
        for(auto& item:v.obj) {Option o;o.id=100;o.s=o.t=o.cost=o.d=100;item.opt.push_back(o);}
        auto add=[&](int i,int ds,int dt,int dc) {
            auto o=v.obj[i].opt[0];o.id=17;o.s+=ds;o.t+=dt;o.cost+=dc;o.d=o.cost;
            v.obj[i].opt.push_back(o);
        };
        add(p[0],10,0,-10);add(p[1],-20,5,30);add(p[2],10,-5,-25);
        assert(v.prepare());v.best=v.evaluate(vector<int>(3));v.found=true;
        auto before=v.best;
        Solver::Pools pool;
        pool[0].push_back({10,p[0],1});
        pool[1].push_back({1,p[1],1});pool[2].push_back({1,p[2],1});
        v.improveIncumbent(pool,Solver::Clock::now()+chrono::seconds(1));
        assert(v.feasible(v.best)&&before.cost-v.best.cost==5);
        assert(v.evaluate(v.best.x).cost==v.best.cost);
    }
    // Both repair paths must compete on their completed solutions. A heuristic
    // with a cost-based name must not displace a better legacy repair candidate.
    for(int trial=0;trial<300;++trial) {
        Solver v;v.n=8;v.obj.resize(v.n);v.capacity=v.budget=0;
        for(auto& item:v.obj){
            for(int j=0;j<4;++j){Option o;o.id=40-j;o.s=1+rng()%100;o.t=rng()%100;
                o.cost=o.d=1+rng()%200;item.opt.push_back(o);}
            v.capacity+=item.opt[0].s;v.budget+=item.opt[0].t;
        }
        assert(v.prepare());v.best=v.evaluate(vector<int>(v.n));v.found=true;
        auto saved=v.best, start=v.choose(1), legacy=start, combined=start;
        v.repairFeasibility(legacy);if(v.feasible(legacy))v.improve(legacy);
        v.repair(combined);
        if(v.feasible(legacy))assert(v.feasible(combined)&&!v.better(legacy,combined));
        assert(v.best.x==saved.x&&v.best.cost==saved.cost);
    }
    // Check the entire solver against exhaustive complete-objective enumeration.
    // This verifies that a feasible fallback is an upper bound, never an optimality signal.
    for(int trial=0;trial<400;++trial) {
        Solver v;v.n=2+rng()%6;v.obj.resize(v.n);v.initial.resize(v.n);v.capacity=v.budget=0;
        for(int i=0;i<v.n;++i) {
            int m=2+rng()%3;
            for(int j=0;j<m;++j) {
                Option o;o.id=100-j;o.s=1+rng()%100;o.t=rng()%100;o.d=rng()%50;
                o.cost=3*o.s+2*o.t+o.d;v.obj[i].opt.push_back(o);
            }
            v.initial[i]=v.obj[i].opt[0];v.capacity+=v.initial[i].s;v.budget+=v.initial[i].t;
        }
        auto expected=v.evaluate(vector<int>(v.n));
        vector<int> x(v.n);
        function<void(int)> visit=[&](int p) {
            if(p==v.n){auto a=v.evaluate(x);if(v.feasible(a)&&v.better(a,expected))expected=a;return;}
            for(int j=0;j<(int)v.obj[p].opt.size();++j){x[p]=j;visit(p+1);}
        };
        visit(0);
        assert(v.prepare());assert(v.solve());
        auto actual=v.evaluate(v.best.x);
        assert(tie(actual.cost,actual.s,actual.t,actual.d)==
               tie(expected.cost,expected.s,expected.t,expected.d));
        for(int i=0;i<v.n;++i)assert(v.obj[i].opt[actual.x[i]].id==100-expected.x[i]);
    }
    cout<<"200 temporarily costly cross-resource exchanges, 300 repair preservation checks and 400 full-solver exact comparisons passed\n";
}
