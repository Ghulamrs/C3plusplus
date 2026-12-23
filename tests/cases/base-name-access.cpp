// A base's types and enumerators named in a body and a static definition: protected, public, a friend's, nested, hidden.
extern "C" int printf(const char *, ...);
class P { protected: enum { k = 3 }; typedef int T; static const int s = 4; public: enum { u = 5 }; typedef long U; };
struct D : P { static int v; static int w; int f() { T t = k; U x = u; return t + (int)x + s; } int a[k]; T g(T t); };
int D::v = k;
int D::w = sizeof(T) + u;
D::T D::g(T t) { return t + k; }
template <class X> struct E : P { static int v; int f() { T t = k; return t; } };
template <class X> int E<X>::v = k + (T)1;
class Q { enum { k = 6 }; typedef int T; friend struct R; friend int peek(); public: static int h(); struct In2; int own() { T t = k; return t; } };
struct R : Q { static int v; T g(T); int f() { T t = k; return t; } };
int R::v = k;
Q::In2 *none();
struct Q::In2 : Q { int f() { T t = k; return t; } };
R::T R::g(T t) { return t + k; }
int peek() { return Q::k + sizeof(Q::T); }
int Q::h() { struct L : Q { int f() { T t = k; return t; } }; L l; return l.f(); }
class V { enum { k = 7 }; typedef int T; };
enum { k = 70 };
typedef long T;
struct W : V { int f() { ::T t = ::k; return (int)t; } };
class Y { typedef int T; enum { k = 8 }; public: struct Z { int f() { T t = k; return t; } }; T g(); };
Y::T Y::g() { return k; }
template <class X> struct Hold { private: typedef X T; enum { k = 2 }; public: int f() { T t = k; return (int)t; } };


class Box1 { typedef int T; enum { k = 1 }; T v; public: Box1() : v(k) { } int get() { return v; } };
struct Hides : Box1 { typedef char T; enum { k = 9 }; int f() { T t = k; return t; } };
struct Mem : Box1 { static int k; int f() { k = 5; return k; } }; int Mem::k;
struct Para : Box1 { int f(int k) { int T = 2; return T + k; } };
int main() {
    D d; E<int> e; R r; Q::In2 q; W w; Y::Z z; Y y; Q own; Hold<int> hi; Hides hd; Mem m; Para p;
    printf("%d %d %d %d %d\n", d.f(), D::v, D::w == (int)sizeof(int) + 5, d.g(1), (int)(sizeof d.a / sizeof(int)));
    printf("%d %d\n", E<int>::v, e.f());
    printf("%d %d %d %d %d %d %d\n", r.f(), R::v, r.g(1), q.f(), peek() - (int)sizeof(int), Q::h(), own.own());
    printf("%d %d %d\n", w.f(), z.f(), (int)y.g());
    printf("%d %d %d %d\n", hi.f(), hd.f(), m.f(), p.f(1));
    return 0;
}
