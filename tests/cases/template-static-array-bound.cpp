// A class template's static array whose bound is over its parameters: a parameter alone, an expression, the class's enumerator, sizeof(T),
// the first of two bounds, in a class nested in it; read, written, measured and handed on in the class's members and outside.
extern "C" int printf(const char *, ...);

template <class T, int N> class Ring {
public:
    enum { Room = N * 2 };
    static T held[N];
    static T spare[N + 1];
    static int seen[Room];
    static unsigned char raw[sizeof(T)];
    static const char *names[N];
    static T grid[N][2];
    struct Side {
        static T row[N];
        static short wide[N * 3];
        static int length() { return static_cast<int>(sizeof wide / sizeof wide[0]); }
        static T last() { return row[N - 1]; }
    };
    static void fill(T from) {
        for (int i = 0; i < N; i++) held[i] = spare[i] = grid[i][1] = Side::row[i] = static_cast<T>(from + i);
        spare[N] = held[0];
        seen[Room - 1] = N;
        raw[0] = 7;
    }
    static T sum() { T t = T(); for (int i = 0; i < N; i++) t = static_cast<T>(t + held[i]); return t; }
    static int lengths() { return static_cast<int>(sizeof held / sizeof(T) * 100 + sizeof spare / sizeof spare[0] * 10 + sizeof grid / sizeof grid[0]); }
    static T *begin() { return held; }
    static T *end() { return held + N; }
    int count(T v) const { int n = 0; for (const T *p = begin(); p != end(); ++p) n += *p == v; return n; }
};
template <class T, int N> T Ring<T, N>::held[N];
template <class T, int N> T Ring<T, N>::spare[N + 1];
template <class T, int N> int Ring<T, N>::seen[Room];
template <class T, int N> unsigned char Ring<T, N>::raw[sizeof(T)] = { 1, 2 };
template <class T, int N> const char *Ring<T, N>::names[N] = { "first", "second" };
template <class T, int N> T Ring<T, N>::grid[N][2] = { { 1, 2 }, { 3 } };
template <class T, int N> T Ring<T, N>::Side::row[N];
template <class T, int N> short Ring<T, N>::Side::wide[N * 3];

int total(const int *p, int n) { int t = 0; while (n-- > 0) t += p[n]; return t; }

template <class T, int N> void show(T from) {
    typedef Ring<T, N> R;
    typedef typename R::Side Side;
    R r;
    R::fill(from);
    printf("%d %d %d\n", static_cast<int>(R::sum()), R::lengths(), r.count(static_cast<T>(from + 1)));
    printf("%d %d %d\n", static_cast<int>(R::spare[N]), total(R::seen, R::Room), R::raw[0] + R::raw[1]);
    printf("%s %d %d\n", R::names[1], static_cast<int>(R::grid[1][0]), static_cast<int>(R::grid[1][1]));
    printf("%d %d %d\n", Side::length(), static_cast<int>(Side::last()), static_cast<int>(sizeof R::seen / sizeof(int)));
}

int main() {
    show<int, 3>(4);
    show<short, 2>(20);
    show<double, 4>(1.5);
    return 0;
}
