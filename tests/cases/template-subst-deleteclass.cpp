// R5-i: a class template's member that `delete`s its T where T is a class - made under the binding: a destructor called
// by symbol then the global operator delete, a virtual one through its deleting slot (a derived object through its base),
// a class with constructors and no destructor, one with neither, and a null pointer; the ledger balances.
#include <new>
#include "lifetime.h"

struct A { int v; A(int x); ~A(); };
A::A(int x) : v(x) { lfBuilt(this, "A"); }
A::~A() { printf("~A %d\n", v); lfGone(this, "A"); }

struct B { int v; B(int x); virtual ~B(); };
B::B(int x) : v(x) { lfBuilt(this, "B"); }
B::~B() { printf("~B %d\n", v); lfGone(this, "B"); }

struct D : B { int w; D(int x, int y); ~D(); };
D::D(int x, int y) : B(x), w(y) { lfBuilt(this, "D"); }
D::~D() { printf("~D %d\n", w); lfGone(this, "D"); }

struct C { int v; C(int x); };
C::C(int x) : v(x) {}

struct P { int v, w; };

template <class T> struct Box {
    void drop(T *p) { delete p; }
    int dropTwice(T *p, T *q) { delete p; delete q; return 2; }
};

int main() {
    lfWatch();
    Box<A> ba;
    ba.drop(new A(1));
    printf("%d\n", ba.dropTwice(new A(2), 0));
    ba.drop(0);
    Box<B> bb;
    bb.drop(new B(3));
    bb.drop(new D(4, 5));
    printf("%d\n", bb.dropTwice(new D(6, 7), new B(8)));
    Box<D> bd;
    bd.drop(new D(9, 10));
    Box<const A> bc;
    bc.drop(new A(11));
    Box<C> bk;
    C *c = new C(12);
    printf("%d\n", c->v);
    bk.drop(c);
    Box<P> bp;
    P *p = new P();
    p->v = 13, p->w = 14;
    printf("%d\n", p->v + p->w);
    bp.drop(p);
    return 0;
}
