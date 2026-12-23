// A name two bases declare: hidden by the class's own or a local, one type in both, one base reached twice, a virtual base's.
extern "C" int printf(const char *, ...);
struct A { enum { k = 1 }; typedef int T; static const int s = 1; };
struct B { enum { k = 2 }; typedef long T; static const int s = 2; };
struct D : A, B { typedef A::T T; enum { k = A::k }; static int v; int f() { T t = k; return (int)t + (sizeof(T) == sizeof(int)); } };
int D::v = k;
struct N : A, B { enum { k = 9 }; typedef char T; int f() { return k + sizeof(T); } int g() { return A::k + B::k; } };
struct L : A { }; struct M : A { };
struct VL : virtual A { enum { k = 5 }; }; struct VM : virtual A { };
struct VD : VL, VM { int f() { return k; } };
struct VA : virtual A { }; struct VB : virtual A { };
struct VV : VA, VB { int f() { T t = k; return t + s; } };
struct Dia : L, M { int f() { T t = k; return t + s; } };
struct SA { typedef int T; }; struct SB { typedef int T; };
struct Same : SA, SB { int f() { T t = 4; return t; } };
template <class X> struct U : A, B { static int v; int f() { return A::k + B::k; } };
template <class X> int U<X>::v = B::k;
template <class X> struct Box { X x; typedef X T; };
struct Two : Box<int>, Box<long> { Box<char> c; int f() { c.x = 3; Box<int>::T t = c.x; return t; } };
struct Local : A, B { int f() { enum { k = 11 }; typedef int T; T t = k; return t; } int g(int k) { return k; } };
template <class X> struct Dep : A, X { int f() { return k; } };
int main() { D d; N n; Dia i; VD v; VV vv; Same s; Two t; U<int> u; Local l; Dep<B> dep;
    printf("%d %d %d %d %d %d %d\n", d.f(), D::v, n.f(), n.g(), i.f(), v.f(), vv.f());
    printf("%d %d %d %d %d %d %d\n", U<int>::v, u.f(), s.f(), t.f(), l.f(), l.g(12), dep.f()); return 0; }
