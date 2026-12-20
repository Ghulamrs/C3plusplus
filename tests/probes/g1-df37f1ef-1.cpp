#include <cstdio>
#include <vector>

namespace opt {

struct Dir {
    int k;
    int begins() const { return k == 1 ? 1 : 0; }
    int begins() { return k == 1 ? 10 : 100; }
    int over(int x) const { return x + 1; }
    int over(double x) const { return static_cast<int>(x) + 1000; }
    int over(long long x) const { return static_cast<int>(x) + 100000; }
    int dflt(int a, int b = 7) const { return a * b + k; }
    static int stat(int a) { return a + 3; }
    void bump() { ++k; }
    int &slot() { return k; }
};
struct Entry { Dir dir; mutable Dir mdir; };

template <class E> struct Flow {
    long long depth = 0;
    template <class Fn> void c(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) depth += s[k].dir.begins() * f(k) + s[k].mdir.begins();
    }
    template <class Fn> void m(std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) depth += s[k].dir.begins() * f(k) + s[k].mdir.begins();
    }
    template <class Fn> void o(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) depth += s[k].dir.over(f(k)) + s[k].dir.over(2.5) + s[k].dir.over(3LL) + s[k].dir.over('a');
    }
    template <class Fn> void d(const std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) depth += s[k].dir.dflt(f(k)) + s[k].dir.dflt(2, 3) + s[k].dir.stat(1);
    }
    template <class Fn> void b(std::vector<E> &s, Fn f) {
        for (std::size_t k = 0; k < s.size(); ++k) { s[k].dir.bump(); s[k].dir.slot() += f(k); (s[k]).dir.bump(); depth += s[k].dir.slot(); }
    }
};

}

static int weight(std::size_t k) { return static_cast<int>(k) + 1; }

int main() {
    std::vector<opt::Entry> v;
    const int ks[] = { 1, 0, 1, 2, 1 };
    for (int k : ks) { opt::Entry e; e.dir.k = k; e.mdir.k = 1 - k; v.push_back(e); }
    opt::Flow<opt::Entry> f;
    f.c(v, weight); std::printf("%lld\n", f.depth);
    f.m(v, weight); std::printf("%lld\n", f.depth);
    f.o(v, weight); std::printf("%lld\n", f.depth);
    f.d(v, weight); std::printf("%lld\n", f.depth);
    f.b(v, weight); std::printf("%lld %d\n", f.depth, v[4].dir.k);
    return 0;
}
