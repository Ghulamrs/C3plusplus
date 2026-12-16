#include <algorithm>
#include <cstdio>
#include <vector>
struct Region { int b; };
template <class E> struct Flow {
    int total = 0;
    template <class Fn> void build(const std::vector<E> &s, Fn f, const std::vector<Region> &regions) {
        std::vector<const Region *> open;
        for (const Region &r : regions) open.push_back(&r);
        for (const Region &r : regions)
            if (r.b == 2) open.erase(std::remove(open.begin(), open.end(), &r), open.end());
        total += static_cast<int>(open.size()) + static_cast<int>(s.size()) + f(1);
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
    std::printf("%d\n", fl.total);
}
