// Independent interval and grouped-problem property tests; no public input files.
#define HYBRID_LIBRARY
#include "../algorithms/baseline_hybrid.cpp"
#include <cassert>
int main(){
 long long intervalTests=0;
 for(ll g=2;g<32;++g)for(int a=-40;a<=40;++a)for(int w=0;w<=30;++w){
  bool brute=false;for(int x=a;x<=a+w;++x)brute|=x%g==0;
  assert(Solver::containsResourceMultiple(a,a+w,g)==brute);++intervalTests;
 }
 for(int sign:{-1,1})for(int w=0;w<32;++w)for(ll g:{7,17,101}){
  i128 a=sign*(i128(1)<<100)+w;bool brute=false;
  for(int j=0;j<=w;++j)brute|=(a+j)%g==0;
  assert(Solver::containsResourceMultiple(a,a+w,g)==brute);
 }
 mt19937 rng(871013);long long feasible=0;int familyCuts=0;
 for(int tc=0;tc<1200;++tc){
  bool family=tc>=1000;int ratio=2+rng()%3,blocks=1+rng()%2;
  Solver v;v.n=family?(ratio+1)*blocks:2+rng()%6;v.obj.resize(v.n);
  i128 scale=tc%5==0?1000000000LL:1,width=1+rng()%5;
  i128 g=v.n*(width+1)+11+rng()%50,K=family?100*g:200;
  vector<int> fallback(v.n),pick(v.n),ids(v.n);iota(ids.begin(),ids.end(),0);
  for(int i:ids){int m=family?3:2+rng()%3;vector<int> names(m);iota(names.begin(),names.end(),0);shuffle(names.begin(),names.end(),rng);
   for(int j=0;j<m;++j){Option o;o.id=names[j];
    o.s=family?(j==0?20*g:j==1?20*g+(i<blocks?-ratio*g:g):22*g+width+1):1+rng()%199;
    o.t=K-o.s;o.cost=family?(j==0?1000:j==1?(i<blocks?400:1001+rng()%10):950):rng()%60;o.d=rng()%5;
    o.s*=scale;o.t*=scale;o.cost*=scale;v.obj[i].opt.push_back(o);
   }fallback[i]=family?0:rng()%m;
  }
  auto f=v.evaluate(fallback);i128 ds=family?width:rng()%16,dt=family?0:rng()%16;
  v.capacity=f.s+ds*scale;v.budget=f.t+dt*scale;
  v.lowerSpace=v.n*K*scale-v.budget;v.lowerTime=v.n*K*scale-v.capacity;
  vector<vector<bool>> needed(v.n);for(int i:ids)needed[i].resize(v.obj[i].opt.size());auto expected=f;
  function<void(int)> brute=[&](int p){if(p==v.n){auto a=v.evaluate(pick);if(v.feasible(a)){++feasible;for(int i:ids)needed[i][pick[i]]=true;if(v.better(a,expected))expected=a;}return;}
   for(int j=0;j<(int)v.obj[p].opt.size();++j){pick[p]=j;brute(p+1);}};brute(0);
  vector<ll> optimum;for(int i:ids)optimum.push_back(v.obj[i].opt[expected.x[i]].id);
  Solver full=v;full.initial.resize(v.n);for(int i:ids)full.initial[i]=v.obj[i].opt[fallback[i]];
  auto original=v.obj;assert(v.residueBounds());
  for(int i:ids)for(int j=0;j<(int)original[i].opt.size();++j)if(needed[i][j]){bool kept=false;for(const auto&o:v.obj[i].opt)kept|=o.id==original[i].opt[j].id;assert(kept);}
  if(family){for(int i:ids)for(const auto&o:v.obj[i].opt)assert(o.id!=original[i].opt[2].id);familyCuts+=v.residueRemoved;}
  full.prepare();assert(full.solve());for(int i:ids)assert(full.obj[i].opt[full.best.x[i]].id==optimum[i]);
 }
 cerr<<intervalTests<<" signed interval checks; large-i128 boundary checks passed\n";
 cerr<<"1200 narrow grouped problems match exhaustive complete-tie optima; feasible combinations preserved="<<feasible<<'\n';
 cerr<<"200 varied positive-width families; candidates excluded="<<familyCuts<<'\n';
}
