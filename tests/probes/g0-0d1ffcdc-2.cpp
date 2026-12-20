#include <cstdio>
#include <functional>
#include <utility>
int copies = 0, moves = 0;
struct Cls { int v; Cls(int x) : v(x) {} Cls(const Cls &o) : v(o.v) { copies++; } Cls(Cls &&o) : v(o.v) { moves++; o.v = -1; } };
struct Ret { int a, b, c; };
struct Fn {
    int base;
    Ret operator()(int x, int y) const { Ret r = {x, y, base}; return r; }
    int operator()(const Cls &c) const { return c.v + base; }
    int operator()(Cls &&c) const { return c.v + base + 100; }
    int operator()(int &x) { return ++x + base; }
    int operator()(const int &x) const { return x + base + 1000; }
    double operator()(double d) const { return d / 2; }
};
template <class F, class... A> struct Obj {
    template <class R> static R call(void *p, A... a) { return (*static_cast<F *>(p))(std::forward<A>(a)...); }
    static int sum(void *p, A... a) { Ret r = (*static_cast<F *>(p))(std::forward<A>(a)...); return r.a + r.b * 10 + r.c * 100; }
};
template <class... A> struct Tuple2 { static int n(A... a) { int arr[] = {0, ((void)a, 1)...}; return (int)(sizeof(arr) / sizeof(int)) - 1; } };
int main() {
    Fn f = {5}; const Fn cf = {7};
    Cls c(1); int i = 10; const int ci = 20;
    int r1 = Obj<Fn, const Cls &>::call<int>(&f, c), r2 = Obj<Fn, Cls &&>::call<int>(&f, Cls(2)), r3 = Obj<Fn, Cls &&>::call<int>(&f, std::move(c));
    int r4 = Obj<Fn, int &>::call<int>(&f, i), r5 = Obj<Fn, const int &>::call<int>(&f, ci), r6 = Obj<const Fn, int &>::call<int>(const_cast<Fn *>(&cf), i);
    double r7 = Obj<Fn, double>::call<double>(&f, 9.0);
    int r8 = Obj<Fn, int, int>::sum(&f, 3, 4), r9 = Obj<Fn, Cls>::call<int>(&f, Cls(6));
    printf("%d %d %d %d %d %d %g %d %d\n", r1, r2, r3, r4, r5, r6, r7, r8, r9);
    printf("%d %d %d %d %d\n", i, c.v, copies, Tuple2<>::n(), Tuple2<int, char, double>::n(1, 'a', 2.0));
    std::function<int(int, int)> add = [](int a, int b) { return a + b; };
    std::function<double(double)> half = f;
    std::function<int()> k = [&i]() { return i * 2; };
    printf("%d %g %d\n", add(3, 4), half(5.0), k());
    return 0;
}
