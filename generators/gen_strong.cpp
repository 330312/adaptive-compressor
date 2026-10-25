// C++17, GCC/Clang (__int128). See gen_strong说明.md.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace fs = std::filesystem;
using ll = long long;
using i128 = __int128_t;
using ull = unsigned long long;

std::string decimal(i128 x) {
    if (x == 0) return "0";
    std::string s;
    while (x) { s += char('0' + x % 10); x /= 10; }
    std::reverse(s.begin(), s.end()); return s;
}
struct RNG {
    std::mt19937_64 engine;
    explicit RNG(ull seed): engine(seed) {}
    // Rejection sampling, independent of std::uniform_int_distribution implementation.
    ull below(ull bound) {
        const ull threshold = (0ULL - bound) % bound;
        ull x; do { x = engine(); } while (x < threshold);
        return x % bound;
    }
    ll get(ll lo, ll hi) { return lo + ll(below(ull(hi - lo + 1))); }
    template<class T> void shuffle(std::vector<T>& v) {
        for (std::size_t i = v.size(); i > 1; --i) std::swap(v[i-1], v[std::size_t(below(i))]);
    }
};
struct Config {
    char group = 'E';
    std::string mode = "auto", out, witness, suite;
    int n = 0, options = 0, cases = 1, slack = -1, scale = 0, jitter = -1;
    ull seed = 20261025;
};
struct Stage { int alg; ll input, output, t, d; };
struct Option { int id; ll s, t, d; std::vector<Stage> stages; };
struct Stats {
    ll original = 0, size = 0, time = 0, restore = 0, maxTime = 0;
    ll capacity = 0, budget = 0, rejected = 0, stages = 0, options = 0;
    i128 cost = 0;
    int randomPassed = 0, middlePassed = 0;
};
struct Scratch {
    fs::path path;
    ~Scratch() { std::error_code ec; fs::remove(path, ec); }
};
const std::array<int,6> limits = {20,200,1000,10000,100000,100000};
int indexOf(char c) {
    if (c < 'A' || c > 'F') throw std::runtime_error("group must be A..F");
    return c - 'A';
}
Config resolve(Config c) {
    const int group = indexOf(c.group);
    if (!c.n) c.n = limits[std::size_t(group)];
    if (!c.options) c.options = group <= 2 ? 4 : 10;
    if (!c.scale) c.scale = c.group == 'F' ? 1000 : 1;
    if (c.mode == "auto") {
        const std::array<std::string,6> modes={"independent","capacity","coupled","stages","coupled","boundary"};
        c.mode=modes[std::size_t(group)];
    }
    const std::vector<std::string> modes={"independent","capacity","coupled","balanced","stages","ties","boundary","extreme","extreme-hard"};
    if (std::find(modes.begin(),modes.end(),c.mode)==modes.end()) throw std::runtime_error("unknown mode");
    if (c.n<1 || c.n>limits[std::size_t(group)]) throw std::runtime_error("N exceeds group limit");
    if (c.options<1 || c.options>10 || (group<=2 && c.options>4)) throw std::runtime_error("options: 1..4 for A/B/C, 1..10 for D/E/F");
    if ((c.mode=="extreme" || c.mode=="extreme-hard") && c.options<4) throw std::runtime_error("extreme needs at least 4 options: raw, slow, fast, middle");
    if(c.jitter!=-1 && c.mode!="extreme-hard") throw std::runtime_error("--jitter-ppm requires extreme-hard");
    if(c.jitter==-1)c.jitter=100;
    if(c.jitter<0 || c.jitter>100000)throw std::runtime_error("jitter-ppm: 0..100000");
    if (c.cases<1 || c.cases>100) throw std::runtime_error("cases must be 1..100");
    if (c.slack == -1) c.slack = (c.mode=="balanced" || c.mode=="boundary" || c.mode=="ties" || c.mode=="extreme" || c.mode=="extreme-hard") ? 0 : 100;
    if (c.slack<0 || c.slack>1000000 || c.scale<1 || c.scale>1000) throw std::runtime_error("slack-ppm: 0..1000000; scale: 1..1000");
    return c;
}
void parent(const fs::path& p) { if (p.has_parent_path()) fs::create_directories(p.parent_path()); }
std::ofstream openOutput(const fs::path& p) {
    parent(p); std::ofstream f(p, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open output: " + p.u8string());
    f.exceptions(std::ios::badbit | std::ios::failbit); return f;
}
ll slack(ll value,int ppm) { return ll(i128(value)*ppm/1000000); }

Stats makeCase(const Config& c, RNG& rng, std::ostream& input, std::ostream* witness, int caseNo) {
    fs::path scratchDir=c.out.empty()?fs::current_path():fs::absolute(fs::u8path(c.out)).parent_path();
    fs::create_directories(scratchDir);
    fs::path bodyPath;
    for (int attempt=0;;++attempt) {
        bodyPath=scratchDir/(".gen-"+std::to_string(c.seed)+"-"+std::to_string(caseNo)+"-"+std::to_string(attempt)+".tmp");
        if (!fs::exists(bodyPath)) break;
    }
    Scratch scratch{bodyPath}; auto body=openOutput(bodyPath);
    const bool exact=c.mode=="balanced" || c.mode=="ties" || c.mode=="boundary";
    const bool boundary=c.mode=="boundary";
    const bool hard=c.mode=="extreme-hard";
    const bool extreme=c.mode=="extreme" || hard;
    // Diagnostics use an isolated RNG, so sampling never changes the generated input.
    constexpr int samples=128;
    RNG probe(c.seed ^ (0x9e3779b97f4a7c15ULL+ull(caseNo)));
    std::array<i128,samples> randomSize{},randomTime{},middleSize{},middleTime{};
    const ll wr=c.mode=="ties"?0:(boundary?1000000:1);
    const ll wc=c.mode=="ties"?0:1000, ws=c.mode=="ties"?0:10000;
    const ll latency=1000000;
    Stats stats;
    if (witness) *witness << "Case #" << caseNo << ":\n";
    for (int i=0;i<c.n;++i) {
        const ll original=rng.get(2000000000LL,2999999999LL)*c.scale;
        const ll freq=rng.get(1,boundary?1000000000:1000000);
        const ll priority=rng.get(1,boundary?1000000:10);
        const ll id=1000003+ll(ull(i)^(c.seed&0xffffffffULL))*17;
        const int chosen=extreme?int(rng.get(3,c.options-1)):(c.options==1?0:int(rng.get(1,c.options-1)));
        std::vector<Option> opts; opts.reserve(std::size_t(c.options));
        opts.push_back({7,original,0,0,{}});
        std::vector<int> algorithms={0,1,2,3,4,5,6,7,8};
        if(c.group<='C') algorithms.resize(3);
        rng.shuffle(algorithms);
        const int pairs[9][2]={{1,0},{2,0},{3,0},{1,2},{1,3},{2,1},{2,3},{3,1},{3,2}};
        for(int j=1;j<c.options;++j) {
            ll a=rng.get(100000000,1799999999LL)*c.scale;
            // Distinct resource points even when random draws collide.
            while(std::any_of(opts.begin(),opts.end(),[&](const Option& o){return o.s==original-a;})) ++a;
            ll s=original-a, t=a;
            if(!exact) {
                s=std::clamp(s+rng.get(-a/8,a/8),1LL,original-1);
                t=ll(i128(a)*rng.get(800,1200)/1000);
            }
            ll d=rng.get(1,latency);
            // Latency boundary cases are valid measured options, but not selectable.
            if(j!=chosen && rng.get(0,7)==0) d=latency+1;
            if(boundary) d=(j==chosen || rng.get(0,1)==0)?latency:latency+1;
            int kind=algorithms[std::size_t(j-1)];
            if(c.mode=="stages" && c.options>=5) {
                // Give most two-stage choices useful extra space savings, with extra time.
                if(pairs[kind][1]) { s=std::max(1LL,s-rng.get(100000000,300000000)*c.scale); t+=rng.get(100000000,300000000)*c.scale; }
            }
            if(extreme) {
                // Ratios refer to final/original bytes; the slow extreme saves 99%+.
                if(j==1) { s=ll(i128(original)*rng.get(1,10)/10000); t=original*rng.get(20,100); }
                else if(j==2) { s=ll(i128(original)*rng.get(9900,9999)/10000); t=std::max(2LL,original/rng.get(10000,100000)); }
                else {
                    s=ll(i128(original)*rng.get(1500,8500)/10000);
                    t=ll(i128(original-s)*rng.get(900,1100)/1000);
                }
                // Both extremes and all middle choices remain available under latency.
                d=rng.get(1,latency);
            }
            if(hard) {
                if(j==2)s=original-t;
                if(j>=3) {
                    const ll saved=original-s;
                    const ll noise=ll(i128(saved)*c.jitter/1000000);
                    t=saved+rng.get(-noise,noise);
                }
            }
            // Equal S/T/D options exercise optionId tie-breaking when this mode is used.
            if(c.mode=="ties" && j==2 && c.options>=3) { s=opts[1].s;t=opts[1].t;d=opts[1].d; }
            // Never invalidate the planted choice, including a copied tie option.
            if(j==chosen) d=std::min(d,latency);
            Option o{7+j*19,s,t,d,{}};
            if(!pairs[kind][1]) o.stages.push_back({pairs[kind][0],original,s,t,d});
            else {
                const ll middle=rng.get(s+1,original-1), t1=rng.get(1,t-1), d1=rng.get(0,d);
                o.stages.push_back({pairs[kind][0],original,middle,t1,d1});
                o.stages.push_back({pairs[kind][1],middle,s,t-t1,d-d1});
            }
            opts.push_back(std::move(o));
        }
        if(hard) {
            // Hide resource roles behind a different random ID permutation per object.
            std::vector<int> ids;
            for(const auto& o:opts)ids.push_back(o.id);
            rng.shuffle(ids);
            for(std::size_t j=0;j<opts.size();++j)opts[j].id=ids[j];
        }
        if(extreme) for(int k=0;k<samples;++k) {
            const auto& u=opts[std::size_t(probe.get(0,c.options-1))];
            const auto& m=opts[std::size_t(probe.get(3,c.options-1))];
            randomSize[std::size_t(k)]+=u.s;randomTime[std::size_t(k)]+=u.t;
            middleSize[std::size_t(k)]+=m.s;middleTime[std::size_t(k)]+=m.t;
        }
        const auto& w=opts[std::size_t(chosen)];
        stats.original+=original;stats.size+=w.s;stats.time+=w.t;stats.restore+=w.d;
        stats.cost+=i128(wr)*priority*freq*w.d+i128(wc)*w.t+i128(ws)*w.s;
        ll maxTime=0;
        for(const auto& o:opts) {
            stats.options++;stats.stages+=ll(o.stages.size());
            if(o.d>latency)stats.rejected++;else maxTime=std::max(maxTime,o.t);
        }
        // Only loose-time modes need this sum. Extreme-wide all-slow totals can
        // exceed int64 even though the planted input budgets remain within it.
        if(c.mode=="capacity" || c.mode=="independent") stats.maxTime+=maxTime;
        if(witness) *witness << id << ' ' << w.id << '\n';
        body << id << ' ' << rng.get(0,5) << ' ' << original << ' ' << freq << ' ' << priority << ' ' << latency << ' ' << c.options << '\n';
        rng.shuffle(opts);
        for(const auto& o:opts) {
            body << o.id << ' ' << o.stages.size() << '\n';
            for(const auto& stage:o.stages) body << stage.alg << ' ' << stage.input << ' ' << stage.output << ' ' << stage.t << ' ' << stage.d << '\n';
        }
    }
    body.close();
    stats.capacity=stats.size+slack(stats.size,c.slack);
    stats.budget=stats.time+slack(stats.time,c.slack);
    if(c.mode=="capacity") stats.budget=stats.maxTime; // Time cannot bind.
    if(c.mode=="independent") { stats.capacity=stats.original;stats.budget=stats.maxTime; }
    if(extreme) for(int k=0;k<samples;++k) {
        if(randomSize[std::size_t(k)]<=stats.capacity && randomTime[std::size_t(k)]<=stats.budget) ++stats.randomPassed;
        if(middleSize[std::size_t(k)]<=stats.capacity && middleTime[std::size_t(k)]<=stats.budget) ++stats.middlePassed;
    }
    input << c.n << ' ' << stats.capacity << ' ' << stats.budget << ' ' << wr << ' ' << wc << ' ' << ws << '\n';
    std::ifstream source(bodyPath,std::ios::binary);
    if(!source)throw std::runtime_error("cannot reopen scratch");
    input << source.rdbuf();
    if(source.bad() || !input)throw std::runtime_error("input write failed");
    return stats;
}
void generate(Config c) {
    c=resolve(c);
    if(!c.out.empty() && c.witness.empty())c.witness=c.out+".witness.out";
    if(!c.witness.empty() && !c.out.empty() && fs::absolute(fs::u8path(c.out)).lexically_normal()==fs::absolute(fs::u8path(c.witness)).lexically_normal())throw std::runtime_error("input and witness paths must differ");
    if(!c.out.empty() && !c.witness.empty() && fs::absolute(fs::u8path(c.out+".meta.json")).lexically_normal()==fs::absolute(fs::u8path(c.witness)).lexically_normal())throw std::runtime_error("metadata and witness paths must differ");
    std::ofstream inputFile,witnessFile;
    if(!c.out.empty())inputFile=openOutput(fs::u8path(c.out));
    if(!c.witness.empty())witnessFile=openOutput(fs::u8path(c.witness));
    std::ostream& input=c.out.empty()?std::cout:inputFile;
    std::ostream* witness=c.witness.empty()?nullptr:&witnessFile;
    RNG rng(c.seed);input << c.cases << '\n';
    std::vector<Stats> stats;
    for(int i=1;i<=c.cases;++i)stats.push_back(makeCase(c,rng,input,witness,i));
    input.flush();if(witness)witness->flush();
    if(!c.out.empty()) {
        auto meta=openOutput(fs::u8path(c.out+".meta.json"));
        meta << "{\n  \"version\": 1, \"group\": \"" << c.group << "\", \"mode\": \"" << c.mode << "\",\n  \"seed\": \"" << c.seed << "\", \"n\": " << c.n << ", \"options\": " << c.options << ", \"slackPpm\": " << c.slack << ", \"scale\": " << c.scale << ",\n  \"note\": \"Synthetic adversarial inputs. Witness proves feasibility, not optimality.\",\n  \"cases\": [\n";
        for(std::size_t i=0;i<stats.size();++i) {
            const auto& s=stats[i];
            meta << "    {\"capacity\": \"" << s.capacity << "\", \"budget\": \"" << s.budget << "\", \"witnessSize\": \"" << s.size << "\", \"witnessTime\": \"" << s.time << "\", \"witnessRestore\": \"" << s.restore << "\", \"witnessCost\": \"" << decimal(s.cost) << "\", \"latencyRejectedOptions\": " << s.rejected << ", \"totalOptions\": " << s.options << ", \"totalStages\": " << s.stages;
            if(c.mode=="extreme" || c.mode=="extreme-hard") meta << ", \"randomSamples\": 128, \"uniformRandomPassed\": " << s.randomPassed << ", \"middleRandomPassed\": " << s.middlePassed;
            if(c.mode=="extreme-hard")meta << ", \"jitterPpm\": " << c.jitter;
            meta << "}" << (i+1==stats.size()?"\n":",\n");
        }
        meta << "  ]\n}\n";
    }
    std::cerr << "generated group=" << c.group << " mode=" << c.mode << " N=" << c.n << " options=" << c.options << " cases=" << c.cases << " seed=" << c.seed << '\n';
}
ll integer(const std::string& value) {
    if(value.empty() || value.find_first_not_of("0123456789")!=std::string::npos)throw std::runtime_error("expected unsigned decimal integer");
    std::size_t used=0;ll x=std::stoll(value,&used);if(used!=value.size())throw std::runtime_error("invalid integer");return x;
}
int boundedInt(const std::string& value) {
    ll x=integer(value);if(x>std::numeric_limits<int>::max())throw std::runtime_error("integer too large");return int(x);
}
int main(int argc,char** argv) {
    std::ios::sync_with_stdio(false);std::cin.tie(nullptr);
    try {
        std::vector<std::string> args;
#ifdef _WIN32
        int wideCount=0; LPWSTR* wide=CommandLineToArgvW(GetCommandLineW(),&wideCount);
        if(!wide)throw std::runtime_error("cannot decode command line");
        for(int i=0;i<wideCount;++i){
            const int size=WideCharToMultiByte(CP_UTF8,0,wide[i],-1,nullptr,0,nullptr,nullptr);
            std::string text(std::size_t(size),'\0');
            WideCharToMultiByte(CP_UTF8,0,wide[i],-1,text.data(),size,nullptr,nullptr);
            text.pop_back();args.push_back(std::move(text));
        }
        LocalFree(wide);(void)argc;(void)argv;
#else
        for(int i=0;i<argc;++i)args.emplace_back(argv[i]);
#endif
        Config c;
        for(std::size_t i=1;i<args.size();++i) {
            std::string flag=args[i];
            if(flag=="--help") {
                std::cout << "Usage: gen --group A..F [--n N] [--options M] [--mode MODE]\n"
                  "           [--seed S] [--cases Q] [--slack-ppm P] [--scale K]\n"
                  "           [--out FILE] [--witness FILE]\n"
                  "       gen --suite DIRECTORY [--seed S]\n"
                  "Modes: auto independent capacity coupled balanced stages ties boundary extreme extreme-hard\n"
                  "extreme-hard: --jitter-ppm 0..100000 (default 100).\n"
                  "Group maxima: A=20 B=200 C=1000 D=10000 E/F=100000\n"
                  "A/B/C: single-stage only, at most 4 options; D/E/F: at most 10.\n"
                  "With --out, witness and metadata are written automatically.\n"
                  "Without --out, input goes to stdout; use --witness to save its witness.\n";return 0;
            }
            if(i+1==args.size())throw std::runtime_error("missing value for "+flag);
            const std::string v=args[++i];
            if(flag=="--group") { if(v.size()!=1)throw std::runtime_error("group must be A..F");c.group=v[0]; }
            else if(flag=="--mode")c.mode=v;
            else if(flag=="--n") {c.n=boundedInt(v);if(!c.n)throw std::runtime_error("N must be positive");}
            else if(flag=="--options") {c.options=boundedInt(v);if(!c.options)throw std::runtime_error("options must be positive");}
            else if(flag=="--cases")c.cases=boundedInt(v);
            else if(flag=="--slack-ppm")c.slack=boundedInt(v);
            else if(flag=="--jitter-ppm")c.jitter=boundedInt(v);
            else if(flag=="--scale") {c.scale=boundedInt(v);if(!c.scale)throw std::runtime_error("scale must be positive");}
            else if(flag=="--seed")c.seed=ull(integer(v));
            else if(flag=="--out")c.out=v;
            else if(flag=="--witness")c.witness=v;
            else if(flag=="--suite")c.suite=v;
            else throw std::runtime_error("unknown flag: "+flag);
        }
        if(c.suite.empty()) generate(c);
        else {
            // 20 cases, at the requested 10/15/20/25/20/10 proportions.
            if(c.n || c.options || c.cases!=1 || c.mode!="auto" || c.slack!=-1 || c.jitter!=-1 || c.scale || !c.out.empty() || !c.witness.empty() || c.group!='E')throw std::runtime_error("--suite accepts only --seed in addition to its directory");
            const int counts[6]={2,3,4,5,4,2};
            int serial=0;
            for(int g=0;g<6;++g)for(int j=0;j<counts[g];++j) {
                Config x;x.group=char('A'+g);x.seed=c.seed+ull(serial++);
                x.out=(fs::u8path(c.suite)/(std::string(1,x.group)+"-"+std::to_string(j+1)+".in")).u8string();
                if(j==0)x.n=1;
                if(g==0 && j==1)x.n=20;
                if(g>=1 && g!=5 && j==1)x.n=limits[std::size_t(g)]/2;
                if(g>=2 && j==2)x.mode="balanced";
                if(g==5 && j==0) { x.mode="ties";x.n=20; }
                if(g==3 && j==3)x.slack=0;
                if(g==3 && j==4)x.slack=10000;
                generate(x);
            }
        }
    } catch(const std::exception& e) {std::cerr << "gen: " << e.what() << '\n';return 1;}
}
