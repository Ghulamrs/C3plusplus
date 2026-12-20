#include <algorithm>
#include <cstdio>
#include <vector>
int constTaken = 0, rvalTaken = 0, copies = 0;
struct Tok { int v; Tok(int x = 0) : v(x) {} Tok(const Tok &o) : v(o.v) { ++copies; } };
template <class T> T make(const T &x) { return T(x + 1); }
template <class T> const T &pass(const T &x) { return x; }
template <class T> T *addr(T &x) { return &x; }
struct Sink {
    long long sum;
    Sink() : sum(0) {}
    void take(const int &x) { ++constTaken; sum += x; }
    void take(int &&x) { ++rvalTaken; sum += x * 10; }
    void wide(long long x) { sum += x * 100; }
    void dbl(double x) { sum += static_cast<long long>(x * 1000); }
    void ptr(const int *p) { sum += *p; }
    void two(int a, const double &b) { sum += a + static_cast<long long>(b * 2); }
};
static int g = 3;
template <class E> struct Flow {
    long long total = 0;
    template <class Fn> void build(const std::vector<E> &s, Fn f) {
        Sink sink;
        sink.take(make(4));
        sink.take(pass(g));
        sink.take(pass(6));
        sink.wide(make(7));
        sink.dbl(make(1));
        sink.dbl(make(1.5));
        sink.ptr(addr(g));
        sink.two(make(2), make(2.25));
        sink.take(make(make(1)));
        total = sink.sum + static_cast<int>(s.size()) + f(1);
    }
};
struct Entry { int v; };
struct One { int operator()(int x) const { return x; } };
int main() {
    std::vector<Entry> v(3);
    Flow<Entry> fl;
    fl.build(v, One());
    std::printf("%lld const=%d rval=%d\n", fl.total, constTaken, rvalTaken);
    return 0;
}
