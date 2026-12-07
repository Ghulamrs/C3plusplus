// R5 step 31c: <vector>'s grow - `new (fresh + i) T(mv(items_[i]))` over a loop, the old elements destroyed - made on the
// Microsoft ABI too (the guard's int laid, no exception pointer): D by its move constructor, C by its copy, P by its bytes;
// a local move template, not <utility>, so the Windows box's clang answers it. The ledger balances.
#include "lifetime.h"
#include <cstdlib>

inline void *operator new(decltype(sizeof 0), void *where) throw() { return where; }
template <class T> T &&mv(T &x) { return static_cast<T &&>(x); }

struct D { int v; D(int x); D(const D &o); D(D &&o); ~D(); };
D::D(int x) : v(x) { lfBuilt(this, "D"); }
D::D(const D &o) : v(o.v + 100) { lfBuilt(this, "D"); }
D::D(D &&o) : v(o.v + 1000) { lfBuilt(this, "D"); }
D::~D() { lfGone(this, "D"); }

struct C { int v; C(int x); C(const C &o); };
C::C(int x) : v(x) {}
C::C(const C &o) : v(o.v * 2) {}

struct P { int a, b; };

template <class T> struct Buf {
    T *items_;
    unsigned size_, cap_;
    void init() { items_ = 0; size_ = 0; cap_ = 0; }
    void grow(unsigned want) {
        T *fresh = (T *)std::malloc(want * sizeof(T));
        for (unsigned i = 0; i < size_; i++) new (fresh + i) T(mv(items_[i]));
        for (unsigned i = 0; i < size_; i++) items_[i].~T();
        std::free(items_);
        items_ = fresh;
        cap_ = want;
    }
    void add(T &v) {
        if (size_ == cap_) grow(cap_ == 0 ? 1 : cap_ * 2);
        new (items_ + size_) T(mv(v));
        size_++;
    }
    void clear() {
        for (unsigned i = 0; i < size_; i++) items_[i].~T();
        std::free(items_);
    }
};

int main() {
    lfWatch();
    {
        Buf<D> bd;
        bd.init();
        D d1(1), d2(2), d3(3);
        bd.add(d1);
        bd.add(d2);
        bd.add(d3);
        printf("%d %d %d %u\n", bd.items_[0].v, bd.items_[1].v, bd.items_[2].v, bd.cap_);
        bd.clear();
    }
    Buf<C> bc;
    bc.init();
    C c1(1), c2(2);
    bc.add(c1);
    bc.add(c2);
    printf("%d %d\n", bc.items_[0].v, bc.items_[1].v);
    bc.clear();
    Buf<P> bp;
    bp.init();
    P p1 = { 1, 2 }, p2 = { 3, 4 };
    bp.add(p1);
    bp.add(p2);
    printf("%d %d %u\n", bp.items_[1].a, bp.items_[0].b, bp.size_);
    bp.clear();
    return 0;
}
