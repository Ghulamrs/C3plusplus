// [class.base.init]: a constructor template builds its class's base as any constructor does - by the base's own
// constructor, written or implicit - and [except.ctor]/3 destroys that base when a later member throws.
#include <cstdio>
struct L { int h; L() : h(0) { std::printf("L "); } ~L() { std::printf("~L "); } };
struct Bad { Bad(int x) { if (x) throw x; } };
struct P { int a, b; P(int x, int y) : a(x), b(y) {} };
struct Three {};
struct N : L {
    P v;
    template <class A> N(int, A x, A y) : v(x, y) { h = 1; }
    template <class A> N(Three, A a, A b, A c) : L(), v(a, b) { h = c; }
};
struct Q : L {
    Bad bad;
    template <class A> explicit Q(A a) : bad(a) {}
};
int main(int argc, char **) {
    N n(0, 3, 4);
    N m(Three(), 5, 6, 7);
    std::printf("| %d %d %d %d %d %d\n", n.h, n.v.a, n.v.b, m.h, m.v.a, m.v.b);
    try { Q q(argc); } catch (int) { std::printf("c\n"); }
    return 0;
}
