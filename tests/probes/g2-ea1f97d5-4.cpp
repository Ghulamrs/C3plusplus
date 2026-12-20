#include <cstdio>
struct Raw { int n; long long big; double d; };
struct Out { long long v; };
struct Copier {
    int bias;
    template <class Record> void copy(const Record &r, Out &out, int scale) const;
    template <class Record> void copy(const Record &r, Out &out, int scale);
    template <class Record> static double weight(const Record &rec, double w);
    template <class A, class B> long long mix(const A &a, B b) const;
    template <class T> T twice(T v) const;
};
template <class R> void Copier::copy(const R &rec, Out &o, int k) const { o.v = (rec.n + bias) * k; }
template <class R> void Copier::copy(const R &rec, Out &o, int k) { o.v = (rec.n - bias) * k; bias++; }
template <class Q> double Copier::weight(const Q &q, double w) { return q.d * w + q.n; }
template <class B, class A> long long Copier::mix(const B &x, A y) const { return x.big + (long long)y + bias; }
template <class T> T Copier::twice(T v) const { return v + v; }
int main() {
    Copier c; c.bias = 4;
    const Copier &cc = c;
    Raw raw; raw.n = 3; raw.big = 5000000000LL; raw.d = 8.0;
    Out a, b, e;
    cc.copy(raw, a, 2);
    c.copy(raw, b, 3);
    cc.copy(raw, e, 10);
    long long m = cc.mix(raw, 'A') + cc.mix(raw, 2.9);
    double t = cc.twice(1.25);
    char ch = cc.twice('!');
    std::printf("%lld %lld %lld %g %lld %g %c %d\n", a.v, b.v, e.v, Copier::weight(raw, 0.5), m, t, ch, c.bias);
    return 0;
}
