// A name in an unnamed namespace of a nested namespace hides the outer namespace's, [namespace.unnamed]/1.
extern "C" int printf(const char *, ...);
int pick(int) { return 1; }
template <class T> int tpl(T) { return 1; }
namespace n {
int pick(int) { return 2; }
int only(int) { return 2; }
int v = 2;
struct S { static int id() { return 2; } };
enum E { K = 2 };
template <class T> int tpl(T) { return 2; }
typedef int Num;
namespace in {
namespace {
int pick(int) { return 3; }
int v = 3;
struct S { static int id() { return 3; } };
enum E { K = 3 };
template <class T> int tpl(T) { return 3; }
typedef char Num;
}
int f() { return pick(0); }
int g() { return v; }
int s() { return S::id(); }
int k() { return K; }
int t() { return tpl(0); }
int m() { return (int)sizeof(Num); }
int o() { return only(0); }
int a() { int (*p)(int) = &pick; return p(0); }
int q() { return in::pick(0); }
struct C { int h() { return pick(0) * 10 + v; } };
namespace deep { int f() { return pick(0) * 10 + v; } }
}
int f() { return pick(0) * 10 + v; }
}
int main() {
    printf("fn %d\n", n::in::f());
    printf("var %d\n", n::in::g());
    printf("struct %d\n", n::in::s());
    printf("enumerator %d\n", n::in::k());
    printf("fn template %d\n", n::in::t());
    printf("typedef %d\n", n::in::m());
    printf("outer only %d\n", n::in::o());
    printf("address %d\n", n::in::a());
    printf("qualified %d\n", n::in::q());
    n::in::C c;
    printf("member %d\n", c.h());
    printf("deeper %d\n", n::in::deep::f());
    printf("outside %d\n", n::f());
    return 0;
}
