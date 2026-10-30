// Exhaustive oracle: shared objects may take A or B, never both. No dataset is read.
#define HYBRID_LIBRARY
#include "../14.cpp"
#include <cassert>

int main(){
    mt19937 rng(26301401);
    for(int trial=0;trial<600;++trial){
        Solver v;v.n=6+rng()%4;v.obj.resize(v.n);v.capacity=v.budget=0;
        int as=2+rng()%14,at=2+rng()%14,bs=2+rng()%14,bt=1+rng()%14;
        int gain=5+rng()%100,loss=1+rng()%35;
        for(int i=0;i<v.n;++i){
            auto& item=v.obj[i];item.id=1000-i;
            Option base;base.id=83;base.s=base.t=100;base.cost=base.d=5000+rng()%100;
            item.opt.push_back(base);v.capacity+=base.s;v.budget+=base.t;
            int mode=trial%4,mask=3;
            if(mode==1)mask=i%2?1:2;
            if(mode==2)mask=i%3+1;
            if(mode==3)mask=i<2?3:1+rng()%3;
            if(mask&1){auto o=base;o.id=7;o.s+=as;o.t-=at;o.cost-=gain;o.d-=gain;item.opt.push_back(o);}
            if(mask&2){auto o=base;o.id=29;o.s-=bs;o.t+=bt;o.cost+=loss;o.d+=loss;item.opt.push_back(o);}
        }
        shuffle(v.obj.begin(),v.obj.end(),rng);
        v.capacity+=rng()%6;v.budget+=rng()%6;
        assert(v.prepare());v.best=v.evaluate(vector<int>(v.n));v.found=true;
        auto before=v.best,expected=before;vector<int> x(v.n);
        function<void(int)> visit=[&](int p){
            if(p==v.n){auto a=v.evaluate(x);if(v.feasible(a)&&v.better(a,expected))expected=a;return;}
            for(int j=0;j<(int)v.obj[p].opt.size();++j){x[p]=j;visit(p+1);}
        };visit(0);
        v.bulkExchange(Solver::Clock::now()+chrono::seconds(2));
        auto actual=v.evaluate(v.best.x);
        if(actual.cost!=expected.cost){cerr<<"count/assignment mismatch trial="<<trial<<'\n';return 1;}
        assert(v.feasible(actual)&&!v.better(before,actual));
        assert(actual.s==v.best.s&&actual.t==v.best.t&&actual.d==v.best.d);
        if(v.bulkHits){int changed=0;for(int i=0;i<v.n;++i)changed+=v.best.x[i]!=before.x[i];assert(changed==v.bulkObjects);}
        auto saved=v.best;int calls=v.bulkCalls;
        assert(!v.bulkExchange(Solver::Clock::now()-chrono::seconds(1)));assert(v.best.x==saved.x&&v.bulkCalls==calls);
        v.useBulkExchange=false;assert(!v.bulkExchange(Solver::Clock::now()+chrono::seconds(1)));assert(v.best.x==saved.x);
    }
    cout<<"600 full-enumeration shared/disjoint/partial/mixed eligibility problems match optimum cost; expired/disabled calls unchanged\n";
}
