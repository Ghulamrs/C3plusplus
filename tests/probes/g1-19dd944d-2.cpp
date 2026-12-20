#include <cstdio>
#include <vector>
int tmpl = 0, ordinary = 0;
struct Sink {
    long long sum;
    Sink() : sum(0) {}
    template <class T> void put(T a, T b) { ++tmpl; sum += static_cast<long long>(a) + static_cast<long long>(b) + sizeof(T) * 1000; }
    void put(long a, double b) { ++ordinary; sum += a * 7 + static_cast<long long>(b * 2) + 500000; }
    template <class T> void two(T a, T b) { ++tmpl; sum += static_cast<long long>(a + b); }
    template <class T> void two(const T *a, T b) { ++tmpl; sum += *a * 100 + static_cast<long long>(b); }
    void two(double a, long long b) { ++ordinary; sum += static_cast<long long>(a * 4) + b + 900000; }
    template <class T> void ref(const T &a, const T &b) { ++tmpl; sum += static_cast<long long>(a + b) + sizeof(T); }
    void ref(long long a, int b) { ++ordinary; sum += a * 3 + b + 70000; }
};
struct Entry { int v; };
template <class E> struct Flow {
    long long total = 0;
    template <class Fn> void put(const std::vector<E> &s, Fn f) {
        Sink sink;
        int i = 3; const int ci = 4; long l = 5; short sh = 6; int arr[2] = { 1, 2 }; int *p = arr;
        sink.put(1, 2.5);
        sink.put(1, 2);
        sink.put(l, 2.5);
        sink.put(i, ci);
        sink.put(sh, i);
        sink.put(arr, p);
        sink.put('a', 'b');
        sink.put(s.size(), 2);
        total += sink.sum + f(0);
    }
    template <class Fn> void two(const std::vector<E> &s, Fn f) {
        Sink sink;
        int i = 3; const int ci = 4;
        sink.two(1, 2);
        sink.two(1, 2LL);
        sink.two(&i, 9);
        sink.two(&ci, 2.5);
        sink.two(1.5, 2.5);
        sink.ref(1, 2);
        sink.ref(1, 2LL);
        sink.ref(i, ci);
        sink.ref(2LL, i);
        total += sink.sum + f(0);
    }
};
struct One { int operator()(int x) const { return x + 1; } };
int main() {
    std::vector<Entry> v(3);
    Flow<Entry> fl;
    fl.put(v, One()); std::printf("%lld tmpl=%d ordinary=%d\n", fl.total, tmpl, ordinary);
    fl.two(v, One()); std::printf("%lld tmpl=%d ordinary=%d\n", fl.total, tmpl, ordinary);
    return 0;
}
