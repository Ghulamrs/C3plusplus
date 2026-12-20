#include <cstdio>
#include <string>
#include <vector>
struct Region { std::string target; };
template <class E> struct Flow {
    int total = 0;
    template <class Fn> void build(const std::vector<E> &s, Fn f, const std::vector<Region> &regions) {
        struct Throw {
            int call; std::string pad;
            int weight() const { return call * 2 + static_cast<int>(pad.size()); }
        };
        struct Made {
            int call; std::string pad;
            Made(int c, const std::string &p) : call(c + 100), pad(p + "!") {}
        };
        std::vector<Throw> throws;
        std::vector<Made> mades;
        for (int k = 0; k < static_cast<int>(s.size()); ++k) {
            const E &e = s[k];
            if (f(e))
                for (const Region &r : regions) {
                    throws.push_back(Throw{k, r.target});
                    throws.push_back({k + 1, r.target});
                    Throw t = {k + 2, r.target};
                    throws.push_back(t);
                    mades.push_back(Made{k, r.target});
                    mades.push_back(Made(k, r.target));
                }
        }
        for (std::size_t q = 0; q < throws.size(); ++q) total += throws[q].weight();
        for (std::size_t q = 0; q < mades.size(); ++q) total += mades[q].call + static_cast<int>(mades[q].pad.size());
        throws.resize(1);
        mades.erase(mades.begin());
        total += static_cast<int>(throws.size() + mades.size()) * 10000;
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
    return 0;
}
