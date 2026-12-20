#include <cstdio>
#include <string>
#include <vector>
int made = 0, copies = 0, gone = 0;
struct Tr { int v; Tr(int x = 0) : v(x) { ++made; } Tr(const Tr &o) : v(o.v) { ++made; ++copies; } ~Tr() { ++gone; } };
struct Region { Tr target; std::string name; };
template <class E> struct Flow {
    int total = 0;
    template <class Fn> void build(const std::vector<E> &s, Fn f, const std::vector<Region> &regions) {
        struct Throw { int call; Tr pad; std::string name; };
        struct Other { Tr a; Tr b; };
        std::vector<Throw> throws;
        std::vector<Other> others;
        throws.reserve(8);
        others.reserve(8);
        std::vector<const Region *> open;
        for (const Region &r : regions) open.push_back(&r);
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            if (f(e))
                for (const Region *r : open) {
                    throws.push_back(Throw{k, r->target, r->name});
                    others.push_back(Other{r->target, Tr(k)});
                }
        }
        others.pop_back();
        for (std::size_t q = 0; q < throws.size(); ++q) total += throws[q].call + throws[q].pad.v + static_cast<int>(throws[q].name.size());
        for (std::size_t q = 0; q < others.size(); ++q) total += others[q].a.v * 100 + others[q].b.v;
        throws.clear();
        total += static_cast<int>(throws.size());
    }
};
struct Entry { int v; };
struct Entry2 { long long v; };
struct Odd { template <class T> bool operator()(const T &e) const { return e.v % 2 != 0; } };
int main() {
    {
        std::vector<Entry> v(3);
        v[0].v = 1; v[1].v = 2; v[2].v = 3;
        std::vector<Entry2> w(2);
        w[0].v = 7; w[1].v = 9;
        std::vector<Region> rg(2);
        rg[0].target.v = 3; rg[0].name = "ab"; rg[1].target.v = 4; rg[1].name = "c";
        made = copies = gone = 0;
        Flow<Entry> fl;
        fl.build(v, Odd(), rg);
        std::printf("%d made=%d copies=%d gone=%d\n", fl.total, made, copies, gone);
        Flow<Entry2> fl2;
        fl2.build(w, Odd(), rg);
        std::printf("%d made=%d copies=%d gone=%d\n", fl2.total, made, copies, gone);
    }
    std::printf("live=%d\n", made - gone);
    return 0;
}
