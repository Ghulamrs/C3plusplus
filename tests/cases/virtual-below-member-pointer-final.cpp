// [class.virtual]/2: a pointer to a virtual member function called through the second base reaches the override
// made below; and a `final` override or class below, whose calls an optimizer may bind.
extern "C" int printf(const char *, ...);
struct A { int a; A(); virtual int f() const; };
struct B { int b; B(); virtual int g() const; virtual int h() const; };
A::A() : a(1) {}
int A::f() const { return 10; }
B::B() : b(2) {}
int B::g() const { return 20; }
int B::h() const { return 25; }
struct D : A, B { int d; D(); };
D::D() : d(4) {}
struct E : D { int e; E(); int g() const; };
E::E() : e(5) {}
int E::g() const { return 50 + e; }
struct H : D { int x; H(); int g() const final; };
H::H() : x(6) {}
int H::g() const { return 60 + x; }
struct I final : H { int i; I(); int h() const; };
I::I() : i(7) {}
int I::h() const { return 70 + i; }

int call(const B &x, int (B::*pm)() const) { return (x.*pm)(); }
int gOfH(const H &x) { return x.g(); }
int hOfI(const I &x) { return x.h() + x.g(); }
int gOf(const B &x) { return x.g() + x.h(); }

int main() {
    D d;
    E e;
    H h;
    I i;
    printf("%d %d %d %d\n", call(d, &B::g), call(e, &B::g), call(h, &B::g), call(i, &B::h));
    int (E::*pe)() const = &E::g;
    int (I::*pi)() const = &I::h;
    printf("%d %d\n", (e.*pe)(), (i.*pi)());
    printf("%d %d %d %d %d\n", gOfH(h), gOfH(i), hOfI(i), gOf(h), gOf(i));
    printf("%d %d %d\n", h.g(), i.g(), i.h());
    return 0;
}
