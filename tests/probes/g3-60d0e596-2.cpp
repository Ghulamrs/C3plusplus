#include <cstdio>
int cp = 0, dt = 0, as = 0;
struct TrivIt { int p; };
struct CopyIt { int p; CopyIt(int x) : p(x) {} CopyIt(const CopyIt &o) : p(o.p) { cp++; } CopyIt &operator=(const CopyIt &o) { p = o.p; as++; return *this; } };
struct DtorIt { int p; DtorIt(int x) : p(x) {} ~DtorIt() { dt++; } };
template <class I> struct Seq {
    int n;
    I next(I at) { I r = at; r.p = at.p + 1; n++; return r; }
    I two(I a, I b) { I r = a; r.p = a.p * 10 + b.p; return r; }
    I run(I first, I last) { while (first.p != last.p) first = next(first); return first; }
    I mix(I a, const I b) { I k = two(a, b); k = two(b, k); return k; }
    I mem;
    I self() { return next(mem); }
    Seq(I m) : n(0), mem(m) {}
};
int main() {
    TrivIt t0 = { 2 }, t1 = { 6 };
    Seq<TrivIt> a(t0);
    int x = a.run(t0, t1).p, y = a.mix(t0, t1).p, z = a.self().p;
    CopyIt c0(1), c1(4);
    Seq<CopyIt> b(c0);
    int u = b.run(c0, c1).p, v = b.mix(c0, c1).p, w = b.self().p;
    int cp1 = cp, as1 = as;
    DtorIt d0(3), d1(5);
    Seq<DtorIt> d(d0);
    int p = d.next(d0).p, q = d.mix(d0, d1).p, r = d.two(d1, d0).p;
    std::printf("%d %d %d %d | %d %d %d %d | %d %d %d %d\n", x, y, z, a.n, u, v, w, b.n, p, q, r, d.n);
    std::printf("%d %d %d\n", cp1 > 0, as1, dt > 0);
    return 0;
}
