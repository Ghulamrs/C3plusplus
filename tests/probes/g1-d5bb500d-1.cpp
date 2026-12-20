#include <cstdio>
#include <string>
int copies = 0, dtors = 0;
struct Tr { int v; Tr(int x = 0) : v(x) {} Tr(const Tr &o) : v(o.v) { ++copies; } ~Tr() { ++dtors; } };
struct Walker {
    int xs[3];
    int total;
    mutable int seen;
    template <class Visit> void each(Visit visit) const { for (int k = 0; k < 3; k++) { visit(xs[k]); ++seen; } }
    template <class Visit> void each(Visit visit) { for (int k = 0; k < 3; k++) { visit(xs[k]); xs[k]++; } }
    template <class T> int plus(T x) const { return total + static_cast<int>(x); }
    template <class T> T as() const { return static_cast<T>(total) / 4; }
    template <class T, class U> long long both(T a, U b) const { return static_cast<long long>(a) * 100 + static_cast<long long>(b) + sizeof(T) * 10000 + sizeof(U) * 100000; }
    template <class T> int byValue(T t) const { return t.v + total; }
    template <class T> int byRef(const T &t) const { return this->byValue(t) + plus(t.v); }
    template <class T> Walker &add(T x) { total += static_cast<int>(x); return *this; }
    template <class T> static int sizeOf() { return static_cast<int>(sizeof(T)); }
    template <class T> int rec(T n) const { return n <= 0 ? 0 : static_cast<int>(n) + rec(n - 1); }
    int plus(int x) const { return total + x + 1000; }
};
struct Add { int *total; void operator()(int v) const { *total += v; } };
int main() {
    {
        Walker w = { { 1, 2, 3 }, 0, 0 };
        const Walker &cw = w;
        int sum = 0;
        Add a = { &sum };
        cw.each(a);
        w.each(a);
        cw.each(a);
        w.add(5).add(2.5).add('a');
        Tr t(7);
        std::printf("%d %d %d\n", sum, w.seen, w.total);
        std::printf("%d %d %d %.2f %d\n", w.plus(4L), w.plus('a'), w.plus(4), w.as<double>(), w.as<int>());
        std::printf("%lld %lld %lld\n", w.both(1, 2.5), w.both<char, short>(97, 0), w.both<long long, char>(3, 'b'));
        int v1 = w.byValue(t), v2 = w.byRef(t);
        std::printf("%d %d c=%d d=%d %d %d %d\n", v1, v2, copies, dtors, Walker::sizeOf<double>(), w.sizeOf<char>(), w.rec(4) + w.rec(3L));
    }
    return 0;
}
