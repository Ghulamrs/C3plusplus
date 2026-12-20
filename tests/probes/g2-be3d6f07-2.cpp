#include <cstdio>
static int copies;
struct V { int v; V(int x) : v(x) {} V(const V &o) : v(o.v) { copies++; } };
struct Pair { int x; int y; };
struct Scale {
    int by;
    template <class P> long long wide(const P &p, long long k) const;
    template <class P> double frac(const P &p, double d = 0.25) const;
    template <class P> bool pos(const P &p) const;
    template <class P> const P *self(const P &p) const;
    template <class P> int byVal(P p, V v) const;
    template <class P, int N> int arr(const P (&a)[N]) const;
    long long both(const Pair &p) const;
};
long long Scale::both(const Pair &p) const {
    Pair two[2]; two[0] = p; two[1] = p; two[1].x = 10;
    V v(5);
    long long s = wide(p, 3) + (long long)(frac(p, 0.5) * 8) + (pos(p) ? 1000 : 0);
    s += self(p)->y * 10000 + byVal(p, v) * 100000 + arr(two) * 1000000LL;
    return s;
}
template <class P> long long Scale::wide(const P &p, long long k) const { return (p.x + p.y) * by * k; }
template <class P> double Scale::frac(const P &p, double d) const { return p.x * d; }
template <class P> bool Scale::pos(const P &p) const { return p.x > 0 && p.y > 0; }
template <class P> const P *Scale::self(const P &p) const { return &p; }
template <class P> int Scale::byVal(P p, V v) const { p.x += v.v; return p.x; }
template <class P, int N> int Scale::arr(const P (&a)[N]) const { int s = 0; for (int i = 0; i < N; i++) s += a[i].x; return s; }
int main() {
    Scale s; s.by = 2;
    Pair p; p.x = 3; p.y = 4;
    long long r = s.both(p);
    std::printf("%lld c%d\n", r, copies);
    return 0;
}
