#include <cstdio>
template <bool B, class T = void> struct EnIf {};
template <class T> struct EnIf<true, T> { typedef T type; };
template <class A, class B> struct Same { enum { value = 0 }; };
template <class A> struct Same<A, A> { enum { value = 1 }; };
template <class F, class Fn> struct Callable { enum { value = !Same<F, Fn>::value }; };
template <class T> struct Box {
    int v;
    Box() : v(0) {}
    template <class F, class = typename EnIf<Callable<F, Box<T> >::value>::type> Box(F f) : v(f(1)) {}
};
template <class Sig> struct Fun;
template <class R, class... Args> struct Fun<R(Args...)> {
    int v;
    Fun() : v(0) {}
    template <class F, class = typename EnIf<Callable<F, Fun<R(Args...)> >::value>::type> Fun(F f) : v(f(2)) {}
};
template <class R, class A> struct Fun1;
template <class R, class A> struct Fun1 {
    int v;
    template <class F, class = typename EnIf<Callable<F, Fun1<R, A> >::value>::type> Fun1(F f) : v(f(3)) {}
};
int dbl(int x) { return 2 * x; }
int main() {
    int k = 10;
    Box<int> a = [k](int x) { return x + k; };
    Fun<int(int)> b = [k](int x) { return x + k; };
    Fun1<int, int> c = [k](int x) { return x + k; };
    Box<int> d(dbl);
    Fun<int(int)> e(dbl);
    std::printf("%d %d %d %d %d\n", a.v, b.v, c.v, d.v, e.v);
    return 0;
}
