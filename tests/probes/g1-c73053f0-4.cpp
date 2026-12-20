#include <cstdio>
#include <string>
#include <vector>
struct Region { std::string target; };
template <class E> struct Flow {
    long long total = 0;
    template <class Fn> void build(const std::vector<E> &s, Fn f, const std::vector<Region> &regions) {
        struct Throw { int call; std::string pad; E entry; };
        struct Pair { Fn fn; int k; };
        std::vector<Throw> throws;
        std::vector<Pair> pairs;
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            if (f(e))
                for (const Region &r : regions) {
                    Throw t = {k, r.target, e}; throws.push_back(t);
                    pairs.push_back(Pair{f, k});
                }
        }
        for (std::size_t q = 0; q < throws.size(); ++q) total += throws[q].call + static_cast<int>(throws[q].pad.size()) + static_cast<long long>(throws[q].entry.v) * 100;
        for (std::size_t q = 0; q < pairs.size(); ++q) total += pairs[q].fn(s[0]) * 1000 + pairs[q].k;
    }
};
template <class E> long long freeFn(const std::vector<E> &s, const std::vector<Region> &regions) {
    struct Throw { int call; std::string pad; };
    std::vector<Throw> throws;
    for (int k = 0; k < static_cast<int>(s.size()); ++k)
        if (s[k].v > 1)
            for (const Region &r : regions) throws.push_back(Throw{k, r.target});
    long long total = 0;
    for (std::size_t q = 0; q < throws.size(); ++q) total += throws[q].call + static_cast<int>(throws[q].pad.size());
    return total;
}
struct Entry { int v; };
struct Entry2 { double v; };
struct Odd { template <class T> bool operator()(const T &e) const { return static_cast<int>(e.v) % 2 != 0; } };
int main() {
    std::vector<Entry> v(3);
    v[0].v = 1; v[1].v = 2; v[2].v = 3;
    std::vector<Entry2> w(2);
    w[0].v = 7.5; w[1].v = 9.25;
    std::vector<Region> rg(2);
    rg[0].target = "ab"; rg[1].target = "c";
    Flow<Entry> fl; fl.build(v, Odd(), rg);
    Flow<Entry2> fl2; fl2.build(w, Odd(), rg);
    std::printf("%lld %lld %lld %lld\n", fl.total, fl2.total, freeFn(v, rg), freeFn(w, rg));
    return 0;
}
