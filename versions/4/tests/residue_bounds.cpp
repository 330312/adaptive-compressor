// Property tests: generated exact resource equalities, no public input files.
#define HYBRID_LIBRARY
#include "../algorithms/baseline_hybrid.cpp"
#include <cassert>
int main(){
 mt19937 rng(204711);
 for(int tc=0;tc<1200;++tc){
  bool family=tc>=1000;int ratio=2+rng()%3,blocks=1+rng()%2;
  Solver v;v.n=family?(ratio+1)*blocks:2+rng()%6;v.obj.resize(v.n);
  vector<int> fallback(v.n),pick(v.n),ids(v.n);iota(ids.begin(),ids.end(),0);
  i128 scale=tc%4==0?1000000000LL:1,constant=family?1000:200;
  i128 modulus=v.n+2+rng()%100;
  for(int i:ids){int m=family?3:2+rng()%3;vector<int> names(m);iota(names.begin(),names.end(),0);shuffle(names.begin(),names.end(),rng);
   i128 base=20*modulus;
   for(int j=0;j<m;++j){Option o;o.id=names[j];
    o.s=family?(j==0?base:j==1?base+(i<blocks?-ratio*modulus:modulus):base+2*modulus+1):1+rng()%199;
    o.t=family?100*modulus-o.s:constant-o.s;
    o.cost=family?(j==0?1000:j==1?(i<blocks?400:1001+rng()%10):950):rng()%60;
    o.d=rng()%5;o.s*=scale;o.t*=scale;o.cost*=scale;v.obj[i].opt.push_back(o);
   }
   fallback[i]=family?0:rng()%m;
  }
  auto f=v.evaluate(fallback);v.capacity=f.s;v.budget=f.t;v.lowerSpace=f.s;v.lowerTime=f.t;
  vector<vector<bool>> needed(v.n);for(int i:ids)needed[i].resize(v.obj[i].opt.size());
  auto expected=f;
  function<void(int)> enumerate=[&](int p){if(p==v.n){auto a=v.evaluate(pick);if(v.feasible(a)){for(int i:ids)needed[i][pick[i]]=true;if(v.better(a,expected))expected=a;}return;}
   for(int j=0;j<(int)v.obj[p].opt.size();++j){pick[p]=j;enumerate(p+1);}};enumerate(0);
  vector<ll> optimal;for(int i:ids)optimal.push_back(v.obj[i].opt[expected.x[i]].id);
  Solver full=v;full.initial.resize(v.n);for(int i:ids)full.initial[i]=v.obj[i].opt[fallback[i]];
  auto original=v.obj;
  if(!v.residueBounds()){cerr<<"false infeasibility "<<tc;return 1;}
  for(int i:ids)for(int j=0;j<(int)original[i].opt.size();++j)if(needed[i][j]){
   bool kept=false;for(const auto&o:v.obj[i].opt)kept|=o.id==original[i].opt[j].id;
   if(!kept){cerr<<"unsafe residue cut "<<tc;return 1;}
  }
  if(family)for(int i:ids)for(const auto&o:v.obj[i].opt)if(o.id==original[i].opt[2].id){cerr<<"failed outlier exclusion "<<tc;return 1;}
  full.prepare();if(!full.solve()){cerr<<"full solver failed "<<tc;return 1;}
  for(int i:ids)if(full.obj[i].opt[full.best.x[i]].id!=optimal[i]){cerr<<"optimum mismatch "<<tc;return 1;}
 }
 cerr<<"1200 residue safety/full-solver comparisons passed (200 varied congruence families)\n";
}
