/*
乱糊了一个
大概是先直接把所有方案视作只有一个步骤，给予每个方案压缩带宽和压缩比，每个方案这两项单减
不考虑解压缩时间的限制（保证解压缩时间大于等于任意方案）
保证有解（具体来说就是随了个方案作为限制基准）
然后在此基础上所有东西都直接随的
没测试，估计会出锅
*/

#include<bits/stdc++.h>

using namespace std;

typedef long long ll;

mt19937 mt(time(0));

inline ll myrand(ll l,ll r)
{
    return mt()%(r-l+1)+l;
}

namespace gen
{
    const ll N=5; // Total Project
    const ll Wrmax=100, Wcmax=1000000, Wsmax=100;
    const ll OBmax=100000, AFmax=10000, PRmax=1; // OriginalBytes, AccessFrequency, Priority
    const ll Option=3;
    const ll CSPDmax=200, DSPDmax=200; // Compress Speed, Decompress Speed

    int T;

    struct opt
    {
        ll c, d, p;// Compress Speed, Decompress Speed, Compress percentage point
        opt() {c=myrand(1,CSPDmax), d=myrand(1,DSPDmax), p=myrand(20,99);}
    };

    struct pro
    {
        vector<ll> t;
        ll OB, AF, PR;
        pro()
        {
            OB=myrand(1,OBmax), AF=myrand(1,AFmax), PR=myrand(1,PRmax);
            t.push_back(-1);
            for(int i=0;i<Option;i++) if(myrand(1,100)<=T) t.push_back(i);
        }
    };

    void work()
    {
        vector<opt> G;
        for(int i=1;i<=Option;i++) G.push_back(opt());

        for(int i=0;i<Option;i++)
        for(int j=i+1;j<Option;j++)
        {
            if(G[i].c<G[j].c) swap(G[i].c,G[j].c);
            if(G[i].p<G[j].p) swap(G[i].p,G[j].p);
        }

        // for(ll i=0;i<G.size();i++) cout<<G[i].c<<' '<<G[i].d<<' '<<G[i].p<<endl;

        T=myrand(20,100); // Chance that one option is available

        vector<pro> H;
        for(int i=0;i<N;i++) H.push_back(pro());

        ll totB=0, totC=0;

        for(int i=0;i<N;i++)
        {
            int k=myrand(0,H[i].t.size()-1);
            if(k==0) totB+=H[i].OB;
            else totB+=(H[i].OB*G[H[i].t[k]].p+99)/100, totC+=((H[i].OB-1)/G[H[i].t[k]].c+1);
        }

        cout<<1<<endl;
        cout<<N<<' '<<totB<<' '<<totC<<' '<<myrand(1,Wrmax)<<' '<<myrand(1,Wcmax)<<' '<<myrand(1,Wsmax)<<endl;
        for(int i=0;i<N;i++)
        {
            cout<<i+1<<' '<<1<<' '<<H[i].OB<<' '<<H[i].AF<<' '<<H[i].PR<<' '<<OBmax<<' '<<H[i].t.size()<<endl;
            cout<<"0 0"<<endl;
            for(int j=1;j<H[i].t.size();j++)
            {
                cout<<H[i].t[j]+1<<" 1"<<endl;
                cout<<"1 "<<H[i].OB<<' '<<(H[i].OB*G[H[i].t[j]].p+99)/100<<' '<<((H[i].OB-1)/G[H[i].t[j]].c+1)<<' '<<((H[i].OB-1)/G[H[i].t[j]].d+1)<<endl;
            }
        }

        return ;
    }
}

int main()
{
    ios::sync_with_stdio(0),cin.tie(0),cout.tie(0);
    gen::work();
    return 0;
}