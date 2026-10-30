// C++17, format v1.1. Feasible baseline + coordinate descent, not an exact solver.
// Default: deterministic 3 sweeps. --search: bounded multi-start heuristic.
#include <algorithm>
#include <array>
#include <iostream>
#include <numeric>
#include <random>
#include <string>
#include <tuple>
#include <vector>
using i64=long long;
using i128=__int128_t;
struct Option { int id; i64 s,t,d; i128 j; };
struct Obj { int id, fallback; std::vector<Option> p; };
using Key=std::tuple<i128,i64,i64,i64,int>;
Key key(const Option& p) { return {p.j,p.s,p.t,p.d,p.id}; }
struct Solution { std::vector<int> pick; i64 s=0,t=0,d=0; i128 j=0; };
void apply(Solution& x,const std::vector<Obj>& a,int i,int v) {
    auto& old=a[i].p[x.pick[i]]; auto& p=a[i].p[v];
    x.s+=p.s-old.s; x.t+=p.t-old.t; x.d+=p.d-old.d; x.j+=p.j-old.j;
    x.pick[i]=v;
}
bool better(const Solution& x,const Solution& y,const std::vector<Obj>& a) {
    auto kx=std::tie(x.j,x.s,x.t,x.d),ky=std::tie(y.j,y.s,y.t,y.d);
    if(kx!=ky) return kx<ky;
    for(std::size_t i=0;i<a.size();++i) {
        int xi=a[i].p[x.pick[i]].id,yi=a[i].p[y.pick[i]].id;
        if(xi!=yi) return xi<yi;
    }
    return false;
}
void descend(Solution& x,const std::vector<Obj>& a,const std::vector<int>& order,
             i64 cap,i64 budget,int sweeps) {
    for(int pass=0;pass<sweeps;++pass) {
        bool changed=false;
        for(int i:order) {
            int old=x.pick[i],v=old;
            for(int z=0;z<(int)a[i].p.size();++z) {
                auto& p=a[i].p[z]; auto& q=a[i].p[old];
                if(x.s-q.s+p.s<=cap && x.t-q.t+p.t<=budget && key(p)<key(a[i].p[v])) v=z;
            }
            if(v!=old) { apply(x,a,i,v); changed=true; }
        }
        if(!changed) break;
    }
}
int main(int argc,char** argv) {
    bool search=argc>1 && std::string(argv[1])=="--search";
    std::ios::sync_with_stdio(false); std::cin.tie(nullptr);
    int q; if(!(std::cin>>q)) return 1;
    for(int ci=1;ci<=q;++ci) {
        int n; i64 cap,budget,wr,wc,ws;
        std::cin>>n>>cap>>budget>>wr>>wc>>ws;
        std::vector<Obj> a(n);
        Solution safe; safe.pick.resize(n);
        for(int i=0;i<n;++i) {
            int dt,prio,m,fallback; i64 original,freq,limit;
            std::cin>>a[i].id>>dt>>original>>freq>>prio>>limit>>m>>fallback;
            int safeIndex=-1;
            for(int z=0;z<m;++z) {
                int oid,k; std::cin>>oid>>k;
                i64 size=original,t=0,d=0;
                for(int st=0;st<k;++st) {
                    int alg; i64 in,out,ct,de;
                    std::cin>>alg>>in>>out>>ct>>de;
                    size=out; t+=ct; d+=de;
                }
                if(d>limit) continue;
                Option p{oid,size,t,d,(i128)wr*prio*freq*d+(i128)wc*t+(i128)ws*size};
                if(oid==fallback) safeIndex=(int)a[i].p.size();
                a[i].p.push_back(p);
            }
            if(safeIndex<0) { std::cerr<<"invalid fallback\n"; return 2; }
            safe.pick[i]=safeIndex;
            auto& p=a[i].p[safeIndex];
            safe.s+=p.s; safe.t+=p.t; safe.d+=p.d; safe.j+=p.j;
        }
        if(!std::cin || safe.s>cap || safe.t>budget) return 2;
        std::vector<int> order(n); std::iota(order.begin(),order.end(),0);
        Solution best=safe;
        descend(best,a,order,cap,budget,3);
        if(search) {
            // Seven additional feasible starts: only feasible, improving moves commit.
            std::mt19937 rng(20261017);
            for(int run=0;run<7;++run) {
                if(run==0) std::reverse(order.begin(),order.end());
                else std::shuffle(order.begin(),order.end(),rng);
                Solution x=safe;
                descend(x,a,order,cap,budget,4);
                if(better(x,best,a)) best=std::move(x);
            }
            // Pair exchanges help cross single-object local barriers on small instances.
            if(n<=200) {
                for(int pass=0;pass<2;++pass) {
                    bool changed=false;
                    for(int i=0;i<n;++i) for(int j=i+1;j<n;++j) {
                        int oi=best.pick[i],oj=best.pick[j],vi=oi,vj=oj;
                        auto& oldi=a[i].p[oi]; auto& oldj=a[j].p[oj];
                        auto bestKey=std::make_tuple(oldi.j+oldj.j,oldi.s+oldj.s,
                            oldi.t+oldj.t,oldi.d+oldj.d,oldi.id,oldj.id);
                        for(int u=0;u<(int)a[i].p.size();++u) for(int v=0;v<(int)a[j].p.size();++v) {
                            auto& x=a[i].p[u]; auto& y=a[j].p[v];
                            if(best.s-oldi.s-oldj.s+x.s+y.s>cap || best.t-oldi.t-oldj.t+x.t+y.t>budget) continue;
                            auto k=std::make_tuple(x.j+y.j,x.s+y.s,x.t+y.t,x.d+y.d,x.id,y.id);
                            if(k<bestKey) { bestKey=k;vi=u;vj=v; }
                        }
                        if(vi!=oi || vj!=oj) { apply(best,a,i,vi);apply(best,a,j,vj);changed=true; }
                    }
                    if(!changed) break;
                }
            }
        }
        std::cout<<"Case #"<<ci<<":\n";
        for(int i=0;i<n;++i) std::cout<<a[i].id<<' '<<a[i].p[best.pick[i]].id<<'\n';
    }
}
