#include <cstdio>
#include <string>
int made = 0, gone = 0, constCalls = 0, mutCalls = 0;
struct Tr { int v; Tr(int x = 0) : v(x) { ++made; } Tr(const Tr &o) : v(o.v) { ++made; } ~Tr() { ++gone; } };
struct Pair { int a; int b; };
struct Big { double d[4]; long long t; };
template <class F, class R, class... Args> struct Model {
    static R call(void *p, Args... a) { return (*static_cast<F *>(p))(a...); }
    static R ccall(const void *p, Args... a) { return (*static_cast<const F *>(p))(a...); }
    static int field(void *p, Args... a) { return (*static_cast<F *>(p))(a...).v; }
    static void drop(void *p, Args... a) { (*static_cast<F *>(p))(a...); }
};
template <class P, class R> R viaPtr(P p, int x) { return (*p)(x); }
struct MakeTr {
    int base;
    Tr operator()(int x) const { ++constCalls; return Tr(base + x); }
    Tr operator()(int x) { ++mutCalls; return Tr(base * x); }
    Tr operator()(Tr t, const Tr &u) const { return Tr(t.v + u.v + base); }
};
struct MakeBig { Big operator()(int x, double y, Pair p) const { Big b = { { y, y * 2, 0, 0 }, x + p.a + p.b }; return b; } };
struct MakeConst { const Pair operator()(int x) const { Pair p = { x, x + 1 }; return p; } };
static Pair freePair(int x) { Pair p = { x * 2, x * 3 }; return p; }
int main() {
    {
        MakeTr m = { 10 };
        MakeBig mb;
        MakeConst mc;
        Pair pp = { 3, 4 };
        Tr a = Model<MakeTr, Tr, int>::call(&m, 2);
        Tr b = Model<MakeTr, Tr, int>::ccall(&m, 2);
        Tr arg(5);
        Tr c = Model<MakeTr, Tr, Tr, const Tr &>::call(&m, arg, arg);
        int f = Model<MakeTr, Tr, int>::field(&m, 3);
        Model<MakeTr, Tr, int>::drop(&m, 4);
        Big big = Model<MakeBig, Big, int, double, Pair>::call(&mb, 1, 2.5, pp);
        Pair cp = Model<MakeConst, Pair, int>::call(&mc, 7);
        Pair fp = viaPtr<Pair (*)(int), Pair>(freePair, 5);
        Tr vt = viaPtr<MakeTr *, Tr>(&m, 6);
        std::printf("%d %d %d %d %lld %.1f %d %d %d %d\n", a.v, b.v, c.v, f, big.t, big.d[1], cp.b, fp.a + fp.b, vt.v, constCalls * 10 + mutCalls);
    }
    std::printf("live=%d\n", made - gone);
    return 0;
}
