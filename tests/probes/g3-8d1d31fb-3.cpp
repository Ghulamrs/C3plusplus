#include <cstdio>
struct Count { long strong, weak; };
struct Count0 { long strong = 1, weak = 0; };
template <class T> struct Sp {
    T *p; Count *c;
    template <class U> Sp(U *q) : p(q), c(q ? new Count : 0) { if (c) { c->strong = 1; c->weak = 0; } }
    template <class U> Sp(U *q, bool on) : p(q), c(on ? (q ? new Count : 0) : 0) { if (c) c->strong = 5; }
    template <class U> void reset(U *q) { Count *n = q ? new Count : c; if (n != c) { n->strong = 2; delete c; c = n; } p = q; }
    template <class U> void arr(U *q, int k) { Count *n = k > 0 ? new Count[k] : 0; if (n) { n[k - 1].strong = k; p = q; delete c; c = new Count; c->strong = n[k - 1].strong; delete[] n; } }
    template <class U> long both(U *q, U *r) { Count0 *a = q ? new Count0 : 0, *b = r ? new Count0() : 0; long v = (a ? a->strong : 10) + (b ? b->strong : 20); delete a; delete b; return v; }
    template <class U> long nested(U *q, int k) { long *v = q ? (k ? new long(k) : new long(-1)) : 0; long r = v ? *v : 0; delete v; return r; }
    ~Sp() { delete c; }
};
struct A { int v; }; struct B : A { int w; };
int main() {
    B b; b.v = 1; b.w = 2; B *nul = 0; double dv = 0;
    Sp<A> a(&b), z(nul), t(&b, true), f(&b, false);
    long s0 = a.c->strong, s1 = z.c == 0, s2 = t.c->strong, s3 = f.c == 0;
    a.reset(&b); long s4 = a.c->strong; a.reset(nul); long s5 = a.c->strong + (a.p == 0);
    z.arr(&b, 3); long s6 = z.c->strong;
    Sp<const double> d(&dv);
    long s7 = d.both(&dv, static_cast<double *>(0)), s8 = d.nested(&dv, 6) * 10 + d.nested(&dv, 0) + d.nested(static_cast<double *>(0), 4);
    std::printf("%ld %ld %ld %ld %ld %ld %ld %ld %ld\n", s0, s1, s2, s3, s4, s5, s6, s7, s8);
    return 0;
}
