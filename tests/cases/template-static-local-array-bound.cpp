// [stmt.dcl]/4: a static local array whose bound is over a template's value parameter - `static T held[N];`, `static int seen[N + 1];`,
// two dimensions, pointers, in a class template's members: one zeroed object for each instance, of that instance's own length.
extern "C" int printf(const char *, ...);

template <class T, int N> T ring(T x) {
    static T held[N];
    static int at;
    T out = held[at];
    held[at] = x;
    at = (at + 1) % N;
    return out;
}
template <int N> int tally(int k) {
    static int seen[N + 1];
    if (k >= 0 && k <= N) seen[k]++;
    int most = 0;
    for (int i = 0; i <= N; i++)
        if (seen[i] > seen[most]) most = i;
    return most;
}
template <class T, int R, int C> T &cell(int r, int c) {
    static T grid[R][C];
    return grid[r][c];
}
template <class T, int N> int span() {
    static T *slots[N];
    static T pool[N * 2];
    slots[N - 1] = &pool[N];
    return static_cast<int>(slots[N - 1] - pool) + static_cast<int>(sizeof(pool) / sizeof(pool[0]));
}
template <class T, int N> struct Window {
    static T push(T x) {
        static T last[N];
        static int n;
        T old = last[n % N];
        last[n % N] = x;
        n++;
        return old;
    }
    int count(int k) const {
        static unsigned char hits[N];
        return ++hits[k % N];
    }
};

int main() {
    for (int q = 1; q < 6; q++) {
        int i = ring<int, 3>(q);
        double d = ring<double, 2>(q * 1.5);
        printf("%d %.1f ", i, d);
    }
    printf("\n");
    tally<4>(2), tally<4>(4), tally<9>(7);
    int a = tally<4>(4), b = tally<9>(9);
    printf("%d %d\n", a, b);
    cell<int, 2, 3>(1, 2) = 7;
    cell<short, 3, 2>(2, 1) = 9;
    cell<int, 2, 3>(0, 0) += 1;
    printf("%d %d %d %d\n", cell<int, 2, 3>(1, 2), cell<int, 2, 3>(0, 0), cell<short, 3, 2>(2, 1), cell<short, 3, 2>(1, 1));
    printf("%d %d\n", span<char, 3>(), span<double, 5>());
    Window<int, 2>::push(4), Window<int, 2>::push(5), Window<char, 3>::push('a');
    int w = Window<int, 2>::push(6);
    char c = Window<char, 3>::push('b');
    printf("%d %d\n", w, c);
    Window<int, 2> u;
    Window<char, 3> v;
    u.count(0), u.count(2), v.count(0);
    a = u.count(4), b = v.count(3);
    printf("%d %d %d\n", a, b, v.count(1));
    return 0;
}
