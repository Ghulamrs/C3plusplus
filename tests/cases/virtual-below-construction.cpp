// [class.cdtor]/4: in a constructor or a destructor of the middle class the final overrider is the middle class's,
// not the lowest's - through the second base as well; and a delete through the second base, the ledger clean.
#include "lifetime.h"
struct A { int a; A(); virtual int f() const; };
struct B { int b; B(); virtual ~B(); virtual int g() const; };
A::A() : a(1) {}
int A::f() const { return 10; }
B::B() : b(2) { lfBuilt(this, "B"); }
B::~B() { lfGone(this, "B"); printf("~B %d\n", g()); }
int B::g() const { return 20; }
int through(const B &x) { return x.g(); }

struct D : A, B { int d; D(); };
D::D() : d(4) {}
struct M : D { int m; M(); ~M(); int g() const; };
M::M() : m(5) { lfBuilt(this, "M"); printf("M() %d %d\n", g(), through(*this)); }
M::~M() { lfGone(this, "M"); printf("~M %d %d\n", g(), through(*this)); }
int M::g() const { return 50; }
struct N : M { int n; N(); ~N(); int g() const; };
N::N() : n(6) { lfBuilt(this, "N"); printf("N() %d %d\n", g(), through(*this)); }
N::~N() { lfGone(this, "N"); printf("~N %d %d\n", g(), through(*this)); }
int N::g() const { return 60; }
struct O : N { int o; O(); };
O::O() : o(7) {}

int main() {
    lfWatch();
    {
        N n;
        printf("N %d\n", through(n));
    }
    B *p = new N;
    printf("heap %d\n", p->g());
    delete p;
    B *q = new O;
    printf("heap %d\n", q->g());
    delete q;
    D *r = new M;
    printf("heap %d\n", r->g());
    delete r;
    return 0;
}
