// A local array's bound that is an expression over the parameters: a value, a const local or a class's constant made from one, a
// size, a typedef; its size, its elements, its rows and the braces shorter than it, under each binding.
extern "C" int printf(const char *, ...);

template <class T, int N> int extent(const T (&)[N]) { return N; }

template <int N> int plus() { char a[N + 1]; a[N] = 5; return (int)sizeof(a) * 100 + extent(a) * 10 + a[N]; }
template <int N, int M> int rows() {
    int a[N][M * 2] = { { 1, 2 }, { 3 } };
    int (*p)[M * 2] = a;
    return (int)sizeof(a) + (int)sizeof(a[0]) * 100 + p[1][0] * 10000 + p[1][M];
}
template <int N> int open() { int a[][N - 1] = { { 1 }, { 2 }, { 3 } }; return (int)sizeof(a) * 10 + a[2][0]; }
template <int N> int through() { const int k = N * 2, m = k - 1; int a[m] = { 4 }; return (int)(sizeof(a) / sizeof(a[0])) * 10 + a[0] + a[m - 1]; }
template <int N> int named() { typedef short Row[N % 5 + 1]; Row r[2]; r[1][0] = 8; return (int)sizeof(Row) * 100 + (int)sizeof(r) * 10 + r[1][0]; }
template <class T> int bytes() { unsigned char a[sizeof(T) * 2]; a[0] = 1; a[sizeof(T)] = 2; return (int)sizeof(a) * 10 + a[0] + a[sizeof(T)]; }
template <class T, int N> T sum(T by) { T a[N + 2]; T s = T(); for (int i = 0; i < N + 2; i++) a[i] = by; for (int i = 0; i < N + 2; i++) s += a[i]; return s; }
template <int N> int chosen() { char a[N > 4 ? N : 4]; a[3] = 1; return (int)sizeof(a) * 10 + a[3]; }
template <unsigned N> int wide() { long long a[N + 1u - 1u] = {}; return a[N - 1] == 0 ? (int)(sizeof a / sizeof *a) : -1; }

template <class T, int N> struct Held {
    enum { k = N + 1 };
    static const int size = sizeof(T) * N;
    typedef T Row[N];
    int byEnum() const { char a[k]; a[N] = 3; return (int)sizeof(a) * 10 + a[N]; }
    int byStatic() const { char a[size + 1]; a[size] = 4; return (int)sizeof(a) * 10 + a[size]; }
    int byName() const { char a[Held::k * 2]; return (int)sizeof(a); }
    int byTypedef() const { Row r; r[N - 1] = T(7); return (int)sizeof(r) * 10 + (int)r[N - 1]; }
};

int main() {
    printf("%d %d\n", plus<2>(), plus<7>());
    printf("%d %d\n", rows<2, 1>(), rows<3, 4>());
    printf("%d %d\n", open<2>(), open<6>());
    printf("%d %d\n", through<1>(), through<4>());
    printf("%d %d\n", named<3>(), named<9>());
    printf("%d %d\n", bytes<char>(), bytes<double>());
    printf("%d %g\n", sum<int, 1>(3), sum<double, 4>(0.5));
    printf("%d %d %d\n", chosen<2>(), chosen<9>(), wide<3>());
    Held<char, 2> c;
    Held<double, 3> d;
    printf("%d %d %d %d\n", c.byEnum(), c.byStatic(), c.byName(), c.byTypedef());
    printf("%d %d %d %d\n", d.byEnum(), d.byStatic(), d.byName(), d.byTypedef());
    return 0;
}
