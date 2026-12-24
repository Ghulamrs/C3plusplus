// Refused though valid, both modes: `&D::g` where g is a member of D's second base - "'D' has no member called 'g'".
// The pointer's type is `int (B::*)() const` ([expr.unary.op]/3). cx-mend9.
extern "C" int printf(const char *, ...);
struct A { int a; A(); virtual int f() const; };
struct B { int b; B(); virtual int g() const; };
A::A() : a(1) {}
int A::f() const { return 10; }
B::B() : b(2) {}
int B::g() const { return 20 + b; }
struct D : A, B { int d; D(); };
D::D() : d(4) {}
int callD(const D *x, int (D::*pm)() const) { return (x->*pm)(); }
int main() {
    D d;
    printf("%d\n", callD(&d, &D::g));
    return 0;
}
