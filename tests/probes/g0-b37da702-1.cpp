#include <cstdio>
#include <functional>
#include <string>
#include <utility>
struct K { int v; };
struct Big { long a[4]; };
int size(const std::string &s) { return (int)s.size(); }
void grow(K &k, int n) { k.v += n; }
int twice(const K &k) { return 2 * k.v; }
int &pick(int &a, int &b, bool first) { return first ? a : b; }
const Big &bigger(const Big &x, const Big &y) { return x.a[3] > y.a[3] ? x : y; }
long sumRefs(int &a, const long &b, short &c, const double &d, char &e, const float &f, long long &g, const bool &h) { a++; c++; e++; g++; return a + b + c + (long)d + e + (long)f + g + h; }
int rv(K &&k) { int r = k.v; k.v = -1; return r; }
void swapD(double &a, double &b) { double t = a; a = b; b = t; }
int ptrRef(int *&p, int *const &q) { p = q; return *p; }
template <class R, class... A> struct Held {
    R (*call_)(A...);
    R operator()(A... a) const { return call_(std::forward<A>(a)...); }
    R viaLocal(A... a) const { R (*g)(A...) = call_; return g(std::forward<A>(a)...); }
};
template <class F, class... A> void through(void *p, A &&...a) { (*static_cast<F *>(p))(std::forward<A>(a)...); }
template <class R, class F, class... A> R throughR(F f, A &&...a) { return f(std::forward<A>(a)...); }
int main() {
    K k = {3}; std::string s("four"); int a = 1, b = 2; short c = 3; char e = 'a'; long long g = 1LL << 33; double x = 1.5, y = 2.5;
    Big b1 = {{1, 2, 3, 4}}, b2 = {{5, 6, 7, 8}};
    Held<int, const K &> h = {twice}; Held<int &, int &, int &, bool> hp = {pick}; Held<const Big &, const Big &, const Big &> hb = {bigger};
    Held<long, int &, const long &, short &, const double &, char &, const float &, long long &, const bool &> hs = {sumRefs};
    Held<int, K &&> hr = {rv}; Held<int, int *&, int *const &> hq = {ptrRef};
    void (*gp)(K &, int) = grow; void (*sw)(double &, double &) = swapD;
    through<void (*)(K &, int)>(&gp, k, 5); through<void (*)(double &, double &)>(&sw, x, y);
    hp(a, b, false) = 20; hp.viaLocal(a, b, true) += 5;
    long r1 = hs(a, 7L, c, 2.5, e, 1.5f, g, true), r2 = hs.viaLocal(a, 7L, c, 2.5, e, 1.5f, g, false);
    int *pa = &a, *pb = &b; int r3 = hq(pa, pb), r4 = hr(K{9}), r5 = hr(std::move(k));
    printf("%d %d %d %d %ld %g %g\n", h(K{21}), a, b, k.v, hb(b1, b2).a[0] + hb.viaLocal(b2, b1).a[1], x, y);
    printf("%ld %ld %d %d %d %d %d %lld %d\n", r1 - g, r2 - g, r3, r4, r5, c, e, g - (1LL << 33), pa == pb);
    printf("%d %d\n", throughR<int>(size, s), throughR<int &>(pick, a, b, true));
    std::function<int(const std::string &)> f = size; std::function<void(K &, int)> ee = grow; std::function<int &(int &, int &, bool)> fp = pick;
    ee(k, 1); fp(a, b, false) = 99;
    printf("%d %d %d\n", f(s), k.v, b);
    return 0;
}
