// A class template's static array read, written and passed through the class in function templates over its parameters, and its
// enumerators and static data under casts and operators as a call's arguments: `X::cells[i]`, `X::grid[r][c]`, `(int)X::level`.
extern "C" int printf(const char *, ...);

template <class T, int N> struct Meter {
    enum Limit { Low = 1, High = N * 10 };
    enum { Rows = 2 };
    enum Span : long long { Wide = N * 1000000000LL };
    static T cells[N];
    static short grid[Rows][3];
    static const char *names[2];
    static T level;
    static bool ready;
    static const int step = N + 1;
};
template <class T, int N> T Meter<T, N>::cells[N] = { 3, 4 };
template <class T, int N> short Meter<T, N>::grid[Rows][3] = { { 1, 2, 3 }, { 4, 5, N } };
template <class T, int N> const char *Meter<T, N>::names[2] = { "low", "high" };
template <class T, int N> T Meter<T, N>::level = High;
template <class T, int N> bool Meter<T, N>::ready = N > 2;

int sum(const int *p, int n) { int s = 0; for (int i = 0; i < n; i++) s += p[i]; return s; }
int sum(const char *p, int n) { int s = 0; for (int i = 0; i < n; i++) s += 100 * p[i]; return s; }
int sum(const double *p, int n) { double s = 0; for (int i = 0; i < n; i++) s += p[i]; return static_cast<int>(s * 10); }
const char *kind(int) { return "int"; }
const char *kind(unsigned) { return "unsigned"; }
const char *kind(long) { return "wide"; }
const char *kind(unsigned long) { return "wide"; }
const char *kind(unsigned long long) { return "wide"; }
const char *kind(long long) { return "wide"; }
const char *kind(double) { return "double"; }
const char *kind(char) { return "char"; }

template <class T, int N> void fill(T with) {
    typedef Meter<T, N> X;
    for (int i = 0; i < N; i++) X::cells[i] = with;
    X::cells[N - 1] = X::cells[0] + 1;
    X::grid[1][2] += X::step;
    X::level = X::cells[N - 1];
}
template <class T, int N> int total() {
    typedef Meter<T, N> X;
    return sum(X::cells, N) + Meter<T, N>::grid[1][2];
}
template <class T, int N> void show() {
    typedef Meter<T, N> X;
    printf("%d %d %s\n", X::grid[0][1], Meter<T, N>::grid[1][2], X::names[N > 2]);
    printf("%d %d %d\n", (int)X::cells[N - 1], static_cast<int>(X::level) + 1, int(X::ready));
    printf("%d %d %d\n", X::Low, X::High - X::Low, -X::High * X::Rows);
    printf("%.1f %.1f\n", static_cast<double>(X::High) / 4, (double)X::cells[0] / X::step);
}
template <class T, int N> void kinds() {
    typedef Meter<T, N> X;
    printf("%s %s %s %s\n", kind(X::cells[0]), kind(X::Wide), kind(X::High), kind(X::cells[0] + X::High));
}
template <class M> int highest(int i) { return M::cells[i] > M::Low ? static_cast<int>(M::cells[i]) : M::High; }

template <class T, int N> void all(T with) {
    show<T, N>();
    kinds<T, N>();
    fill<T, N>(with);
    show<T, N>();
    printf("%d %d\n", total<T, N>(), highest<Meter<T, N> >(1));
}

int main() {
    all<int, 2>(6);
    all<char, 3>('a');
    all<double, 5>(0.5);
    return 0;
}
