// cx-m87r: a bound class by value in a made body - `T r(a); return r;` built in the caller's object ([class.copy]/31) and destroyed
// there when the body throws, `return T();`, `T x = T();`, an array's element assigned, `r.a[i]` of a class named over N.
#define LF_BALANCE_ONLY     // the copies elided are the compiler's choice
#include "lifetime.h"

struct L {
    int v;
    L();
    explicit L(int n);
    L(const L &o);
    ~L();
    L &operator=(const L &o);
};
L::L() : v(5) { lfBuilt(this, "L"); }
L::L(int n) : v(n) { lfBuilt(this, "L"); }
L::L(const L &o) : v(o.v) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }
L &L::operator=(const L &o) { v = o.v; printf("copy= %d\n", v); return *this; }

struct Plain { int a; double b; };
struct Count { int n; int step; Count(); };
Count::Count() : n(7), step(2) {}

void check(int n) { if (n < 0) throw n; }

template <class T> T named(int n) { T r(n); check(n); r.v += 1; return r; }
template <class T> T either(int n) { if (n > 3) { T a(n); a.v += 10; return a; } T b(n * 2); return b; }
template <class T> T inner(int n) { for (int i = 0; i < n; i++) { T r(i); if (i == 2) return r; } return T(); }
template <class T> T beside(int n) { T other(n); T r(other.v + 1); check(n - 1); return r; }
template <class T> T fresh() { return T(); }
template <class T> T local() { T x = T(); return x; }

template <class T> struct Maker {
    T kept[3];
    int k;
    T made(int n) const { T r(n + k); return r; }
    T blank() { return T(); }
    Maker with(int n) const { Maker m; m.k = k + n; return m; }
};
template <class T> struct Row {
    T items[3];
    T one;
    void shift() { items[0] = items[1]; items[1] = items[2]; one = items[0]; items[2] = one; }
};

template <int N> struct V { int a[N]; };
template <int N, int K> V<N + K> join(const V<N> &x, const V<K> &y) {
    V<N + K> r;
    for (int i = 0; i < N; i++) r.a[i] = x.a[i];
    for (int i = 0; i < K; i++) r.a[N + i] = y.a[i] * 2;
    return r;
}

int main() {
    lfWatch();
    {
        L a = named<L>(3), b = either<L>(4), c = either<L>(2), d = inner<L>(5), e = inner<L>(1), f = beside<L>(6);
        printf("%d %d %d %d %d %d\n", a.v, b.v, c.v, d.v, e.v, f.v);
        L g = fresh<L>(), h = local<L>();
        printf("%d %d\n", g.v, h.v);
        named<L>(8);
        int caught = 0;
        try { named<L>(-4); } catch (int n) { caught += n; }
        try { beside<L>(0); } catch (int n) { caught += n; }
        printf("%d\n", caught);
        Maker<L> m;
        m.k = 2;
        L p = m.made(9), q = m.blank(), r = m.with(5).made(1);
        printf("%d %d %d\n", p.v, q.v, r.v);
        Row<L> w;
        w.items[1].v = 4;
        w.items[2].v = 6;
        w.shift();
        printf("%d %d %d %d\n", w.items[0].v, w.items[1].v, w.items[2].v, w.one.v);
    }
    Plain p = fresh<Plain>(), q = local<Plain>();
    Count c = fresh<Count>(), d = local<Count>();
    printf("%d %.1f %d %.1f %d %d %d %d\n", p.a, p.b, q.a, q.b, c.n, c.step, d.n, d.step);
    V<1> x = { { 5 } };
    V<2> y = { { 6, 7 } };
    V<3> z = join(x, y);
    printf("%d %d %d\n", z.a[0], z.a[1], z.a[2]);
    return 0;
}
