// [class.abstract]/2: a pure virtual of a second or a virtual base is settled by an override anywhere on the way
// down - below the class that brought the base in, in a sibling over the same virtual base, or pure and then defined.
extern "C" int printf(const char *, ...);
struct A { int a; A(); virtual int f() const; };
struct B { int b; B(); virtual int g() const = 0; virtual int h() const = 0; };
A::A() : a(1) {}
int A::f() const { return 10; }
B::B() : b(2) {}
struct D : A, B { int d; D(); int h() const = 0; };
D::D() : d(4) {}
struct E : D { int e; E(); int g() const; };
E::E() : e(5) {}
int E::g() const { return 50; }
struct F : E { int f2; F(); int h() const; };
F::F() : f2(6) {}
int F::h() const { return 60; }

struct P { int p; P(); virtual int who() const = 0; };
P::P() : p(7) {}
struct Q : virtual P { int q; Q(); };
Q::Q() : q(8) {}
struct L : virtual P { int l; L(); int who() const; };
L::L() : l(9) {}
int L::who() const { return 90 + p; }
struct X : A, Q, L { int x; X(); };
X::X() : x(10) {}
struct M : B { int m; M(); int g() const; int h() const; };
M::M() : m(11) {}
int M::g() const { return 110; }
int M::h() const { return 111; }
struct Y : A, M { int y; Y(); };
Y::Y() : y(12) {}

int sum(const B &r) { return r.g() + r.h(); }
int whoOf(const P &r) { return r.who(); }

int main() {
    F f;
    X x;
    Y y;
    printf("%d %d %d\n", sum(f), whoOf(x), sum(y));
    return 0;
}
