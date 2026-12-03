// R5-i step 4: `new (a) T(v)` of a class in a class template's members, the address typed dependent by the read: made under
// the binding - D (a destructor) and C (constructors only) by the copy constructor chosen from v, P (neither) by v's bytes;
// the ledger balances. The placement pair is declared here, as <new> has it.
#include "lifetime.h"

inline void *operator new(decltype(sizeof 0), void *where) throw() { return where; }

struct D { int v; D(int x); D(const D &o); ~D(); };
D::D(int x) : v(x) { lfBuilt(this, "D"); }
D::D(const D &o) : v(o.v + 100) { lfBuilt(this, "D"); }
D::~D() { lfGone(this, "D"); }

struct C { int v; C(int x); C(const C &o); };
C::C(int x) : v(x) {}
C::C(const C &o) : v(o.v * 2) {}

struct P { int a, b; };

template <class T> struct Slots {
    T *items_;
    unsigned size_;
    void init(T *store) { items_ = store; size_ = 0; }
    void push(const T &v) { new (items_ + size_) T(v); size_++; }
    void fill(T *at, int n, const T &v) { for (int i = 0; i < n; i++) new (at + i) T(v); }
    void destroy(T *p) { p->~T(); }
};

double rawD[4], rawC[4], rawP[4];

int main() {
    lfWatch();
    D *ds = reinterpret_cast<D *>(rawD);
    Slots<D> sd;
    sd.init(ds);
    sd.push(D(5));
    sd.fill(ds + 1, 2, D(6));
    printf("%d %d %d %u\n", ds[0].v, ds[1].v, ds[2].v, sd.size_);
    for (int i = 0; i < 3; i++) sd.destroy(ds + i);
    C *cs = reinterpret_cast<C *>(rawC);
    Slots<C> sc;
    sc.init(cs);
    C three(3);
    sc.push(three);
    sc.fill(cs + 1, 2, C(7));
    printf("%d %d %d\n", cs[0].v, cs[1].v, cs[2].v);
    P *ps = reinterpret_cast<P *>(rawP);
    Slots<P> sp;
    sp.init(ps);
    P one = { 1, 2 };
    sp.push(one);
    printf("%d %d %u\n", ps[0].a, ps[0].b, sp.size_);
    return 0;
}
