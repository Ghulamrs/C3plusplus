#include <cstdio>
#include <utility>
int memberEq = 0, freeLt = 0, memberLt = 0;
struct Base { int k; bool operator==(const Base &o) const { ++memberEq; return k == o.k; } };
struct Derived : Base { int extra; };
struct Both { int k; bool operator<(const Both &o) const { ++memberLt; return k < o.k; } };
bool operator<(Both &a, Both &b) { ++freeLt; return a.k < b.k; }
struct Conv { int k; operator int() const { return k; } };
struct Volat { int k; bool operator==(const Volat &o) const volatile { return k == o.k; } };
struct Virt { int k; virtual bool operator==(const Virt &o) const { return k == o.k; } virtual ~Virt() {} };
struct VirtD : Virt { bool operator==(const Virt &o) const { return k + 1 == o.k; } };
template <class A> struct One { A first; };
template <class A> bool eq(const One<A> &a, const One<A> &b) { return a.first == b.first; }
template <class A> bool lt(const One<A> &a, const One<A> &b) { return a.first < b.first; }
template <class A> bool ltm(One<A> &a, One<A> &b) { return a.first < b.first; }
template <class A> bool virt(const A &a, const A &b) { return a == b; }
int main() {
    One<Derived> d1, d2; d1.first.k = 3; d2.first.k = 3; d1.first.extra = 1; d2.first.extra = 2;
    One<Both> b1, b2; b1.first.k = 1; b2.first.k = 2;
    One<Conv> c1, c2; c1.first.k = 4; c2.first.k = 4;
    One<Volat> v1, v2; v1.first.k = 5; v2.first.k = 6;
    VirtD x, y; x.k = 1; y.k = 2;
    const Virt &rx = x, &ry = y;
    std::pair<Derived, Both> p1, p2; p1.first.k = 1; p2.first.k = 1; p1.second.k = 2; p2.second.k = 3;
    int r1 = eq(d1, d2), r2 = lt(b1, b2), r3 = ltm(b1, b2), r4 = eq(c1, c2), r5 = lt(c1, c2), r6 = eq(v1, v2), r7 = virt(rx, ry), r8 = p1 < p2;
    std::printf("%d %d %d %d %d %d %d %d eq=%d free=%d member=%d\n", r1, r2, r3, r4, r5, r6, r7, r8, memberEq, freeLt, memberLt);
    return 0;
}
