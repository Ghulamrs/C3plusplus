#include <cstdio>
namespace app {
struct Raw { int n; long long big; double d; };
struct Out { long long v; };
struct Copier {
    int bias;
    template <class Record> void copy(const Record &r, Out &out, int scale = 2) const;
    template <class Record> void copy(const Record &r, Out &out, int scale = 3);
    template <class Record> static double weight(const Record &rec, double w = 0.5);
    template <class A, class B> long long mix(const A &a, B b) const;
    template <class T> T twice(T v) const;
};
template <class R> void Copier::copy(const R &rec, Out &o, int k) const { o.v = (rec.n + bias) * k; }
template <class R> void Copier::copy(const R &rec, Out &o, int k) { o.v = (rec.n - bias) * k; bias++; }
template <class Q> double Copier::weight(const Q &q, double w) { return q.d * w + q.n; }
template <class B, class A> long long Copier::mix(const B &x, A y) const { return x.big + (long long)y + bias; }
template <class T> T Copier::twice(T v) const { return v + v; }
}
int main() {
    app::Copier c; c.bias = 4;
    const app::Copier &cc = c;
    app::Raw raw; raw.n = 3; raw.big = 5000000000LL; raw.d = 8.0;
    app::Out a, b, e;
    cc.copy(raw, a);
    c.copy(raw, b);
    cc.copy(raw, e, 10);
    long long m = cc.mix(raw, 'A') + cc.mix(raw, 2.9);
    double t = cc.twice(1.25);
    long long l = 12;
    char ch = cc.twice('!');
    std::printf("%lld %lld %lld %g %lld %g %lld %c %d\n", a.v, b.v, e.v, app::Copier::weight(raw), m, t, l, ch, c.bias);
    return 0;
}
