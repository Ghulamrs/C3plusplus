// [expr.sizeof]/1: `sizeof` over an element of a member's array, the member reached through a parameter of a class over the
// parameters - `r.a[i]`, `*r.a`, a row of rows and its element - sized as the made class declares the member (cx-m87as).
extern "C" int printf(const char *, ...);

template <class T, int N> struct Arr { T a[N]; T rows[2][N]; };

template <class T, int N> int element(const Arr<T, N> &r) { return static_cast<int>(sizeof(r.a[0]) * 10 + sizeof(*r.a)); }
template <class T, int N> int rows(Arr<T, N> &r) {
    return static_cast<int>(sizeof(r.rows) * 100 + sizeof(*r.rows) + sizeof((r.a)[N - 1]) + sizeof(r.rows[1][0]) * 10000);
}

int main() {
    Arr<char, 4> c;
    Arr<int, 4> i;
    Arr<double, 3> d;
    c.a[0] = 0, i.a[0] = 0, d.a[0] = 0;
    printf("%d %d %d\n", element(c), element(i), element(d));
    printf("%d %d %d\n", rows(c), rows(i), rows(d));
    return c.a[0] + i.a[0];
}
