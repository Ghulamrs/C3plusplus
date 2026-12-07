// R5-f (m8r5f4): a made body returning a bound class by value - a parameter by value (moved where the class can move, else
// copied), a parameter by reference, `*p`, `p[i]` and `*this` copied, a plain class by its bytes - built in the caller's object
// by the constructor the replay chooses, under -templates=subst, on the ledger. A local returned (NRVO) stays the replay's.
#define LF_BALANCE_ONLY
#include "lifetime.h"

struct L { int v; L(); L(const L &o); ~L(); };
L::L() : v(0) { lfBuilt(this, "L"); }
L::L(const L &o) : v(o.v + 10) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }

struct M { int v; M(); M(const M &o); M(M &&o); ~M(); };
M::M() : v(0) { lfBuilt(this, "M"); }
M::M(const M &o) : v(o.v + 10) { lfBuilt(this, "M"); }
M::M(M &&o) : v(o.v + 100) { lfBuilt(this, "M"); }
M::~M() { lfGone(this, "M"); }

struct P { int a; int b; };

template <class T> T same(T x) { return x; }
template <class T> T copied(const T &x) { return x; }
template <class T> T deref(const T *p) { return *p; }
template <class T> T at(const T *p, int i) { return p[i]; }
template <class T> T local(const T &x) { T r(x); return r; }

template <class T> struct Box {
    T v;
    Box();
    Box(const Box &o);
    ~Box();
    Box self() const { return *this; }
    Box from(const Box &o) const { return o; }
    Box taken(Box o) const { return o; }
};
template <class T> Box<T>::Box() : v() { lfBuilt(this, "Box"); }
template <class T> Box<T>::Box(const Box &o) : v(o.v + 1) { lfBuilt(this, "Box"); }
template <class T> Box<T>::~Box() { lfGone(this, "Box"); }

int main() {
    lfWatch();
    {
        L l;
        l.v = 1;
        M m;
        m.v = 2;
        printf("%d %d\n", same(l).v, same(m).v);
        printf("%d %d\n", copied(l).v, copied(m).v);
        printf("%d %d\n", deref(&l).v, at(&m, 0).v);
        printf("%d %d\n", local(l).v, local(m).v);
        Box<int> b;
        b.v = 5;
        printf("%d %d %d\n", b.self().v, b.from(b).v, b.taken(b).v);
    }
    P p;
    p.a = 3;
    p.b = 4;
    P q = same(p);
    P r = at(&p, 0);
    printf("%d %d\n", q.a + q.b, r.a * r.b);
    return 0;
}
