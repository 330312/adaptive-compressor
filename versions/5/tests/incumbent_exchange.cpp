// 只使用独立随机生成的数据，不读取官方测试、编号或参考答案。
#define HYBRID_LIBRARY
#include "../algorithms/baseline_hybrid.cpp"
#include <cassert>

// 检查一个已知可行起点：单点/双点结束后，再尝试多对象交换。
// 每种方法都用精确整数验算，过期调用也必须保留当前最好答案。
bool check(Solver& v) {
    vector<int> ids(v.n);iota(ids.begin(),ids.end(),0);
    assert(v.prepare());
    v.best=v.evaluate(vector<int>(v.n));v.found=true;
    v.improve(v.best);
    v.improvePair(ids,Solver::Clock::now()+chrono::seconds(1));
    auto before=v.best;
    auto pool=v.buildPools(v.best,64,&ids);
    v.improveIncumbent(pool,Solver::Clock::now()+chrono::milliseconds(100));
    auto actual=v.evaluate(v.best.x);
    assert(v.feasible(actual));
    assert(actual.s==v.best.s && actual.t==v.best.t && actual.d==v.best.d && actual.cost==v.best.cost);
    assert(!v.better(before,v.best));
    auto saved=v.best;
    v.improveIncumbent(pool,Solver::Clock::now());
    assert(v.best.x==saved.x);
    return v.better(v.best,before);
}

int main() {
    mt19937_64 rng(20261101);
    int randomHits=0,chainHits=0;
    for(int trial=0;trial<300;++trial){
        Solver v;v.n=3+rng()%38;v.obj.resize(v.n);
        v.capacity=v.budget=0;
        for(auto& item:v.obj){
            int m=2+rng()%7;
            for(int j=0;j<m;++j){
                Option o;o.id=97-j*7;o.s=20+rng()%100;o.t=20+rng()%100;
                o.cost=100+rng()%1000;o.d=o.cost;
                item.opt.push_back(o);
            }
            v.capacity+=item.opt[0].s;v.budget+=item.opt[0].t;
        }
        v.capacity+=rng()%20;v.budget+=rng()%20;
        randomHits+=check(v);
    }
    // 一类多对象配合结构：一个收益目标需要若干空间/时间提供者。
    // 改变提供者数目、资源量和代价，不能只记住某一份固定样例。
    for(int trial=0;trial<200;++trial){
        Solver v;
        int spaceCount=1+rng()%3,timeCount=1+rng()%3;
        v.n=1+spaceCount+timeCount;v.obj.resize(v.n);
        i128 space=0,time=0,expense=0;
        for(int i=0;i<v.n;++i){
            Option o;o.id=81;o.s=o.t=100;o.cost=1000;o.d=o.cost;
            v.obj[i].opt.push_back(o);
            if(i){
                i128 release=5+rng()%70,price=1+rng()%30;
                o.id=37;o.cost+=price;o.d=o.cost;expense+=price;
                if(i<=spaceCount){o.s-=release;space+=release;}
                else{o.t-=release;time+=release;}
                v.obj[i].opt.push_back(o);
            }
        }
        Option goal=v.obj[0].opt[0];goal.id=19;
        goal.s+=space;goal.t+=time;goal.cost-=expense+1+rng()%100;goal.d=goal.cost;
        v.obj[0].opt.push_back(goal);
        v.capacity=v.budget=100*v.n;
        assert(check(v));++chainHits;
    }
    cout<<"300 independent random neighborhoods: feasible and non-worsening; improved "<<randomHits<<'\n';
    cout<<"200 varying multi-object exchanges: improved "<<chainHits<<"/200\n";
}
