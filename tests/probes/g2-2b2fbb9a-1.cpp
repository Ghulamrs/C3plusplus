#include <cstdio>
static int which, copies;
struct Big { long a, b, c; };
struct Cp { int v; Cp(int x) : v(x) {} Cp(const Cp &o) : v(o.v) { copies++; } };
struct Holder {
    long s;
    Holder(Big g, int k) : s(g.a + g.b + g.c + k) { which = which * 10 + 1; }
    Holder(long g, int k) : s(g * k) { which = which * 10 + 2; }
    Holder(const char *p, int k) : s(p[k]) { which = which * 10 + 3; }
    Holder(double d, int k) : s((long)(d * k)) { which = which * 10 + 4; }
    Holder(Cp c, int k) : s(c.v + k) { which = which * 10 + 5; }
    Holder(const Cp &c) : s(c.v) { which = which * 10 + 6; }
    template <class U> Holder(U *p, U *q) : s(q - p) { which = which * 10 + 7; }
};
struct Conv { int v; operator Holder() const { return Holder(100L, v); } };
template <class T> long make(T g, int k) { Holder h(g, k); return h.s; }
template <class T> long makeRef(const T &g, int k) { Holder h(g, k); const Holder i(g, k + 1); return h.s + i.s; }
template <class T> long one(const T &g) { Holder h(g); Holder i = g; return h.s + i.s; }
template <class T> long ptrs(T *p, int n) { Holder h(p, p + n); return h.s; }
template <class T> long copyOf(const T &g) { T h(g); T i = h; return i.s; }
int main() {
    Big g = { 1, 2, 3 };
    Cp c(40);
    Conv cv = { 6 };
    Holder hh(5L, 5);
    which = 0;
    long r1 = make(g, 4), r2 = make(7L, 3), r3 = make("abc", 1), r4 = make(2.5, 4), r5 = make(c, 2), r6 = make('a', 2), r7 = make(3, 3);
    std::printf("%ld %ld %ld %ld %ld %ld %ld w%d c%d\n", r1, r2, r3, r4, r5, r6, r7, which, copies);
    which = 0;
    long s1 = makeRef(g, 1), s2 = makeRef(c, 1), s3 = makeRef(1.5f, 2), s4 = one(c), s5 = one(cv), s6 = ptrs(&g, 3), s7 = copyOf(hh);
    std::printf("%ld %ld %ld %ld %ld %ld %ld w%d c%d\n", s1, s2, s3, s4, s5, s6, s7, which, copies);
    return 0;
}
