#include <cstdio>
#include <functional>
#include <string>
#include <utility>
struct Id { int v; };
struct Pt { int x, y; long z; };
struct DD { double a, b; };
struct Huge { long a[9]; };
struct Sink {
    int total;
    int take(Id i) { total += i.v; i.v = 0; return total; }
    long both(Pt p, Id i) const { return p.x + p.y + p.z + i.v; }
    double mixd(DD d, Id i, Huge h, Pt p) const { return d.a + d.b * 2 + i.v + h.a[8] + p.z; }
    Pt back(Pt p, DD d) const { p.x += (int)d.a; p.z += total; return p; }
    static int st(Id a, Id b) { return a.v - b.v; }
    virtual int vt(Id a, Pt p) const { return a.v * p.y; }
};
struct Sink2 : Sink { int vt(Id a, Pt p) const { return a.v + p.y + 1000; } };
template <class S, class T> int feed(S &s, T t) { return s.take(t); }
template <class S, class P, class T> long pair2(const S &s, P p, T t) { return s.both(p, t); }
template <class S, class D, class I, class H, class P> double four(const S &s, D d, I i, H h, P p) { return s.mixd(d, i, h, p); }
template <class S, class P, class D> long ret(const S &s, P p, D d) { return s.back(p, d).x + s.back(p, d).z; }
template <class S, class T> int stat(const S &, T a, T b) { return S::st(a, b) + S::st(b, a) * 10; }
template <class S, class T, class P> int virt(const S &s, T a, P p) { return s.vt(a, p); }
template <class S, class T> int moved(S &s, T t) { return s.take(std::move(t)) + s.take(static_cast<T &&>(t)); }
template <class S, class T> int viaPtr(S *s, const T *t) { return s->take(*t) + s->take(t[1]); }
template <class F, class... A> long relay(const F &f, A &&...a) { return f(std::forward<A>(a)...); }
int main() {
    int base = 1;
    std::function<int(Id)> a = [&](Id i) { i.v += base; return i.v; };
    std::function<long(Pt, Id)> c = [](Pt p, Id i) { return p.x + p.y + p.z + i.v; };
    std::function<double(DD, Huge, Id)> e = [](DD d, Huge h, Id i) { return d.a * d.b + h.a[0] + h.a[8] + i.v; };
    std::function<Pt(Pt)> r = [](Pt p) { p.x = -p.x; return p; };
    std::string s("abcd"); Id i = {5}; Id two[2] = {{6}, {7}}; Pt p = {1, 2, 3}; DD d = {1.5, 2.5}; Huge h = {{1, 2, 3, 4, 5, 6, 7, 8, 9}}; Sink k; k.total = 0; Sink2 k2; k2.total = 0;
    int f1 = feed(k, i), f2 = feed(k, i), f3 = moved(k, i), f4 = viaPtr(&k, two);
    printf("%d %ld %g %d %d %d %d %d\n", a(i), c(p, i), e(d, h, i), r(p).x, f1, f2, f3, f4);
    printf("%ld %g %ld %d %d %d %ld %d %d\n", pair2(k, p, i), four(k, d, i, h, p), ret(k, p, d), stat(k, i, two[1]), virt(k, i, p), virt<Sink>(k2, i, p),
           relay([](Pt q, Id j) { return q.z * j.v; }, p, i), i.v, p.x);
    return 0;
}
