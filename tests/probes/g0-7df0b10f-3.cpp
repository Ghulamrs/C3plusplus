#include <cstdio>
template <class T> struct Conv { T v; operator T() const { return v; } };
template <class It> int conv(It p) { auto x = *p; auto y = p[1]; long long t = x; double u = y; return (int)(t + u); }
template <class It, class Out> Out fold(It a, It b, Out o) { for (; a != b; ++a) { auto e = *a; auto n = -e; auto w = e * 2; o += n + w; } return o; }
template <class T, int N> int arr(T (&a)[N]) { auto first = a[0]; auto last = *(a + N - 1); auto mid = a[N / 2]; first = last; return (int)first + (int)mid; }
template <class It> int nested(It rows) { auto row = *rows; auto cell = row[1]; auto other = rows[1][0]; return cell + other; }
template <class It> bool truth(It p) { auto f = *p; auto g = !f; auto h = p[0] && p[1]; auto c = p[0] ? p[1] : p[0]; return f || g || h || c; }
int main() {
    unsigned char uc[3] = {200, 100, 50}; signed char sc[2] = {-100, -100}; unsigned u[2] = {4000000000u, 1}; long l[2] = {-5, 6};
    int g[2][2] = {{1, 2}, {3, 4}}; int *rows[2] = {g[0], g[1]}; bool bs[2] = {false, true};
    printf("%d %d %d\n", conv(uc), conv(sc), conv(l));
    printf("%d %u %ld %lld\n", fold(uc, uc + 3, 0), fold(u, u + 2, 0u), fold(l, l + 2, 0L), fold(sc, sc + 2, 0LL));
    printf("%d %d %d %d\n", arr(uc), arr(l), arr(g[1]), arr(bs));
    printf("%d %d %d %d\n", nested(rows), nested(g), truth(bs), truth(uc));
    return 0;
}
