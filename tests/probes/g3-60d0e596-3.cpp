#include <cstdio>
int cp = 0, dt = 0;
struct Big { long long a, b, c; double d; };
struct Cnt { int v; Cnt(int x) : v(x) {} Cnt(const Cnt &o) : v(o.v) { cp++; } ~Cnt() { dt++; } };
template <class T> struct Base { int scale; Base() : scale(2) {} long long sum(Big x, T k) { return (x.a + x.b + x.c + (long long)x.d) * scale + (long long)k; } };
template <class T> struct Der : Base<T> {
    Big keep;
    Der() { keep.a = 1; keep.b = 2; keep.c = 3; keep.d = 4.5; }
    long long viaThis(Big x, T k) { return this->sum(x, k); }
    long long viaMember(T k) { return this->sum(keep, k); }
    long long viaRef(const Big &x, T k) { return this->sum(x, k); }
    long long viaPtr(Big *x, T k) { return this->sum(*x, k); }
    int cnt(Cnt c) { return c.v + 1; }
    int viaCnt(Cnt &c, const Cnt &d) { return cnt(c) * 100 + cnt(d); }
};
int main() {
    Der<int> d; Der<char> e;
    Big b = { 10, 20, 30, 40.9 };
    long long r1 = d.viaThis(b, 1), r2 = d.viaMember(2), r3 = e.viaRef(b, 'A'), r4 = e.viaPtr(&b, 'B');
    int r5;
    { Cnt c(4), k(8); r5 = d.viaCnt(c, k); }
    std::printf("%lld %lld %lld %lld %d\n", r1, r2, r3, r4, r5);
    std::printf("%d %d\n", cp, dt);
    return 0;
}
