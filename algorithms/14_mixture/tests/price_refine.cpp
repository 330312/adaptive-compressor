// Independent generated thresholds; no cohort files, IDs, targets or parameters are read.
#define HYBRID_LIBRARY
#include "../14.cpp"
#include <cassert>

int main(){
    mt19937 rng(26301231);
    for(int trial=0;trial<180;++trial){
        int k=3+rng()%62, groups=1+rng()%12, E=1+rng()%700;
        int B=(k-1)*E+1+rng()%E, base=200+rng()%800;
        int axes=trial%3==0?2:1;
        Solver v;v.n=k*groups*axes;v.capacity=v.budget=0;v.obj.resize(v.n);v.initial.resize(v.n);
        for(int axis=0;axis<axes;++axis)for(int g=0;g<groups;++g)for(int j=0;j<k;++j){
            int i=(axis*groups+g)*k+j;auto& item=v.obj[i];item.id=10000-i;
            Option o;o.id=83;o.s=base;o.t=axes==2?base:0;o.cost=o.d=B;
            item.opt.push_back(o);v.initial[i]=o;v.capacity+=o.s;v.budget+=o.t;
            Option alt=o;alt.id=7;
            int delta=j==0?k-1:-1;
            if(axis==0)alt.s+=delta;else alt.t+=delta;
            alt.cost=alt.d=j==0?0:B+E;item.opt.push_back(alt);
            Option expensiveResource=o;expensiveResource.id=29;
            if(axis==0)expensiveResource.s+=4*k;else expensiveResource.t+=4*k;
            expensiveResource.cost=expensiveResource.d=0;item.opt.push_back(expensiveResource);
        }
        // Shuffle objects; IDs and adjacency cannot reveal a compensation group.
        vector<int> order(v.n);iota(order.begin(),order.end(),0);shuffle(order.begin(),order.end(),rng);
        auto objects=v.obj;auto initial=v.initial;
        for(int i=0;i<v.n;++i){v.obj[i]=objects[order[i]];v.initial[i]=initial[order[i]];}
        assert(v.prepare());v.seedInitial();
        for(const auto& item:v.obj)for(const auto& o:item.opt)v.prices.push_back({o.value,o.space,o.time});
        auto before=v.best;
        v.refinePrices(Solver::Clock::now()+chrono::seconds(2));
        i128 target=(i128)(k-1)*(B+E)*groups*axes;
        if(v.best.cost!=target){cerr<<"threshold miss trial="<<trial<<" k="<<k<<" axes="<<axes<<'\n';return 1;}
        assert(v.feasible(v.best)&&!v.better(before,v.best));
        auto checked=v.evaluate(v.best.x);assert(checked.cost==v.best.cost&&checked.s==v.best.s&&checked.t==v.best.t);
        auto saved=v.best;v.refinePrices(Solver::Clock::now()-chrono::seconds(1));assert(v.best.x==saved.x);
    }
    cout<<"180 shuffled one/two-resource threshold families reach their constructive optimum; expired calls unchanged\n";
}
