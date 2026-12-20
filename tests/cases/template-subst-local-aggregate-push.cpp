#include <cstdio>
#include <string>
#include <vector>
struct Region { std::string target; };
template <class E> struct Flow {
    int total = 0;
    template <class Fn> void build(const std::vector<E> &s, Fn f, const std::vector<Region> &regions) {
        struct Throw { int call; std::string pad; };
        std::vector<Throw> throws;
        std::vector<const Region *> open;
        for (const Region &r : regions) open.push_back(&r);
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            if (f(e))
                for (const Region *r : open) throws.push_back(Throw{k, r->target});
        }
        for (std::size_t q = 0; q < throws.size(); ++q) total += throws[q].call + static_cast<int>(throws[q].pad.size());
    }
};
struct Entry { int v; };
struct Odd { bool operator()(const Entry &e) const { return e.v % 2 != 0; } };
int main() {
    std::vector<Entry> v(3);
    v[0].v = 1; v[1].v = 2; v[2].v = 3;
    std::vector<Region> rg(2);
    rg[0].target = "ab"; rg[1].target = "c";
    Flow<Entry> fl;
    fl.build(v, Odd(), rg);
    std::printf("%d\n", fl.total);
}
