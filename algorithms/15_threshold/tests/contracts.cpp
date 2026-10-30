// Synthetic checks for v15; no public inputs, IDs, metadata or targets are used.
#define HYBRID_LIBRARY
#include "../15.cpp"
#include <cassert>

static void same(const Solver& v,const Solution& expected){
    auto a=v.evaluate(v.best.x);
    assert(v.feasible(a));
    assert(tie(a.cost,a.s,a.t,a.d)==tie(expected.cost,expected.s,expected.t,expected.d));
    for(int i=0;i<v.n;++i)
        assert(v.obj[i].opt[a.x[i]].id==expected.x[i]);
}

int main(){
    mt19937 rng(26301431);
    // Check complete tie order against full enumeration, including arbitrary option IDs.
    for(int trial=0;trial<400;++trial){
        Solver v;v.n=2+rng()%6;v.obj.resize(v.n);v.initial.resize(v.n);v.capacity=v.budget=0;
        for(int i=0;i<v.n;++i){
            for(int j=0,m=2+rng()%3;j<m;++j){
                Option o;o.id=99-j*13;o.s=1+rng()%60;o.t=rng()%60;o.d=rng()%12;
                o.cost=3*o.s+2*o.t+o.d;v.obj[i].opt.push_back(o);
            }
            v.initial[i]=v.obj[i].opt[0];v.capacity+=v.initial[i].s;v.budget+=v.initial[i].t;
        }
        auto expected=v.evaluate(vector<int>(v.n));vector<int> x(v.n);
        function<void(int)> visit=[&](int p){
            if(p==v.n){auto a=v.evaluate(x);if(v.feasible(a)&&v.better(a,expected))expected=a;return;}
            for(int j=0;j<(int)v.obj[p].opt.size();++j){x[p]=j;visit(p+1);}
        };
        visit(0);
        for(int i=0;i<v.n;++i)expected.x[i]=v.obj[i].opt[expected.x[i]].id;
        assert(v.prepare());assert(v.solve());same(v,expected);
    }
    // Repeated disjoint move types: bulk, price probes and rational cuts must cooperate.
    for(int trial=0;trial<120;++trial){
        Solver v;int k=3+rng()%22,groups=2+rng()%8;v.n=k*groups;
        v.capacity=(i128)v.n*100;v.budget=0;v.obj.resize(v.n);v.initial.resize(v.n);
        int E=2+rng()%90,B=(k-1)*E+1+rng()%300;
        for(int i=0;i<v.n;++i){
            Option base;base.id=57;base.s=100;base.cost=base.d=B;
            auto alt=base;alt.id=3;alt.s+=(i%k==0?k-1:-1);alt.cost=alt.d=i%k==0?0:B+E;
            v.obj[i].opt={base,alt};v.initial[i]=base;
        }
        assert(v.prepare());v.seedInitial();assert(v.bulkExchange(Solver::Clock::now()+chrono::seconds(1)));
        i128 target=(i128)(k-1)*(B+E)*groups;
        assert(v.best.cost==target&&v.feasible(v.best));
        for(const auto& item:v.obj)for(const auto& o:item.opt)v.prices.push_back({o.value,o.space,o.time});
        v.save(v.choose(1));auto originalNear=v.near;
        v.refinePrices(Solver::Clock::now()+chrono::seconds(1));
        assert(v.near.size()==originalNear.size());
        for(size_t i=0;i<v.near.size();++i)assert(v.near[i].x==originalNear[i].x);
        assert(v.best.cost==target&&v.feasible(v.best));
        v.pruneByPrice(Solver::Clock::now()+chrono::seconds(2));
        assert(v.evaluate(v.best.x).cost==target);
        auto saved=v.best;int calls=v.refineCalls;
        v.refinePrices(Solver::Clock::now()-chrono::seconds(1));
        assert(v.best.x==saved.x&&v.refineCalls==calls);
        v.usePriceRefine=false;v.refinePrices(Solver::Clock::now()+chrono::seconds(1));
        assert(v.best.x==saved.x&&v.refineCalls==calls);
    }
    cout<<"400 full-solver exhaustive complete-tie checks; 120 bulk/threshold/cut interactions and disabled/expired calls passed\n";
}
