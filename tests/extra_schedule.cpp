// Independently generated scheduler states, no public inputs.
#define HYBRID_LIBRARY
#include "../algorithms/baseline_hybrid.cpp"
#include <cassert>
int main(){
 mt19937 rng(910091);
 for(int trial=0;trial<12;++trial){
  Solver v;v.n=96;v.obj.resize(v.n);vector<int> ids(v.n);iota(ids.begin(),ids.end(),0);
  for(int i:ids){for(int j=0;j<3;++j){Option o;o.id=10-j;o.s=10+rng()%100;o.t=10+rng()%100;o.d=rng()%20;o.cost=100+rng()%1000;v.obj[i].opt.push_back(o);}}
  v.best=v.evaluate(vector<int>(v.n));v.capacity=v.best.s;v.budget=v.best.t;v.found=true;v.prepare();
  auto old=v.best;auto begin=Solver::Clock::now();v.deadline=begin+chrono::milliseconds(500);auto originalDeadline=v.deadline;
  v.extendPolish(ids,begin+chrono::milliseconds(130));assert(v.deadline==originalDeadline);
  auto actual=v.evaluate(v.best.x);assert(v.feasible(actual));assert(!v.better(old,actual));
  assert(actual.s==v.best.s&&actual.t==v.best.t&&actual.cost==v.best.cost&&actual.d==v.best.d);
  assert(v.extraRounds>0);
  auto elapsed=chrono::duration<double,milli>(Solver::Clock::now()-begin).count();assert(elapsed<500);
  auto saved=v.best;int rounds=v.extraRounds;
  v.extendPolish(ids,Solver::Clock::now()-chrono::seconds(1));assert(v.best.x==saved.x&&v.extraRounds==rounds);
  v.useExtraSearch=false;v.deadline=Solver::Clock::now()+chrono::seconds(1);v.extendPolish(ids,v.deadline);assert(v.best.x==saved.x&&v.extraRounds==rounds);
 }
 Solver v;v.n=10;v.obj.resize(10);vector<int> ids(10);iota(ids.begin(),ids.end(),0);
 for(auto& item:v.obj){Option a,b;a.id=2;a.s=a.t=a.cost=a.d=1;b=a;b.id=1;item.opt={a,b};}
 v.best=v.evaluate(vector<int>(10));v.capacity=v.budget=10;v.found=true;v.prepare();
 assert(!v.improveBoundedCore(ids,Solver::Clock::now()+chrono::seconds(2),5));assert(v.completedBoundedCores.empty());
 assert(v.improveBoundedCore(ids,Solver::Clock::now()+chrono::seconds(2),10000));
 auto saved=v.best;v.smallComplete=true;auto rounds=v.extraRounds;v.extendPolish(ids,Solver::Clock::now()+chrono::seconds(1));assert(v.best.x==saved.x&&v.extraRounds==rounds);
 cerr<<"12 generated scheduling problems: feasible/non-worsening and bounded time; expired/disabled/proven-optimal calls unchanged\n";
 cerr<<"Raised node budgets preserve interrupted-search cache safety\n";
}
