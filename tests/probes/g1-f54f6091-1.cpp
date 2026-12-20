#include <algorithm>
#include <cstdio>
#include <vector>
struct Region { int b; };
template <class E> struct Flow {
    long long total = 0;
    template <class Fn> void build(const std::vector<E> &s, Fn f, const std::vector<Region> &regions) {
        std::vector<const Region *> open;
        std::vector<int> ints;
        std::vector<double> dbl;
        for (const Region &r : regions) { open.push_back(&r); ints.push_back(r.b); dbl.push_back(r.b + 0.5); }
        ints.erase(std::remove(ints.begin(), ints.end(), 2), ints.end());
        ints.erase(std::find(ints.begin(), ints.end(), 3));
        ints.insert(std::find(ints.begin(), ints.end(), 1), 42);
        ints.push_back(std::max(7, 9));
        ints.push_back(*std::max_element(ints.begin(), ints.end()));
        ints.resize(ints.size() + std::count(dbl.begin(), dbl.end(), 2.5));
        dbl.erase(std::remove(dbl.begin(), dbl.end(), 1.5), dbl.end());
        dbl.push_back(std::min(0.25, 0.75));
        open.erase(std::find(open.begin(), open.end(), &regions[0]));
        open.insert(open.begin(), std::max(&regions[0], &regions[2]));
        for (std::size_t q = 0; q < ints.size(); ++q) total = total * 3 + ints[q];
        for (std::size_t q = 0; q < dbl.size(); ++q) total = total * 3 + static_cast<long long>(dbl[q] * 4);
        for (std::size_t q = 0; q < open.size(); ++q) total = total * 3 + open[q]->b;
        total += static_cast<int>(s.size()) + f(1);
    }
};
struct Entry { int v; };
struct One { int operator()(int x) const { return x; } };
int main() {
    std::vector<Entry> v(3);
    std::vector<Region> rg(3);
    rg[0].b = 1; rg[1].b = 2; rg[2].b = 3;
    Flow<Entry> fl;
    fl.build(v, One(), rg);
    std::printf("%lld\n", fl.total);
    return 0;
}
