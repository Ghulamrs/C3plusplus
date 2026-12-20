#include <cstdio>
struct Tally {
    int sum;
    template <class T> int scaled(const T &v) const { return v * 3; }
    template <class T> int a(const T &v) const { return scaled(v) + sum; }
    template <class T> int inc(T &v) { return ++v; }
    template <class T> int twoInc(T &v) { return inc(v) + inc(v) + sum; }
    template <class T> int viaPtr(T *p) { return inc(*p) + a(*p); }
    template <class T, class U> int two(const T &t, const U &u) const { return a(t) * 100 + a(u); }
    template <class T> int swap2(const T &t) const { return two(t, 1.5) + two(2L, t); }
    template <class T> int arr(const T &t) const { T loc[2] = { t, t }; return a(loc[1]) + a(t); }
    template <class T> int neg(const T &t) const { return a(-t) + a(t + 1) + a((long)t); }
};
int main() {
    Tally t; t.sum = 1;
    int i = 5; long long ll = 7; unsigned char uc = 250;
    int r1 = t.twoInc(i), r2 = t.twoInc(ll), r3 = t.twoInc(uc);
    int r4 = t.viaPtr(&i);
    std::printf("%d %d %d %d %d %lld %d\n", r1, r2, r3, r4, i, ll, (int)uc);
    std::printf("%d %d %d %d\n", t.swap2(3), t.swap2('a'), t.arr(4), t.neg((short)6));
    return 0;
}
