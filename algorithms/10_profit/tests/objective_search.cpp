// 独立随机验证：已有可行解时，仍搜索真实目标最优的组合；不读取任何测试集。
#define HYBRID_LIBRARY
#include "../10.cpp"
#include <cassert>

// 完整枚举全部组合，核对完整决胜顺序，不复用被测搜索的索引或剪枝。
Solution brute(const Solver& v){
    Solution best=v.best;
    vector<int> x(v.n);
    function<void(int)> visit=[&](int i){
        if(i==v.n){auto cur=v.evaluate(x);if(v.feasible(cur)&&v.better(cur,best))best=cur;return;}
        for(int j=0;j<(int)v.obj[i].opt.size();++j){x[i]=j;visit(i+1);}
    };
    visit(0);return best;
}

int main(){
    mt19937 rng(20261113);
    // 两个资源同时限制时，索引返回最低代价者，而非最省某项资源者。
    for(int tc=0;tc<200;++tc){
        vector<Solver::CostRow> rows(1+rng()%150);
        for(int i=0;i<(int)rows.size();++i){
            auto& r=rows[i];r.x=rng()%60;r.y=rng()%60;r.d=rng()%10;
            r.cost=(i128)(rng()%20)*(tc%2?100000000000000000LL:1);r.lex=i;
        }
        bool axis=tc%2;
        Solver::CostIndex index(rows,axis);
        assert(index.build(Solver::Clock::now()+chrono::seconds(1)));
        for(int q=0;q<50;++q){
            int lo=rng()%65-3,hi=lo+rng()%50,time=rng()%65-3,expected=-1;
            for(int i=0;i<(int)rows.size();++i)
                if(rows[i].x>=lo && rows[i].x<=hi && rows[i].y<=time)
                    if(expected<0||Solver::lessRow(rows[i],rows[expected],axis))expected=i;
            assert(index.query(lo,hi,time)==expected);
        }
    }
    int streamImproved=0,modImproved=0;
    for(int tc=0;tc<160;++tc){
        Solver v;v.n=2+rng()%7;v.obj.resize(v.n);
        vector<int> ids(v.n),x(v.n);iota(ids.begin(),ids.end(),0);
        i128 scale=tc%2?100000000000000000LL:1;
        v.capacity=v.budget=0;
        for(int i:ids){
            for(int j=0,m=2+rng()%3;j<m;++j){
                Option o;o.id=101-17*j;o.s=1+rng()%20;o.t=1+rng()%20;o.d=rng()%10;
                o.cost=scale*o.d+2*o.s+3*o.t;v.obj[i].opt.push_back(o);
            }
            x[i]=rng()%v.obj[i].opt.size();
            v.capacity+=v.obj[i].opt[x[i]].s;v.budget+=v.obj[i].opt[x[i]].t;
        }
        assert(v.prepare());v.best=v.evaluate(x);v.found=true;
        auto before=v.best,expected=brute(v),cur=v.best;
        v.streamCore(cur,ids,Solver::Clock::now()+chrono::seconds(2));
        assert(v.streamComplete && v.best.x==expected.x);
        streamImproved+=v.better(v.best,before);
    }
    // 两段空间相加可能超过 int64，即使每段都能放入；仍需精确排除而非溢出。
    {
        Solver wide;wide.n=4;wide.obj.resize(4);wide.capacity=(i128)7000000000000000000LL;wide.budget=4;
        for(auto& item:wide.obj)item.opt={{101,1000000000000000000LL,1,10,10},
            {53,3000000000000000000LL,0,1,1},{19,6000000000000000000LL,0,0,0}};
        assert(wide.prepare());wide.best=wide.evaluate(vector<int>(4));wide.found=true;
        auto expected=brute(wide),cur=wide.best;
        wide.streamCore(cur,{0,1,2,3},Solver::Clock::now()+chrono::seconds(1));
        assert(wide.streamComplete && wide.best.x==expected.x && wide.best.cost==31);
    }
    for(int tc=0;tc<50;++tc){
        Solver v;v.n=8+rng()%5;v.obj.resize(v.n);
        vector<int> ids(v.n),x(v.n);iota(ids.begin(),ids.end(),0);
        v.capacity=v.budget=0;
        for(int i:ids){
            for(int j=0;j<2;++j){
                Option o;o.id=70-j*31;o.s=1+rng()%150;o.t=200-o.s;o.d=rng()%20;
                o.cost=o.d*(tc%2?(i128)100000000000000000LL:1);v.obj[i].opt.push_back(o);
            }
            v.capacity+=v.obj[i].opt[0].s;v.budget+=v.obj[i].opt[0].t;
        }
        assert(v.prepare());v.best=v.evaluate(x);v.found=true;
        // 全部候选满足 s+t=200，双预算总和为 200N，因此可行解的两项总量均固定。
        v.lowerSpace=v.capacity;v.lowerTime=v.budget;
        v.useLowHash=true; // 小核心的组合密度可能较低，显式启用低密度试探。
        auto before=v.best,expected=brute(v),cur=v.best;
        v.modularCore(cur,ids,Solver::Clock::now()+chrono::seconds(2));
        if(v.best.x!=expected.x){
            cerr<<"modular mismatch case="<<tc<<" n="<<v.n<<" rounds="<<v.modRounds
                <<" pairs="<<v.modPairs<<" got="<<(long long)(v.best.cost/(tc%2?100000000000000000LL:1))
                <<" expected="<<(long long)(expected.cost/(tc%2?100000000000000000LL:1))<<'\n';return 1;
        }
        modImproved+=v.better(v.best,before);
    }
    // 非零宽度：两项预算允许五单位余量，查询必须覆盖整个真实资源区间。
    for(int tc=0;tc<40;++tc){
        Solver narrow;narrow.n=12;narrow.obj.resize(12);
        vector<int> ids(12),x(12);iota(ids.begin(),ids.end(),0);
        narrow.capacity=narrow.budget=0;
        for(int i:ids){
            int base=10+rng()%20,delta=80+rng()%40;
            for(int j=0;j<2;++j){
                Option o;o.id=91-61*j;o.s=base+j*delta;o.t=200-o.s;o.d=rng()%30;
                o.cost=(i128)o.d*100000000000000000LL;narrow.obj[i].opt.push_back(o);
            }
            x[i]=i%2;narrow.capacity+=narrow.obj[i].opt[x[i]].s;
            narrow.budget+=narrow.obj[i].opt[x[i]].t;
        }
        narrow.capacity+=2;narrow.budget+=3;
        assert(narrow.prepare());narrow.best=narrow.evaluate(x);narrow.found=true;
        narrow.lowerSpace=2400-narrow.budget;narrow.lowerTime=2400-narrow.capacity;
        auto expected=brute(narrow),cur=narrow.best;
        narrow.modularCore(cur,ids,Solver::Clock::now()+chrono::seconds(2));
        assert(narrow.modRounds>0 && narrow.best.x==expected.x);
    }
    // 右半有更贵但更省空间的候选。采样必须按代价查询并继续越过第一份改进。
    Solver v;v.n=19;v.obj.resize(v.n);v.capacity=v.budget=38;
    vector<int> ids(v.n);iota(ids.begin(),ids.end(),0);
    for(auto& item:v.obj)item.opt={{37,1,1,10,10},{19,2,2,0,0}};
    assert(v.prepare());v.best=v.evaluate(vector<int>(v.n));v.found=true;
    auto cur=v.best;
    v.sampleCore(cur,ids,Solver::Clock::now()+chrono::seconds(2));
    assert(v.best.cost==0 && v.feasible(v.best));
    auto saved=v.best;
    v.streamCore(cur,ids,Solver::Clock::now());
    assert(v.best.x==saved.x && !v.streamComplete);

    // 试探子空间必须保留已有上界，并在结束后将其编号映射回完整候选数组。
    Solver sub;sub.n=6;sub.obj.resize(6);sub.capacity=sub.budget=8;
    sub.tightS=sub.tightT=1;
    vector<int> subIds(6);iota(subIds.begin(),subIds.end(),0);
    for(auto& item:sub.obj)item.opt={{101,1,1,100,100},{53,2,2,30,30},{19,3,3,1,1}};
    assert(sub.prepare());vector<int> initial(6);initial[3]=2;
    sub.best=sub.evaluate(initial);sub.found=true;
    auto expected=brute(sub),subStart=sub.best;
    assert(sub.shortlist(subStart,subIds,Solver::Clock::now()+chrono::seconds(2)));
    assert(sub.best.x==expected.x && sub.feasible(sub.best) && !sub.streamComplete);
    assert(!sub.shortlist(subStart,subIds,Solver::Clock::now()+chrono::seconds(2)));
    assert(sub.best.x==expected.x && subStart.x==expected.x);
    for(const auto& item:sub.obj)
        assert(item.opt.size()==3 && item.opt[0].id==101 && item.opt[1].id==53 && item.opt[2].id==19);

    // 全流程已带 fallback，上界也已可行；仍需进入规模允许的全局目标搜索。
    Solver pipeline;pipeline.n=42;pipeline.obj.resize(42);pipeline.initial.resize(42);
    pipeline.capacity=pipeline.budget=84;pipeline.beamLimit=0;
    pipeline.usePriceCut=false;pipeline.useMod=false;
    for(int i=0;i<42;++i){
        pipeline.obj[i].opt={{101,1,3,10+i,10+i},{19,3,1,0,0}};
        pipeline.initial[i]=pipeline.obj[i].opt[i%2];
    }
    pipeline.searchLimit=800;pipeline.deadline=Solver::Clock::now()+chrono::milliseconds(800);
    assert(pipeline.prepare() && pipeline.solve());
    assert(pipeline.streamPairs>0 && pipeline.best.cost<=630 && pipeline.feasible(pipeline.best));
    if(pipeline.smallComplete)assert(pipeline.best.cost==420);
    cout<<"200 indexes / 10000 exact queries passed\n";
    cout<<"160 complete objective streams matched brute force; improved "<<streamImproved<<" feasible starts\n";
    cout<<"50 objective modular searches matched brute force; improved "<<modImproved<<" feasible starts\n";
    cout<<"40 nonzero-width modular searches matched brute force\n";
    cout<<"Sampling continues to cost optimum; expired search preserves incumbent\n";
    cout<<"Shortlist preserves incumbent, complete candidate arrays and exact ID mapping\n";
    cout<<"Full pipeline runs global objective search with an existing fallback\n";
}
