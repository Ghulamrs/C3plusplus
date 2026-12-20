#include <cstdio>
#include <utility>
int live = 0, order = 0;
template <class P> struct It {
    P p;
    It(P q) : p(q) {}
    template <class P2> It(const It<P2> &o) : p(o.p) {}
};
struct Tr { int v; int stamp; explicit Tr(int x) : v(x), stamp(++order) { live++; } Tr(const Tr &o) : v(o.v), stamp(o.stamp) { live++; } ~Tr() { live--; order += 100; } };
struct Wide { long long v; Wide(int x) : v(x) {} Wide(double d) : v((long long)(d * 10)) {} Wide(const char *s) : v(s[0]) {} };
struct Src { int n; operator Wide() const { return Wide(n * 3); } };
template <class T> int stampOf(const Tr &a, T t) { return a.stamp * 1000 + order + (int)t; }
template <class T> struct Table {
    typedef It<T *> iterator;
    typedef It<const T *> const_iterator;
    typedef Wide wide;
    typedef Tr tr;
    T a[2];
    std::pair<const_iterator, bool> first() { return std::pair<const_iterator, bool>(const_iterator(&a[0]), true); }
    std::pair<const_iterator, int> second() { return std::pair<const_iterator, int>((const_iterator)&a[1], 2); }
    std::pair<const_iterator, int> third() { return std::pair<const_iterator, int>(static_cast<const_iterator>(a + 1), 3); }
    std::pair<const_iterator, int> viaIt() { return std::pair<const_iterator, int>(const_iterator(iterator(a)), 4); }
    long long w(int i) { return wide(a[i]).v + ((wide)a[i]).v * 100 + static_cast<wide>("A").v * 10000; }
    int t(int i) { return stampOf(tr(i), a[0]) + (live == 0 ? 0 : 500000); }
    int t2() { int r = tr(5).v + static_cast<tr>(6).v + ((tr)7).v; return r * 10 + live; }
};
int main() {
    Table<int> h = {{7, 8}}; Table<double> d = {{1.5, 2.5}};
    printf("%d %d %d %d %g %g\n", *h.first().first.p, *h.second().first.p, *h.third().first.p, *h.viaIt().first.p, *d.second().first.p, *d.viaIt().first.p);
    Src s = {4};
    printf("%lld %lld %d\n", h.w(0), d.w(1), s.n);
    int r1 = h.t(3), r2 = d.t(4), r3 = h.t2();
    printf("%d %d %d %d %d\n", r1, r2, r3, live, order);
    return 0;
}
