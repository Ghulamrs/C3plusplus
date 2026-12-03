// R5-c step 27: `new (a) T(std::move(v))` in a class template's member - std::move chosen under the binding, an xvalue of
// T: D by its move constructor, C (a copy only) by its copy, P (neither) by v's bytes; the ledger balances.
#include "lifetime.h"
#include <utility>

inline void *operator new(decltype(sizeof 0), void *where) throw() { return where; }

struct D { int v; D(int x); D(const D &o); D(D &&o); ~D(); };
D::D(int x) : v(x) { lfBuilt(this, "D"); }
D::D(const D &o) : v(o.v + 100) { lfBuilt(this, "D"); }
D::D(D &&o) : v(o.v + 1000) { lfBuilt(this, "D"); }
D::~D() { lfGone(this, "D"); }

struct C { int v; C(int x); C(const C &o); };
C::C(int x) : v(x) {}
C::C(const C &o) : v(o.v * 2) {}

struct P { int a, b; };

template <class T> struct Slots {
    T *items_;
    unsigned size_;
    void init(T *store) { items_ = store; size_ = 0; }
    void moveIn(T &v) { new (items_ + size_) T(std::move(v)); size_++; }
    void destroy(T *p) { p->~T(); }
};

double rawD[4], rawC[4], rawP[4];

int main() {
    lfWatch();
    {
        D *ds = reinterpret_cast<D *>(rawD);
        Slots<D> sd;
        sd.init(ds);
        D d5(5), d6(6);
        sd.moveIn(d5);
        sd.moveIn(d6);
        printf("%d %d %u\n", ds[0].v, ds[1].v, sd.size_);
        for (int i = 0; i < 2; i++) sd.destroy(ds + i);
    }
    C *cs = reinterpret_cast<C *>(rawC);
    Slots<C> sc;
    sc.init(cs);
    C three(3);
    sc.moveIn(three);
    printf("%d\n", cs[0].v);
    P *ps = reinterpret_cast<P *>(rawP);
    Slots<P> sp;
    sp.init(ps);
    P one = { 1, 2 };
    sp.moveIn(one);
    printf("%d %d %u\n", ps[0].a, ps[0].b, sp.size_);
    return 0;
}
