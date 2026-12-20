#include <cstdio>
struct Tally {
    long long sum;
    template <class T> void add(const T &v, double k) { sum += (long long)(v * k); }
    template <class T> long long widen(T v, long long w) const { return v + w; }
    template <class T> double half(const T &v, double d) const { return v * d; }
    template <class T> bool odd(T v) const { return (v & 1) != 0; }
    template <class T> const T *addr(const T &v) const { return &v; }
    template <class T> void run(const T &v) {
        add(v, 2);
        add(v, 1.5f);
        sum += widen(v, 3);
        sum += widen(v, 'a');
        sum += (long long)half(v, 3) * 1000;
        sum += odd(v) ? 100000 : 200000;
        sum += *addr(v) * 1000000LL;
    }
    template <class T> static long long sq(T v, short s) { return (long long)v * v + s; }
    template <class T> static long long sqp(T v) { return sq(v, 7) + sq(v, 300L); }
};
int main() {
    Tally t; t.sum = 0;
    t.run(5);
    long long a = t.sum;
    t.sum = 0;
    t.run('\3');
    long long b = t.sum;
    t.sum = 0;
    t.run(4000000000LL);
    std::printf("%lld %lld %lld %lld %lld\n", a, b, t.sum, Tally::sqp(100000), Tally::sqp((unsigned char)200));
    return 0;
}
