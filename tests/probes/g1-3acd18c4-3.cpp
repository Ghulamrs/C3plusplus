#include <algorithm>
#include <cstdio>
#include <vector>
struct Region { int b; };
template <class T> int count3(const T *b, const T *e, const T &x) { int n = 0; for (; b != e; ++b) n += *b == x; return n; }
template <class T> T clampTo(const T &x, const T &lo, const T &hi) { return x < lo ? lo : hi < x ? hi : x; }
template <class E> struct Flow {
    long long total = 0;
    int fixedArr[5];
    Flow() { for (int i = 0; i < 5; ++i) fixedArr[i] = i % 3; }
    void member(const std::vector<E> &s) {
        std::vector<int> open(5, 2);
        open[1] = 4;
        total += std::remove(open.begin(), open.end(), 2) - open.begin();
        total += count3(fixedArr, fixedArr + 5, 1) * 10 + count3(fixedArr, fixedArr + 5, 0) * 100;
        total += clampTo(7, 1, 5) * 1000 + clampTo(-3, 1, 5) * 10000 + static_cast<int>(clampTo(2.5, 3.0, 4.0) * 2) * 100000;
        total += static_cast<long long>(s.size());
    }
    template <class Fn> void tmpl(const std::vector<E> &s, Fn f, const std::vector<Region> &regions) {
        std::vector<const Region *> open;
        std::vector<int> ints;
        for (const Region &r : regions) { open.push_back(&r); ints.push_back(r.b); }
        total += std::count(ints.begin(), ints.end(), 2) + std::count(open.begin(), open.end(), &regions[1]) * 10;
        total += std::count(open.begin(), open.end(), nullptr) * 100 + (std::find(ints.begin(), ints.end(), 3) - ints.begin()) * 1000;
        total += std::max(f(1), 4) * 10000 + std::min(static_cast<int>(s.size()), 2) * 100000 + clampTo(f(9), 1, 5) * 1000000;
    }
};
struct Entry { int v; };
struct One { int operator()(int x) const { return x; } };
int main() {
    std::vector<Entry> v(3);
    std::vector<Region> rg(3);
    rg[0].b = 1; rg[1].b = 2; rg[2].b = 3;
    Flow<Entry> fl;
    fl.member(v);
    std::printf("%lld\n", fl.total);
    fl.tmpl(v, One(), rg);
    std::printf("%lld\n", fl.total);
    return 0;
}
