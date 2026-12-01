// [temp.dep.candidate], [basic.lookup.qual]: `lib::f(t)` with a type-dependent argument - the functions the qualified name finds
// at the definition, ranked at the instantiation over the bound argument types; no ADL is added to a qualified name.
#include <cstdio>
namespace lib {
struct Box { int w, h; };
int twice(int x) { return 2 * x; }
int show(int) { return 1; }
int show(double) { return 2; }
int show(long long) { return 3; }
void bump(int &x) { x += 10; }
int area(const Box &b) { return b.w * b.h; }
}
int glob(int x) { return x + 100; }
namespace wrap { using ::glob; }
template <class T> int wrapped(T t) { return wrap::glob(t); }
template <class T> int one(T t) { return lib::twice(t); }
template <class T> int overloaded(T t) { return lib::show(t) * 10 + ::lib::show(t); }
template <class T> T bumped(T t) { lib::bump(t); return t; }
template <class T> int measured(T b) { return lib::area(b); }
int main() {
    lib::Box b;
    b.w = 3, b.h = 4;
    std::printf("%d %d\n", one(5), one('a'));
    std::printf("%d %d %d %d\n", overloaded(1), overloaded(2.5), overloaded('c'), overloaded(7LL));
    std::printf("%d %d\n", bumped(1), measured(b));
    std::printf("%d\n", wrapped(5));
    return 0;
}
