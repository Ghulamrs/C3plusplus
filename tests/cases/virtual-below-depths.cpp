// [class.virtual]/2: a virtual of a second or a third base, overridden one, two and three classes below the class
// that brought the base in, and at two depths; a base reached twice without `virtual`; a function returning its own third base.
extern "C" int printf(const char *, ...);
struct A { int a; A(); virtual int f() const; };
struct B { int b; B(); virtual int g() const; virtual int h(int x) const; };
struct C { int c; C(); virtual int k() const; virtual C *self(); };
A::A() : a(1) {}
int A::f() const { return 10; }
B::B() : b(2) {}
int B::g() const { return 20; }
int B::h(int x) const { return 200 + x; }
C::C() : c(3) {}
int C::k() const { return 30; }
C *C::self() { return this; }

struct D : A, B, C { int d; D(); };
D::D() : d(4) {}
struct E : D { int e; E(); int g() const; };
E::E() : e(5) {}
int E::g() const { return 50 + b; }
struct F : E { int f2; F(); int k() const; C *self(); };
F::F() : f2(6) {}
int F::k() const { return 60 + c; }
C *F::self() { return this; }
struct G : F { int g2; G(); int h(int x) const; int g() const; };
G::G() : g2(7) {}
int G::h(int x) const { return 700 + x + b; }
int G::g() const { return 70 + g2; }

struct R { int r; R(); virtual int who() const; };
R::R() : r(8) {}
int R::who() const { return 80; }
struct L1 : R { int l1; L1(); };
L1::L1() : l1(9) {}
struct L2 : R { int l2; L2(); };
L2::L2() : l2(10) {}
struct J : A, L1, L2 { int j; J(); };
J::J() : j(11) {}
struct K : J { int k2; K(); int who() const; };
K::K() : k2(12) {}
int K::who() const { return 90 + k2; }

int gOfB(const B &x) { return x.g(); }
int hOfB(const B &x) { return x.h(1); }
int kOfC(const C &x) { return x.k(); }
int gOfD(const D &x) { return x.g(); }
int hOfD(const D &x) { return x.h(2); }
int kOfD(const D &x) { return x.k(); }
int gOfE(const E &x) { return x.g(); }
int kOfE(const E &x) { return x.k(); }
int hOfF(const F &x) { return x.h(3); }
int whoOf(const R &x) { return x.who(); }

int main() {
    D d;
    E e;
    F f;
    G g;
    printf("D %d %d %d %d %d %d\n", gOfB(d), hOfB(d), kOfC(d), gOfD(d), hOfD(d), kOfD(d));
    printf("E %d %d %d %d %d %d %d %d\n", gOfB(e), hOfB(e), kOfC(e), gOfD(e), hOfD(e), kOfD(e), gOfE(e), kOfE(e));
    printf("F %d %d %d %d %d %d %d %d %d\n", gOfB(f), hOfB(f), kOfC(f), gOfD(f), hOfD(f), kOfD(f), gOfE(f), kOfE(f), hOfF(f));
    printf("G %d %d %d %d %d %d %d %d %d\n", gOfB(g), hOfB(g), kOfC(g), gOfD(g), hOfD(g), kOfD(g), gOfE(g), kOfE(g), hOfF(g));
    printf("direct %d %d %d %d %d\n", e.g(), f.k(), g.h(4), g.g(), g.f());

    C *pc = &g;
    C *viaC = pc->self();
    C *viaF = static_cast<F *>(&g)->self();
    printf("self %d %d %d %d\n", viaC == pc, viaF == pc, viaC->c, viaF->c);
    C *plain = &d;
    printf("self base %d\n", plain->self() == plain);

    K k;
    const L1 &left = k;
    const L2 &right = k;
    J j;
    const L1 &jl = j;
    printf("twice %d %d %d %d %d\n", whoOf(left), whoOf(right), k.L1::r + k.L2::r, whoOf(jl), left.who());
    return 0;
}
