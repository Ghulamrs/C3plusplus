#include <cstdio>
#include <algorithm>
static int assigns, eqs;
struct Rec {
    int v;
    Rec &operator=(const Rec &o) { v = o.v; assigns++; return *this; }
    bool operator==(const Rec &o) const { eqs++; return v == o.v; }
};
template <class It> void stepPut(It at, It from) { *++at = *from; *at++ = *from; *--at = *from; *at-- = *from; }
template <class It> long long sumBack(It first, It last) { long long s = 0; while (last != first) s = s * 3 + *--last; return s; }
template <class It> long long preRead(It at) { long long a = *++at; long long b = *at++; long long c = *(++at); long long d = (*at--); return a * 1000 + b * 100 + c * 10 + d + *at; }
template <class It> void bump(It at) { *++at += 5; ++*at; (*at++)--; *at++ *= 2; }
template <class It> void viaRef(It &at, It from) { *at++ = *from; *++at = *from; }
template <class It> int fieldOf(It at) { int a = (*++at).v; int b = (*at++).v; return a * 10 + b + at->v * 100; }
int main() {
    int b[] = { 0, 0, 0, 9 };
    stepPut(b, b + 3);
    long long ll[] = { 1LL << 40, 2, 3, 4, 5 };
    char cs[] = { 1, 2, 3, 4, 5 };
    int e[] = { 1, 2, 3, 4, 5 };
    bump(e);
    int f[] = { 0, 0, 0, 7 };
    int *fp = f;
    viaRef(fp, f + 3);
    Rec r[] = { {1}, {1}, {2}, {2}, {3} };
    Rec *end = std::unique(r, r + 5);
    Rec q[] = { {0}, {0}, {0}, {6} };
    stepPut(q, q + 3);
    std::printf("%d %d %d %lld %lld %lld %lld\n", b[0], b[1], b[2], sumBack(ll, ll + 5), sumBack(cs, cs + 5), preRead(ll), preRead(cs));
    std::printf("%d %d %d %d %d | %d %d %d %d\n", e[0], e[1], e[2], e[3], e[4], f[0], f[2], (int)(fp - f), fieldOf(r));
    std::printf("%d %d a%d e%d %d %d %d\n", (int)(end - r), r[2].v, assigns, eqs, q[0].v, q[1].v, q[2].v);
    return 0;
}
