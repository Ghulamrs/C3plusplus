// R5-b: a bound class's destructor called by name through the parameter - `p[i].~T()`, `(*p).~T()` and `p->~T()` of a
// class with a destructor of its own, one with a vptr and a plain destructor, and one whose virtual destructor dispatches.
#include <new>
#include "lifetime.h"

struct A { int v; A(int x); ~A(); };
A::A(int x) : v(x) { lfBuilt(this, "A"); }
A::~A() { printf("~A %d\n", v); lfGone(this, "A"); }

struct V { int v; V(int x); virtual int get() const; ~V(); };
V::V(int x) : v(x) { lfBuilt(this, "V"); }
int V::get() const { return v; }
V::~V() { printf("~V %d\n", v); lfGone(this, "V"); }

struct B { int v; B(int x); virtual ~B(); };
B::B(int x) : v(x) { lfBuilt(this, "B"); }
B::~B() { printf("~B %d\n", v); lfGone(this, "B"); }
struct D : B { int w; D(int x); ~D(); };
D::D(int x) : B(x), w(x * 10) { lfBuilt(this, "D"); }
D::~D() { printf("~D %d\n", w); lfGone(this, "D"); }

template <class T> struct Store {
    T *p_;
    int n_;
    void drop() { while (n_ != 0) { n_--; p_[n_].~T(); } }
    void one() { (*p_).~T(); }
    void arrow() { p_->~T(); }
};

int main() {
    lfWatch();
    void *raw[2];
    double ab[3 * sizeof(A) / sizeof(double) + 1];
    A *as = static_cast<A *>(static_cast<void *>(ab));
    for (int i = 0; i < 3; i++) new (&as[i]) A(i + 1);
    Store<A> sa;
    sa.p_ = as; sa.n_ = 3;
    sa.drop();
    new (&as[0]) A(7);
    sa.one();
    new (&as[0]) A(8);
    sa.arrow();
    double vb[sizeof(V) / sizeof(double) + 1];
    V *pv = new (static_cast<void *>(vb)) V(5);
    Store<V> sv;
    sv.p_ = pv; sv.n_ = 1;
    printf("%d\n", pv->get());
    sv.drop();
    double d0[sizeof(D) / sizeof(double) + 1], d1[sizeof(D) / sizeof(double) + 1];
    raw[0] = new (static_cast<void *>(d0)) D(3);
    raw[1] = new (static_cast<void *>(d1)) D(4);
    Store<B> sb;
    sb.p_ = static_cast<B *>(static_cast<D *>(raw[0]));
    sb.n_ = 1;
    sb.drop();
    sb.p_ = static_cast<B *>(static_cast<D *>(raw[1]));
    sb.arrow();
    printf("%d %d %d\n", sa.n_, sv.n_, sb.n_);
    return 0;
}
