#include <cstdio>
int built = 0, gone = 0, vcalls = 0;
struct Empty { int operator()(int a) const { return a + 1; } };
struct Field { int k; int operator()(int a) const { return a + 2; } };
struct Init { int k = 40; int operator()(int a) const { return a + k; } };
struct Ctor { int k; Ctor() : k(3) { built++; } int operator()(int a) const { return a + k; } };
struct Dtor { ~Dtor() { gone++; } int operator()(int a) const { return a + 4; } };
struct EBase {}; struct FromEmpty : EBase { int operator()(int a) const { return a + 5; } };
struct CBase { CBase() { built += 10; } }; struct FromCtor : CBase { int operator()(int a) const { return a + 6; } };
struct Poly { virtual int v(int a) const { vcalls++; return a + 7; } int operator()(int a) const { return v(a); } };
struct HasMem { Ctor c; int operator()(int a) const { return a + c.k * 100; } };
struct Deflt { Deflt() = default; int operator()(int a) const { return a + 8; } };
struct Templ { template <class U> Templ(U) {} Templ() { built += 1000; } int operator()(int a) const { return a + 9; } };
template <class C> struct Order {
    static int apply(int a) { C c; return c(a); }
    int twice(int a) const { C c; const C d; return c(a) + d(a) * 0; }
};
template <class C> int call(int a) { C c; return Order<C>::apply(a) + c(0) * 0; }
int main() {
    int r[12];
    r[0] = call<Empty>(1); r[1] = call<Field>(1); r[2] = call<Init>(1); r[3] = call<Ctor>(1); r[4] = call<Dtor>(1); r[5] = call<FromEmpty>(1);
    r[6] = call<FromCtor>(1); r[7] = call<Poly>(1); r[8] = call<HasMem>(1); r[9] = call<Deflt>(1); r[10] = call<Templ>(1);
    Order<Empty> oe; Order<Ctor> oc; Order<Dtor> od; Order<Poly> op; Order<HasMem> oh;
    r[11] = oe.twice(1) + oc.twice(2) + od.twice(3) + op.twice(4) + oh.twice(5);
    for (int i = 0; i < 12; i++) std::printf("%d ", r[i]);
    std::printf("\n%d %d %d\n", built, gone, vcalls);
    return 0;
}
