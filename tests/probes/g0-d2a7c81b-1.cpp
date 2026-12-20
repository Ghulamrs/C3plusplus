#include <cstdio>
template <class T> struct Less { bool operator()(const T &a, const T &b) const { return a < b; } };
template <class T> struct Zeroed { T v; int pad[3]; T *p; int sum() const { return (int)v + pad[0] + pad[1] + pad[2] + (p == 0 ? 100 : 0); } };
template <class T> struct WithBase : Zeroed<T> { char c; };
template <class T> struct Init { T v; Init() : v(7) {} int get() const { return (int)v; } };
template <class T> struct Ctor { T v; Ctor() : v(9) {} int get() const { return (int)v; } };
template <class T> struct HasCtorMember { Ctor<T> m; int extra; int get() const { return m.get() + extra; } };
struct PlainNT { int a; double b; int get() const { return a + (int)b; } };
template <class T> struct Empty {};
template <class C, class T> bool use(C c, T a, T b) { return c(a, b); }
template <class C> int byRef(const C &c) { return c.sum(); }
template <class C> int byVal(C c) { c.v += 1; return c.sum(); }
template <class C> int byRR(C &&c) { return c.sum(); }
template <class T> int go(T a, T b) {
    int r = use(Less<T>(), a, b) + Less<T>()(b, a) * 2;
    r += byRef(Zeroed<T>()) * 10 + byVal(Zeroed<T>()) * 10000 + byRR(Zeroed<T>());
    r += byRef(WithBase<T>()) + Zeroed<T>().sum() + (int)Zeroed<T>().v;
    return r;
}
template <class T> int built() { return Init<T>().get() + Ctor<T>().get() * 10 + HasCtorMember<T>().get() * 100 + PlainNT().get() * 1000; }
int main() {
    printf("%d %d %d %d\n", go(1, 2), go(2.5, 1.5), go('a', 'a'), go(5LL, 9LL));
    printf("%d %d %d\n", built<int>(), built<double>(), built<char>());
    return 0;
}
