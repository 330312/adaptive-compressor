// 固定种子对照完整枚举；含大整数、完整决胜、同对象排除与万级规模基准。
#define main compressor_main
#include "../algorithms/baseline_hybrid.cpp"
#undef main
#include <cassert>

// 完整枚举一次最优严格降代价双点替换，作为多轮调用的独立参照。
Solution brutePair(const Solver& v){
    auto expected=v.best;
    for(int a=0;a<v.n;++a)for(int b=a+1;b<v.n;++b)
        for(int j=0;j<(int)v.obj[a].opt.size();++j)if(j!=v.best.x[a])
            for(int k=0;k<(int)v.obj[b].opt.size();++k)if(k!=v.best.x[b]){
                auto x=v.best.x;x[a]=j;x[b]=k;auto cur=v.evaluate(x);
                if(cur.cost<v.best.cost && v.feasible(cur) && v.better(cur,expected))expected=cur;
            }
    return expected;
}

int main(){
    mt19937 rng(20261030);
    for(int tc=0;tc<10000;++tc){
        Solver v;v.n=2+rng()%14;v.obj.resize(v.n);v.found=true;
        vector<int> ids(v.n);iota(ids.begin(),ids.end(),0);
        vector<int> x(v.n);
        for(int i:ids){
            int m=1+rng()%8;
            vector<int> names(m);iota(names.begin(),names.end(),1);shuffle(names.begin(),names.end(),rng);
            for(int j=0;j<m;++j){Option o;o.id=names[j];o.s=rng()%15;o.t=rng()%15;o.d=rng()%4;o.cost=rng()%8;if(tc%2){i128 scale=i128(1)<<60;o.s*=scale;o.t*=scale;o.d*=scale;o.cost*=scale;}v.obj[i].opt.push_back(o);}
            x[i]=rng()%m;
        }
        v.best=v.evaluate(x);v.capacity=v.best.s+rng()%10;v.budget=v.best.t+rng()%10;
        auto initial=v.best,expected=v.best;
        for(int a:ids)for(int b=a+1;b<v.n;++b)
            for(int j=0;j<(int)v.obj[a].opt.size();++j)if(j!=x[a])
                for(int k=0;k<(int)v.obj[b].opt.size();++k)if(k!=x[b]){
                    auto z=x;z[a]=j;z[b]=k;auto s=v.evaluate(z);
                    if(s.cost<v.best.cost && v.feasible(s) && v.better(s,expected))expected=s;
                }
        v.improvePair(ids,Solver::Clock::now()+chrono::seconds(5));
        if(v.best.x!=expected.x){cerr<<"Mismatch "<<tc<<'\n';return 1;}
        if(tc<300){
            v.best=initial;
            for(int round=0;round<4;++round)v.best=brutePair(v);
            auto repeated=v.best;v.best=initial;
            v.improvePairs(ids,Solver::Clock::now()+chrono::seconds(5));
            assert(v.best.x==repeated.x);
            auto saved=v.best;
            v.improvePairs(ids,Solver::Clock::now());
            assert(v.best.x==saved.x);
        }
    }
    cerr<<"10000 randomized exhaustive comparisons passed\n";
    cerr<<"300 repeated-pair exhaustive comparisons and expired-budget checks passed\n";
    Solver v;v.n=10000;v.obj.resize(v.n);v.found=true;
    vector<int> ids(v.n);iota(ids.begin(),ids.end(),0);
    for(int i:ids){
        Option o;o.id=0;o.s=o.t=o.cost=10;v.obj[i].opt.push_back(o);
        for(int j=1;j<=9;++j){o.id=j;o.s=i%2?15:5;o.t=i%2?5:15;o.cost=i%2?11:8;v.obj[i].opt.push_back(o);}
    }
    v.best=v.evaluate(vector<int>(v.n));v.capacity=v.best.s;v.budget=v.best.t;
    v.improvePair(ids,Solver::Clock::now()+chrono::seconds(5));
    assert(v.feasible(v.best) && v.best.cost<=100000);
    cerr<<"10000 objects / 90000 moves: "<<v.pairMs<<"ms, queries="<<v.pairChecks<<'\n';
}
