// 独立生成的成本补偿结构：快速修好不等于最低总代价，不读取任何测试集。
#define HYBRID_LIBRARY
#include "../10.cpp"
#include <cassert>

int main(){
    mt19937 rng(20261121);
    for(int trial=0;trial<200;++trial){
        Solver v;v.n=12;v.obj.resize(v.n);
        vector<int> positions(v.n);iota(positions.begin(),positions.end(),0);
        shuffle(positions.begin(),positions.end(),rng);
        int target=positions[0],expensive=positions[1],cheap1=positions[2],cheap2=positions[3];
        int release=5+rng()%46,profit=50+rng()%151;
        int loss1=1+rng()%(profit/10),loss2=1+rng()%(profit/10);
        v.capacity=v.n*release*2;v.budget=0;
        for(auto& item:v.obj){Option o;o.id=83;o.s=release*2;o.cost=o.d=20;item.opt.push_back(o);}
        v.obj[target].opt[0].cost=v.obj[target].opt[0].d=100+profit;
        auto goal=v.obj[target].opt[0];goal.id=17;goal.s+=release*2;goal.cost=goal.d=100;
        v.obj[target].opt.push_back(goal);
        auto add=[&](int i,int space,int price){
            auto o=v.obj[i].opt[0];o.id=29;o.s-=space;o.cost+=price;o.d=o.cost;v.obj[i].opt.push_back(o);
        };
        add(expensive,release*2,profit-1);add(cheap1,release,loss1);add(cheap2,release,loss2);
        assert(v.prepare());v.best=v.evaluate(vector<int>(v.n));v.found=true;
        auto before=v.best;
        auto proposal=v.best;v.replace(proposal,target,1);
        assert(!v.feasible(proposal));
        v.repair(proposal);
        assert(v.feasible(proposal) && before.cost-proposal.cost==profit-loss1-loss2);
        assert(v.best.x==before.x); // 修复不直接覆盖最好答案，完整比较由调用者完成。
        vector<int> ids={target,expensive,cheap1,cheap2};
        auto pool=v.buildPools(v.best,3,&ids);
        auto group=v.selectGroup(v.best,pool,ids,3,0);
        assert(group.size()==3 && find(group.begin(),group.end(),target)!=group.end());
        assert(find(group.begin(),group.end(),cheap1)!=group.end());
        assert(find(group.begin(),group.end(),cheap2)!=group.end());
        assert(find(group.begin(),group.end(),expensive)==group.end());
        auto cur=v.best;
        assert(v.beam(cur,group,Solver::Clock::now()+chrono::seconds(1),32));
        assert(v.feasible(cur) && before.cost-cur.cost==profit-loss1-loss2);
        v.save(cur);
        assert(v.best.cost==cur.cost && !v.better(before,v.best));
    }
    cout<<"200 varying cost repairs and profit groups match exact net gain\n";
}
