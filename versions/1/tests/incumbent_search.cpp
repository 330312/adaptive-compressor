#define HYBRID_LIBRARY
#include "../algorithms/baseline_hybrid.cpp"
#include <cassert>
int main(){
 mt19937 rng(117031);
 for(int tc=0;tc<2000;++tc){
  Solver v;v.n=2+rng()%6;v.obj.resize(v.n);v.found=true;
  vector<int> ids(v.n),x(v.n);iota(ids.begin(),ids.end(),0);
  i128 scale=tc%3==0?1000000000000LL:1;
  for(int i:ids){int m=2+rng()%3;vector<int> names(m);iota(names.begin(),names.end(),1);shuffle(names.begin(),names.end(),rng);
   for(int j=0;j<m;++j){Option o;o.id=names[j];o.s=(1+rng()%30)*scale;o.t=rng()%30*scale;o.cost=rng()%40*scale;o.d=rng()%5*scale;v.obj[i].opt.push_back(o);}x[i]=rng()%m;
  }
  v.best=v.evaluate(x);v.capacity=v.best.s+rng()%6*scale;v.budget=v.best.t+rng()%6*scale;
  v.spaceScale=max((i128)1,v.capacity);v.timeScale=max((i128)1,v.budget);v.costScale=max((i128)1,v.best.cost);
  v.guideS=(rng()%30)/10.L;v.guideT=(rng()%30)/10.L;
  for(int j=0;j<4;++j)v.priceGuides.emplace_back(j,(rng()%40)/10.L,(rng()%40)/10.L);
  auto optimum=v.best;auto upper=v.best.cost;
  vector<vector<ll>> needed(v.n);vector<int> pick(v.n);
  function<void(int)> brute=[&](int p){if(p==v.n){auto a=v.evaluate(pick);if(v.feasible(a)&&a.cost<=upper){for(int i:ids)needed[i].push_back(v.obj[i].opt[pick[i]].id);if(v.better(a,optimum))optimum=a;}return;}
   for(int j=0;j<(int)v.obj[p].opt.size();++j){pick[p]=j;brute(p+1);}};brute(0);
  vector<ll> expected;for(int i:ids)expected.push_back(v.obj[i].opt[optimum.x[i]].id);
  v.pruneByPrice(Solver::Clock::now()+chrono::seconds(5));
  for(int i:ids)for(ll id:needed[i]){bool kept=false;for(auto&o:v.obj[i].opt)kept|=o.id==id;if(!kept){cerr<<"unsafe cut "<<tc;return 1;}}
  v.improveBoundedCore(ids,Solver::Clock::now()+chrono::seconds(5));
  for(int i:ids)if(v.obj[i].opt[v.best.x[i]].id!=expected[i]){cerr<<"core mismatch "<<tc;return 1;}
  // Improved upper bound can safely trigger another round of candidate removal.
  v.pruneByPrice(Solver::Clock::now()+chrono::seconds(5));
  for(int i:ids)if(v.obj[i].opt[v.best.x[i]].id!=expected[i])return 1;
 }
 cerr<<"2000 exhaustive safety/core comparisons passed\n";
}
