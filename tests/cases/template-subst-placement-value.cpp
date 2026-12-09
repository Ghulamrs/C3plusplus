// m8r5e68: `new (a) T()` of a class in a class template's members, the address typed dependent by the read - vector:79's and
// :215's - made under the binding: D by its default constructor, Z by its implicit one over storage zeroed first ([dcl.init]/8),
// P (scalars, no constructor) zeroed. The storage is filled first, so a missing zero shows; the ledger balances.
#include "lifetime.h"
#include <string.h>

inline void *operator new(decltype(sizeof 0), void *where) throw() { return where; }

struct D { int v; D(); ~D(); };
D::D() : v(7) { lfBuilt(this, "D"); }
D::~D() { lfGone(this, "D"); }

struct C { int v; C(); };
C::C() : v(9) {}

struct Z { int k; C c; int m; };

struct P { int a, b; };

template <class T> struct Slots {
    T *items_;
    unsigned size_;
    void init(T *store) { items_ = store; size_ = 0; }
    void grow(unsigned n) { while (size_ < n) { new (items_ + size_) T(); size_++; } }
    void make(T *at, int n) { for (int i = 0; i < n; i++) new (at + i) T(); }
    void destroy(T *p) { p->~T(); }
};

double rawD[4], rawZ[6], rawP[4];

int main() {
    lfWatch();
    memset(rawD, 0x55, sizeof rawD);
    memset(rawZ, 0x55, sizeof rawZ);
    memset(rawP, 0x55, sizeof rawP);
    D *ds = reinterpret_cast<D *>(rawD);
    Slots<D> sd;
    sd.init(ds);
    sd.grow(2);
    sd.make(ds + 2, 1);
    printf("%d %d %d %u\n", ds[0].v, ds[1].v, ds[2].v, sd.size_);
    for (int i = 0; i < 3; i++) sd.destroy(ds + i);
    Z *zs = reinterpret_cast<Z *>(rawZ);
    Slots<Z> sz;
    sz.init(zs);
    sz.grow(2);
    sz.make(zs + 2, 1);
    for (int i = 0; i < 3; i++) printf("%d %d %d\n", zs[i].k, zs[i].c.v, zs[i].m);
    P *ps = reinterpret_cast<P *>(rawP);
    Slots<P> sp;
    sp.init(ps);
    sp.grow(1);
    sp.make(ps + 1, 1);
    printf("%d %d %d %d %u\n", ps[0].a, ps[0].b, ps[1].a, ps[1].b, sp.size_);
    return 0;
}
