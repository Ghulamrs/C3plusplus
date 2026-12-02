// R5-m: a class member built from an xvalue of its own class, `: second(static_cast<T2 &&>(b))`, where that class has a
// converting constructor from another class (ranked below the move or copy's identity binding, so never chosen), or a
// constructor template that deduces beside a written `C(C &&)` (a tie the non-template wins, or a worse binding).
#include "lifetime.h"

struct D {
    int v;
    D(int x);
};
D::D(int x) : v(x) {}

struct C {
    int v;
    C(int x);
    C(const D &d);
    C(const C &o);
    C(C &&o);
    ~C();
};
C::C(int x) : v(x) { lfBuilt(this, "C"); printf("C(%d)\n", v); }
C::C(const D &d) : v(d.v + 7) { lfBuilt(this, "C"); printf("C from D %d\n", v); }
C::C(const C &o) : v(o.v + 100) { lfBuilt(this, "C"); printf("C copy %d\n", v); }
C::C(C &&o) : v(o.v + 1000) { o.v = -1; lfBuilt(this, "C"); printf("C move %d\n", v); }
C::~C() { lfGone(this, "C"); printf("~C %d\n", v); }

struct M {
    int v;
    M(int x);
    M(D d);
    M(const M &o);
};
M::M(int x) : v(x) { printf("M(%d)\n", v); }
M::M(D d) : v(d.v + 9) { printf("M from D %d\n", v); }
M::M(const M &o) : v(o.v + 100) { printf("M copy %d\n", v); }

struct G {
    int v;
    G(int x);
    G(const G &o);
    G(G &&o);
    template <class U> G(U &&u) : v(u.v + 10000) { printf("G forward %d\n", v); }
    template <class U> G(const U &u, int k) : v(u.v + k) { printf("G pair %d\n", v); }
};
G::G(int x) : v(x) { printf("G(%d)\n", v); }
G::G(const G &o) : v(o.v + 100) { printf("G copy %d\n", v); }
G::G(G &&o) : v(o.v + 1000) { printf("G move %d\n", v); }

struct H {
    int v;
    H(int x);
    H(H &&o);
    template <class U> H(const U &u) : v(u.v + 20000) { printf("H template %d\n", v); }
};
H::H(int x) : v(x) { printf("H(%d)\n", v); }
H::H(H &&o) : v(o.v + 1000) { printf("H move %d\n", v); }

template <class T1, class T2> struct Two {
    T1 first;
    T2 second;
    Two(const T1 &a, T2 &&b) : first(a), second(static_cast<T2 &&>(b)) {}
};

template <class T> struct One {
    T only;
    One(T &&b) : only(static_cast<T &&>(b)) {}
};

int main() {
    lfWatch();
    {
        C a(1), b(2);
        Two<C, C> t(a, static_cast<C &&>(b));
        printf("%d %d %d %d\n", t.first.v, t.second.v, a.v, b.v);
        M m(3), n(4);
        Two<M, M> u(m, static_cast<M &&>(n));
        printf("%d %d\n", u.first.v, u.second.v);
        G f(5), g(6);
        Two<G, G> w(f, static_cast<G &&>(g));
        printf("%d %d\n", w.first.v, w.second.v);
        H h(7);
        One<H> o(static_cast<H &&>(h));
        printf("%d\n", o.only.v);
    }
    return 0;
}
