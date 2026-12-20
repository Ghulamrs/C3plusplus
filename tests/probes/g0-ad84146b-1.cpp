#include <cstdio>
enum class E { a = 0, b = 5 };
enum P { p0, p1 };
struct B { int v; explicit operator bool() const { return v != 0; } };
struct N { int v; bool operator!() const { return v == 7; } };
struct H { E e; int *q; };
template <class T> int f(T w) { return !w; }
template <class T> int g(T w) { int n = 0; while (!w) { n++; break; } return n; }
template <class T> int h(T w) { return !(w == E::a) ? 3 : 4; }
template <class T> int k(const T &t) { return (!t.q ? 10 : 20) + (!(t.e != E::b) ? 1 : 2); }
template <class T> struct W {
    T t;
    template <class U> int both(U u) const { return (!t ? 1 : 0) + (!u ? 2 : 0) + (!!t ? 4 : 0); }
};
int main() {
    B b0 = {0}, b1 = {1};
    N n7 = {7}, n8 = {8};
    int x = 0;
    H hh = {E::b, &x}, h0 = {E::a, 0};
    printf("%d %d %d %d %d %d\n", f(b0), f(b1), f(n7), f(n8), f(p0), f(p1));
    printf("%d %d %d %d %d\n", g(b0), g(b1), g(n7), g(&x), g((int *)0));
    printf("%d %d %d %d\n", h(E::a), h(E::b), k(hh), k(h0));
    W<B> w = {b1};
    W<int> wi = {0};
    printf("%d %d %d %d\n", w.both(0), w.both(b0), wi.both(1.5), wi.both(p0));
    return 0;
}
