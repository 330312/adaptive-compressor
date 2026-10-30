// Independent synthetic inputs only; never reads public examples or test files.
#include "../../../contestant_v1_2_r1/src/strategy.cpp"
#include <cassert>
int main(){
 mt19937 rng(710031);
 for(int tc=0;tc<401;++tc){
  int n=tc==400?10000:2+rng()%6;
  vector<DataObject> objects(n);Solver reference;reference.n=n;reference.obj.resize(n);
  ObjectiveWeights w{2,3,5};i128 fs=0,ft=0,fc=0;
  for(int i=0;i<n;++i){
   auto&o=objects[i];o.objectId=100000-i;o.dataType=DataType::GENERIC_DATA;o.originalBytes=1000;o.accessFrequency=1+rng()%5;o.priority=1+rng()%5;o.maxRestoreLatencyNs=1000;
   int m=tc==400?10:2+rng()%3;
   for(int j=0;j<m;++j){CompressionOption a;a.optionId=100-j;
    if(j)a.stages.push_back({AlgorithmType::ALGORITHM_A,1000,200+(int)(rng()%1001),(int)(rng()%301),(int)(rng()%51)});
    if(tc==400 && j)a.stages[0].outputBytes=1000-2*a.stages[0].compressTimeNs;
    o.options.push_back(a);Option b;b.id=a.optionId;b.s=j?a.stages[0].outputBytes:1000;b.t=j?a.stages[0].compressTimeNs:0;b.d=j?a.stages[0].decompressTimeNs:0;
    b.cost=(i128)w.restore*o.accessFrequency*o.priority*b.d+w.compress*b.t+w.storage*b.s;reference.obj[i].opt.push_back(b);
   }
   int f=rng()%m;o.fallbackOptionId=o.options[f].optionId;auto&b=reference.obj[i].opt[f];fs+=b.s;ft+=b.t;fc+=b.cost;
  }
  reference.capacity=fs;reference.budget=ft;
  auto begin=chrono::steady_clock::now();auto result=OptimizeCompressionStrategy(objects,(ll)fs,(ll)ft,w);
  double ms=chrono::duration<double,milli>(chrono::steady_clock::now()-begin).count();
  if(result.decisions.size()!=objects.size())return 1;
  vector<int> x(n);
  for(int i=0;i<n;++i){if(result.decisions[i].objectId!=objects[i].objectId)return 1;
   int j=0;while(j<(int)reference.obj[i].opt.size()&&reference.obj[i].opt[j].id!=result.decisions[i].selectedOptionId)++j;
   if(j==(int)reference.obj[i].opt.size())return 1;
   x[i]=j;
  }
  auto actual=reference.evaluate(x);
  if(!reference.feasible(actual)||actual.cost>fc||actual.s!=result.totalStoredBytes||actual.t!=result.totalCompressTimeNs)return 1;
  if(tc<400){auto expected=actual;vector<int> pick(n);
   function<void(int)> brute=[&](int p){if(p==n){auto a=reference.evaluate(pick);if(reference.feasible(a)&&reference.better(a,expected))expected=a;return;}
    for(int j=0;j<(int)reference.obj[p].opt.size();++j){pick[p]=j;brute(p+1);}};brute(0);
   if(actual.x!=expected.x){cerr<<"interface mismatch "<<tc;return 1;}
  }else{cerr<<"N=10000 interface: "<<ms<<"ms, fallback="<<(long long)fc<<", result="<<(long long)actual.cost<<'\n';if(ms>2000)return 1;}
 }
 cerr<<"400 exhaustive fallback interface comparisons passed\n";
}
