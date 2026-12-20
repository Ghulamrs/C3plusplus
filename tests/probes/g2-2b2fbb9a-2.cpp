#include <cstdio>
static int ctors, copies, dtors, hd;
struct Res {
    int v;
    Res(int x) : v(x) { ctors++; }
    Res(const Res &o) : v(o.v) { copies++; }
    ~Res() { dtors++; }
};
struct Big { long a, b, c; };
struct Holder {
    long s;
    Holder(Big g, int k) : s(g.a + g.b + g.c + k) {}
    Holder(const Res &r, int k = 3) : s(r.v * k) {}
    Holder(Big g) : s(g.c) {}
    ~Holder() { hd++; }
};
struct Wide { long s; Wide(long long x, double d = 0.5) : s((long)(x * d)) {} Wide(const Big &g, const Big &h) : s(g.a * h.b) {} };
template <class T> long make(T g, int k) { Holder h(g, k); return h.s; }
template <class T> long deflt(T g) { Holder h(g); Holder i(g); return h.s + i.s; }
template <class T> long two(const T &g, T h) { Wide w(g, h); return w.s; }
template <class T> long inner(T g, int k) { long r = 0; for (int i = 0; i < 2; i++) { Holder h(g, k + i); r += h.s; if (i == 0) continue; } return r; }
int main() {
    Big g = { 1, 2, 3 };
    Res r(5);
    long a = make(g, 4), b = make(r, 2);
    std::printf("%ld %ld n%d c%d d%d h%d\n", a, b, ctors, copies, dtors, hd);
    long c = deflt(g), d = deflt(r);
    std::printf("%ld %ld n%d c%d d%d h%d\n", c, d, ctors, copies, dtors, hd);
    long e = two(g, g), f = two(40LL, 9LL), i = inner(g, 1), j = inner(r, 1);
    std::printf("%ld %ld %ld %ld n%d c%d d%d h%d\n", e, f, i, j, ctors, copies, dtors, hd);
    return 0;
}
