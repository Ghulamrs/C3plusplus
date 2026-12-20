#include <cstdio>
#include <utility>
template <class It> int sumWrap(It p, int n) { auto acc = *p; for (int i = 1; i < n; i++) acc += p[i]; return acc; }
template <class It> int bump(It p) { auto x = *p; x++; auto y = p[1]; --y; x = y; return x; }
template <class It> bool flag(It p) { auto f = *p; f = 5; return f; }
template <class It> double half(It p) { auto x = p[0]; x = x / 2; return x; }
template <class It> void rot3(It a) { auto t = std::move(*a); *a = std::move(a[1]); a[1] = std::move(a[2]); a[2] = std::move(t); }
template <class It> int twoAutos(It a, It b) { auto x = *a; auto y = *b; if (x < y) { auto t = x; x = y; y = t; } return x - y; }
template <class T> struct Ring {
    T *base;
    int pick(int i) const { auto v = base[i]; v += 1; return v; }
    int first() { auto v = *base; auto w = std::move(base[1]); v = w; return v; }
};
int main() {
    char c[3] = {100, 100, 100}; unsigned char uc[3] = {200, 100, 50}; short s[3] = {30000, 30000, 5}; bool b[2] = {false, true};
    const int k[3] = {7, 8, 9}; float f[3] = {5, 7, 9}; int i[3] = {5, 7, 9}; long long l[3] = {1LL << 40, 2, 3}; unsigned u[2] = {3, 5};
    printf("%d %d %d %d %d\n", sumWrap(c, 3), sumWrap(uc, 3), sumWrap(s, 3), sumWrap(k, 3), sumWrap(b, 2));
    printf("%d %d %d %d\n", bump(c), bump(k), bump(uc), bump(s));
    printf("%d %d %d\n", flag(b), flag(c), flag(k));
    printf("%g %g %g %g\n", half(f), half(i), half(k), half(uc));
    rot3(c); rot3(i); rot3(l); rot3(f);
    printf("%d %d %lld %g\n", c[2], i[0], l[2], f[1]);
    printf("%d %d %d\n", twoAutos(u, u + 1), twoAutos(k + 2, k), twoAutos(uc + 2, uc));
    Ring<unsigned char> r = {uc}; Ring<const int> rk = {k}; Ring<short> rs = {s};
    printf("%d %d %d %d %d\n", r.pick(0), rk.pick(1), rs.pick(0), r.first(), rk.first());
    return 0;
}
