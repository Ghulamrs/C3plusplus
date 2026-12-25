// [namespace.memdef]/3: a function a friend declaration alone declares is found by ADL through an associated class - the
// class itself, a base, an enclosing class, a template argument - and by ordinary lookup once its namespace declares it.
#include <cstdio>

namespace geo {
template <class T> struct V { T x; };
template <class T> struct W { T x; friend int inw(const W &w) { return w.x; } };
int outer(const V<int> &v) { return v.x; }
struct P { int x; friend int inp(const P &p) { return p.x; } };
}

template <class T> struct Wrap { T *p; };
struct S { enum E { a, b }; friend int f(E e) { return e + 10; } };
struct B { friend int g(const B &) { return 2; } };
struct D : B {};
struct K { friend int h(const Wrap<K> &) { return 3; } };
struct Out { struct In { int v; }; friend int in(const In &i) { return i.v; } };

struct Q { int x; friend int twice(int n) { return n + n; } };
int twice(int n);
template <class T> struct R { T x; friend int thrice(int n) { return 3 * n; } };
int thrice(int n);

int main() {
    geo::V<int> v; v.x = 3;
    geo::P p; p.x = 4;
    geo::W<int> w; w.x = 5;
    std::printf("%d %d %d\n", outer(v), inp(p), inw(w));
    D d; Wrap<K> k; k.p = 0; Out::In i; i.v = 5; B *pb = &d;
    std::printf("%d %d %d %d %d\n", f(S::b), g(d), h(k), in(i), g(*pb));
    R<int> r; r.x = 2;
    std::printf("%d %d\n", twice(4), thrice(r.x));
    return 0;
}
