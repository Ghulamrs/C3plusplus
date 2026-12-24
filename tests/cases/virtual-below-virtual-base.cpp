// [class.virtual]/2: a virtual base beside a second base, neither overridden by the class that names them, both
// overridden below it.
extern "C" int printf(const char *, ...);
struct A { int a; A(); virtual int f() const; };
struct B { int b; B(); virtual int g() const; };
struct V { int v; V(); virtual int w() const; };
A::A() : a(1) {}
int A::f() const { return 10; }
B::B() : b(2) {}
int B::g() const { return 20; }
V::V() : v(3) {}
int V::w() const { return 30; }

struct Y : A, B, virtual V { int y; Y(); };
Y::Y() : y(4) {}
struct Z : Y { int z; Z(); int g() const; int w() const; };
Z::Z() : z(5) {}
int Z::g() const { return 50 + b; }
int Z::w() const { return 60 + v + z; }
struct T : Z { int t; T(); int w() const; };
T::T() : t(6) {}
int T::w() const { return 70 + t; }

int gOf(const B &x) { return x.g(); }
int wOf(const V &x) { return x.w(); }
int gOfY(const Y &x) { return x.g(); }
int wOfY(const Y &x) { return x.w(); }

int main() {
    Y y;
    Z z;
    T t;
    printf("Y %d %d %d %d\n", gOf(y), wOf(y), gOfY(y), wOfY(y));
    printf("Z %d %d %d %d\n", gOf(z), wOf(z), gOfY(z), wOfY(z));
    printf("T %d %d %d %d\n", gOf(t), wOf(t), gOfY(t), wOfY(t));
    printf("direct %d %d %d %d\n", z.g(), z.w(), t.g(), t.w());
    return 0;
}
