#include <cstdio>
#include <string>
int made = 0, gone = 0;
struct Id { int v; int w; };
struct Tr { int v; Tr(int x = 0) : v(x) { ++made; } Tr(const Tr &o) : v(o.v) { ++made; } ~Tr() { ++gone; } };
template <class R, class A> struct Holder {
    R (*fp)(A);
    Holder(R (*f)(A)) : fp(f) {}
    R call(A x) { return fp(x); }
    R star(A x) { return (*fp)(x); }
    R viaRef(A x) { return fp(x); }
    int field(A x) { return fp(x).v; }
    int twice(A x) { R a = fp(x); const R &b = fp(x); fp(x); return a.v + b.v; }
};
template <class R> R through(R (*fp)(int), int x) { return fp(x); }
template <class F> int member(F f, int x) { return f(x).v; }
static Id plainId(int i) { Id r = { i, i * 2 }; return r; }
static Tr plainTr(int i) { return Tr(i + 1); }
static std::string plainStr(int i) { return std::string(i, 's'); }
struct Maker { int base; Tr make(int i) { return Tr(i + base); } Id id(int i) { Id r = { base, i }; return r; } };
int main() {
    {
        Holder<Id, int> hi(plainId);
        Holder<Tr, int> ht(plainTr);
        Holder<std::string, int> hs(plainStr);
        Maker m = { 100 };
        std::printf("%d %d %d %d %d\n", hi.call(3).w, hi.star(4).v, hi.viaRef(5).w, hi.field(6), hi.twice(7));
        const int t1 = ht.call(3).v, t2 = ht.star(4).v, t3 = ht.viaRef(5).v, t4 = ht.field(6), t5 = ht.twice(7);
        std::printf("%d %d %d %d %d live=%d\n", t1, t2, t3, t4, t5, made - gone);
        std::printf("%d %d %d\n", static_cast<int>(hs.call(3).size()), static_cast<int>(hs.star(4).size()), static_cast<int>(hs.viaRef(5).size()));
        std::printf("%d %d %d %d %d %d\n", through(plainId, 8).w, through(plainTr, 9).v, static_cast<int>(through(plainStr, 2).size()), member(plainTr, 1), m.make(2).v, m.id(3).w);
    }
    std::printf("live=%d\n", made - gone);
    return 0;
}
