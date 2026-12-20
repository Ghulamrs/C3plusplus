#include <cstdio>
struct Base { virtual int tag() const { return 1; } virtual ~Base() {} int b; };
struct Der : Base { int d; int tag() const { return 2; } };
union U { int i; float f; };
struct Big { long long a[5]; double d; };
struct Fac {
    static Der der(int x) { Der o; o.b = x; o.d = x * 2; return o; }
    static U un(int x) { U u; u.i = x; return u; }
    static Big big(long long x, double y = 1.5) { Big g; for (int i = 0; i < 5; i++) g.a[i] = x + i; g.d = y; return g; }
    template <class T> static T same(T x) { return x; }
};
struct In { int x; long long y; };
template <class R> int useDer(const R &r) {
    Der d = Fac::der(r.x);
    const Base &b = Fac::der(r.x + 1);
    return d.tag() * 100 + b.tag() * 10 + d.d + b.b;
}
template <class R> int useU(const R &r) {
    U u = Fac::un(r.x);
    return u.i + Fac::un(r.x * 2).i;
}
template <class R> long long useBig(const R &r) {
    Big g = Fac::big(r.y);
    Big h = Fac::big(r.y, 2.5);
    return g.a[4] + h.a[0] + (long long)(g.d * 2 + h.d * 2);
}
int main() {
    In r; r.x = 7; r.y = 1000000000000LL;
    std::printf("%d %d %lld\n", useDer(r), useU(r), useBig(r));
    return 0;
}
