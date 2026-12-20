#include <cstdio>
#include <functional>
#include <utility>
struct K { int v; };
struct Big { int a[5]; };
struct DD { double x, y; };
struct DI { double d; int i; };
struct F3 { float a, b, c; };
struct C1 { char c; };
struct L3 { long a, b, c; };
struct Nest { K k; DD d; };
int kval(K k) { return k.v; }
int bigSum(Big b, int s) { return b.a[0] + b.a[4] + s; }
double dd(DD d, DI e, F3 f) { return d.x + d.y * 10 + e.d * 100 + e.i * 1000 + f.a + f.b + f.c; }
long many(K a, Big b, DD c, DI d, F3 e, C1 f, L3 g, Nest h, int i, double j) { return a.v + b.a[4] + (long)c.y + d.i + (long)e.c + f.c + g.c + h.k.v + (long)h.d.y + i + (long)j; }
K retK(K k, int n) { k.v += n; return k; }
Big retBig(Big b, K k) { b.a[0] += k.v; return b; }
DD retDD(DD d) { d.x += 1; d.y *= 2; return d; }
void modify(K k, Big b, int &out) { k.v = 100; b.a[0] = 100; out += k.v + b.a[0]; }
template <class R, class... A> struct Held {
    R (*call_)(A...);
    R operator()(A... a) const { return call_(a...); }
};
template <class F, class... A> int through(void *p, A &&...a) { return (*static_cast<F *>(p))(std::forward<A>(a)...); }
template <class T> struct Box {
    int (*f)(T);
    int run(T t) const { return f(t); }
    int local(T t) const { int (*g)(T) = f; return g(t) + g(t); }
    template <class U> U conv(U (*h)(T, U), T t, U u) const { return h(t, u); }
};
template <class T, class R> R viaParam(R (*f)(T), T t) { return f(t); }
int main() {
    K k = {7}; Big g = {{1, 2, 3, 4, 5}}; DD d = {1.5, 2.5}; DI e = {3.5, 4}; F3 f = {0.25f, 0.5f, 0.125f}; C1 c = {'c'}; L3 l = {1, 2, 3}; Nest n = {{8}, {9.5, 10.5}};
    Held<int, K> h = {kval}; Held<int, Big, int> hb = {bigSum}; Held<double, DD, DI, F3> hd = {dd};
    Held<long, K, Big, DD, DI, F3, C1, L3, Nest, int, double> hm = {many};
    Held<K, K, int> rk = {retK}; Held<Big, Big, K> rb = {retBig}; Held<DD, DD> rd = {retDD}; Held<void, K, Big, int &> hv = {modify};
    int (*fp)(K) = kval; Box<K> b = {kval}; int out = 1;
    hv(k, g, out);
    printf("%d %d %g %ld %d %d %g %g\n", h(k), hb(g, 10), hd(d, e, f), hm(k, g, d, e, f, c, l, n, 11, 12.5), rk(k, 5).v, rb(g, k).a[0], rd(d).x, rd(d).y);
    printf("%d %d %d %d %d %g %d %d %d\n", through<int (*)(K)>(&fp, k), b.run(k), b.local(k), b.conv(bigSum == 0 ? 0 : (int (*)(K, int))0 == 0 ? +[](K a, int u) { return a.v * u; } : 0, k, 3), viaParam(kval, k), viaParam(retDD, d).y, out, k.v, g.a[0]);
    std::function<int(K)> fk = kval; std::function<long(K, Big, DD, DI, F3, C1, L3, Nest, int, double)> fm = many; std::function<DD(DD)> fd = retDD; std::function<Big(Big, K)> fb = retBig;
    printf("%d %ld %g %d\n", fk(k), fm(k, g, d, e, f, c, l, n, 1, 2.5), fd(d).y, fb(g, k).a[0]);
    return 0;
}
