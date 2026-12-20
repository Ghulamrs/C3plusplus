#include <cstdio>
#include <utility>
enum Color { red = 2, blue = 5 };
enum class Dir : char { up = 1, down = 2 };
struct S { int v; };
template <class It> void swapAt(It a, It b) { auto held = std::move(*a); *a = std::move(*b); *b = std::move(held); }
template <class It> int changed(It p) { auto x = *p; x = x; auto y = p[1]; y = x; return y == p[0]; }
template <class It> long long wider(It p, int n) { auto acc = *p; for (int i = 1; i < n; i++) acc += p[i]; auto twice = acc + acc; return (long long)twice + (long long)sizeof(acc) * 1000 + (long long)sizeof(twice) * 100000; }
template <class It> int constDrop(It p) { auto x = *p; x++; auto y = p[0]; ++y; return (int)(x + y); }
int main() {
    char c[3] = {'a', 'b', 'c'}; short s[3] = {1, 2, 3}; unsigned char u[3] = {250, 251, 252};
    long long l[2] = {1LL << 40, 7}; float f[2] = {1.5f, 2.5f}; bool b[2] = {true, false};
    Color e[2] = {red, blue}; Dir d[2] = {Dir::up, Dir::down}; int S::*m[2] = {&S::v, 0};
    int i0 = 1, i1 = 2; int *pp[2] = {&i0, &i1}; const int k[3] = {7, 8, 9}; const double kd[2] = {0.25, 0.5};
    swapAt(c, c + 2); swapAt(s, s + 1); swapAt(l, l + 1); swapAt(f, f + 1); swapAt(b, b + 1); swapAt(e, e + 1); swapAt(d, d + 1); swapAt(pp, pp + 1); swapAt(m, m + 1);
    printf("%c %d %lld %g %d %d %d %d %d\n", c[0], s[0], l[0], f[0], b[0], e[0], (int)d[0], *pp[0], m[0] == 0);
    printf("%d %d %d %d\n", changed(c), changed(e), changed(pp), changed(k));
    printf("%lld %lld %lld %lld %lld\n", wider(c, 3), wider(s, 3), wider(u, 3), wider(f, 2), wider(k, 3));
    printf("%d %d %d %d\n", constDrop(k), constDrop(kd), constDrop(u), constDrop(c));
    return 0;
}
