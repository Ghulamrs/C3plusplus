#include <cstdio>
template <class T> static int first(const T &a) { return a[0] + a[2]; }
template <class T> static T &&pass(T &t) { return static_cast<T &&>(t); }
template <class T> static int size(const T &a) { return (int)(sizeof(a) / sizeof(a[0])) * 100 + (int)sizeof(T); }
template <class T> static void fill(T &a, int v) { for (unsigned i = 0; i < sizeof(a) / sizeof(a[0]); i++) a[i] = (v + i); }
template <class T> static long long sum(const T &a) { long long s = 0; for (const auto &x : a) s += (long long)x; return s; }
template <class T> static const char *decay(const T &a) { const char *p = a; return p + 1; }
template <class T, class U> static int two(const T &a, U &b) { b[0] = a[1]; return b[0] + a[0]; }
template <class... A> static int count(const A &...a) { return (int)sizeof...(A); }
template <class... A> static int total(const A &...a) { int s[] = { (int)sizeof(a)... }; int t = 0; for (int x : s) t = t * 10 + x; return t; }
template <class T> static int rows(const T &a) { return a[1][2] + (int)sizeof(a[0]); }
template <class T> static T *addr(T &t) { return &t; }
int main() {
    int v[3] = { 4, 1, 2 };
    long long big[2] = { 1LL << 40, 5 };
    double d[4] = { 0.5, 1.5, 2.5, 3.5 };
    unsigned char uc[5];
    int grid[2][3] = { { 1, 2, 3 }, { 4, 5, 6 } };
    const char *names[2] = { "ab", "cd" };
    fill(uc, 250);
    fill(v, 7);
    const char *s = pass("abc");
    int (*pv)[3] = addr(v);
    std::printf("%d %s %d %d %d %lld %lld %lld %lld\n", first(v), s, size(v), size(d), size("hello"), sum(v), sum(big), sum(d), sum(uc));
    std::printf("%s %d %d %d %d %d %s\n", decay("xyz"), two(v, big), count(v, "ab", d), total(v, "ab", uc), rows(grid), (*pv)[2], *addr(names)[0]);
    return 0;
}
