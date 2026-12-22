// An array local beside a non-type parameter: sized by its braces, by a written bound without the parameter, or by the
// parameter itself - alone, in an expression, through a const local, a typedef, a second extent, a pointer to an array.
extern "C" int printf(const char *, ...);

template <int N> int extent(const char (&)[N]) { return N; }

template <int... Ns> int listed() { int a[] = { 0, Ns... }; int s = (int)sizeof(a) * 1000; for (int x : a) s += x; return s; }
template <int... Ns> int counted() { int a[sizeof...(Ns) + 1] = { Ns..., 0 }; return (int)sizeof(a) * 1000 + a[0]; }
template <int N> int braces() { int a[] = { N, N + 1, N * 2 }; return (int)sizeof(a) * 1000 + a[0] + a[1] + a[2]; }
template <int N> int fixed() { int a[3] = { N }; a[2] = N * 3; return (int)sizeof(a) * 1000 + a[0] + a[1] + a[2]; }
template <int N> int filled() { int a[4]; for (int i = 0; i < 4; i++) a[i] = N + i; return a[3]; }
template <unsigned N> int text() { char t[] = "abcd"; return extent(t) * 10 + (t[N] - 'a'); }
template <unsigned long long N> unsigned long long wide() { unsigned long long a[] = { N, 1 }; return a[0] - a[1]; }

template <int N> int bound() { char a[N]; a[N - 1] = 7; return (int)sizeof(a) * 100 + extent(a) * 10 + a[N - 1]; }
template <int N> int reckoned() { char a[N * 2 + 1] = { 1 }; return (int)sizeof(a) * 10 + a[0] + a[N * 2]; }
template <int N> int throughConst() { const int k = N + 2; char a[k]; return (int)sizeof(a) * 10 + extent(a); }
template <int N> int aliased() { typedef int Row[N]; Row r = { 5 }; return (int)sizeof(r) * 10 + r[0]; }
template <int N> int grid() { int a[2][N] = { { 1 }, { 2 } }; return (int)sizeof(a) * 10 + a[1][0]; }
template <int N> int openGrid() { int a[][N] = { { 1 }, { 2 }, { 3 } }; return (int)sizeof(a) * 10 + a[2][0]; }
template <int N> int pointed() { int a[2][N] = { { 1 }, { 2 } }; int (*p)[N] = a; return (int)sizeof(*p) * 10 + p[1][0]; }

template <int N> struct Holder {
    typedef char Text[N];
    int own() const { Text t = { 1 }; return (int)sizeof(t) * 10 + t[0]; }
    int three() const { int a[] = { N, 2, 3 }; return (int)sizeof(a) * 10 + a[0]; }
    int plain() const { int a[2] = { N, 1 }; return (int)sizeof(a) * 10 + a[0] - a[1]; }
};

int main() {
    printf("%d %d %d %d\n", listed<1, 2, 3>(), listed<>(), counted<4, 5>(), counted<>());
    printf("%d %d %d %d\n", braces<5>(), braces<7>(), fixed<2>(), filled<10>());
    printf("%d %d %llu\n", text<1>(), text<3>(), wide<18446744073709551608ULL>());
    printf("%d %d %d %d\n", bound<3>(), bound<9>(), reckoned<4>(), throughConst<6>());
    printf("%d %d %d %d\n", aliased<1>(), aliased<4>(), grid<3>(), openGrid<5>());
    printf("%d %d\n", pointed<3>(), pointed<6>());
    Holder<1> one;
    Holder<8> eight;
    printf("%d %d %d\n", one.own(), one.three(), one.plain());
    printf("%d %d %d\n", eight.own(), eight.three(), eight.plain());
    return 0;
}
