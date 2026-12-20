#include <cstdio>
int scaled(int v) { return v * 1000; }
struct Base {
    int base;
    template <class T> int inBase(const T &v) const { return v + base; }
    int plain(int v) const { return v * 7; }
};
struct Tally : Base {
    int sum;
    template <class T> int scaled(const T &v) const { return v * 3; }
    template <class T> int plain(const T &v, int k) const { return v * k; }
    int plain(long v, int k) const { return (int)v + k; }
    template <class T> int a(const T &v) const { return scaled(v) + sum; }
    template <class T> int b(const T &v) const { return inBase(v) + scaled(v + 1); }
    template <class T> int c(const T &v) const { return plain(v, 2) + Base::plain(v); }
    template <class T> int d(const T &v) { sum++; return a(v) + this->scaled(v) + (*this).a(v); }
    template <class T> int e(T v) const { const Tally other = { { 100 }, 50 }; return other.a(v) + a(v); }
    template <class T> int rec(T v) const { return v <= 0 ? 0 : 1 + rec(v - 1); }
    template <class T> int alt(T v) const { return v <= 0 ? 0 : 1 + alt2((long)v - 1); }
    template <class T> int alt2(T v) const { return v <= 0 ? 0 : 10 + alt((short)(v - 1)); }
};
int main() {
    Tally t; t.base = 10; t.sum = 1;
    int x = t.a(5), y = t.b(5), z = t.c(5), w = t.d(5), e = t.e(5);
    std::printf("%d %d %d %d %d %d %d %d\n", x, y, z, w, e, t.rec(4), t.alt(5), t.c(5L));
    return 0;
}
