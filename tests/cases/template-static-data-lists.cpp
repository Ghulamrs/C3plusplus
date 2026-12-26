// A class template's static data members defined outside it from lists of lists, lists of strings, an empty list, and values by
// comparison, logical, shift, bit and conditional operators over its parameters.
extern "C" int printf(const char *, ...);

struct Point { int x, y; };
struct Named { const char *name; int value; };

template <class T, int N> struct Data {
    enum { Rows = 2 };
    static T grid[Rows][3];
    static int cube[2][2][2];
    static Point corners[2];
    static const char *names[3];
    static const char *const joined[2];
    static Named table[2];
    static T zeros[N];
    static Point origin;
    static bool big, small, between, same, either;
    static int mask, shifted, bits, flipped, chosen;
    static T picked;
    static T partly[4];
};
template <class T, int N> T Data<T, N>::grid[Rows][3] = { { 1, 2, 3 }, { 4, 5, N } };
template <class T, int N> int Data<T, N>::cube[2][2][2] = { { { 1, N }, { 3 } }, { {}, { 7, N + 8 }, }, };
template <class T, int N> Point Data<T, N>::corners[2] = { { 0, N }, { N * 2, sizeof(T) } };
template <class T, int N> const char *Data<T, N>::names[3] = { "low", "mid" "dle", "high" };
template <class T, int N> const char *const Data<T, N>::joined[2] = { "only", 0 };
template <class T, int N> Named Data<T, N>::table[2] = { { "one", 1 }, { "n", N } };
template <class T, int N> T Data<T, N>::zeros[N] = {};
template <class T, int N> Point Data<T, N>::origin = {};
template <class T, int N> bool Data<T, N>::big = N > 2;
template <class T, int N> bool Data<T, N>::small = N < 3;
template <class T, int N> bool Data<T, N>::between = N >= 2 && N <= 4;
template <class T, int N> bool Data<T, N>::same = sizeof(T) == 4;
template <class T, int N> bool Data<T, N>::either = !(N != 2) || false;
template <class T, int N> int Data<T, N>::mask = (1 << N) - 1;
template <class T, int N> int Data<T, N>::shifted = 1024 >> N;
template <class T, int N> int Data<T, N>::bits = (N | 8) ^ (N & 1);
template <class T, int N> int Data<T, N>::flipped = ~N;
template <class T, int N> int Data<T, N>::chosen = N > 2 ? N * 100 : -1;
template <class T, int N> T Data<T, N>::picked = N == 2 ? 11 : 12;
template <class T, int N> T Data<T, N>::partly[4] = { N, 2, };

template <class T, int N> void show() {
    typedef Data<T, N> D;
    printf("%d %d %d\n", static_cast<int>(D::grid[0][1]), static_cast<int>(D::grid[1][0]), static_cast<int>(D::grid[1][2]));
    printf("%d %d %d %d %d\n", D::cube[0][0][1], D::cube[0][1][0], D::cube[1][0][0], D::cube[1][1][0], D::cube[1][1][1]);
    printf("%d %d %d\n", D::corners[0].y, D::corners[1].x, D::corners[1].y);
    printf("%s %s %s %s %d\n", D::names[0], D::names[1], D::names[2], D::joined[0], D::joined[1] == 0);
    printf("%s %d %s %d\n", D::table[0].name, D::table[0].value, D::table[1].name, D::table[1].value);
    printf("%d %d\n", static_cast<int>(D::zeros[N - 1]), D::origin.y);
    printf("%d %d %d %d %d\n", D::big, D::small, D::between, D::same, D::either);
    printf("%d %d %d %d %d %d\n", D::mask, D::shifted, D::bits, D::flipped, D::chosen, static_cast<int>(D::picked));
    printf("%d %d %d\n", static_cast<int>(D::partly[0]), static_cast<int>(D::partly[1]), static_cast<int>(D::partly[3]));
}

int main() {
    show<int, 2>();
    show<char, 3>();
    show<double, 5>();
    return 0;
}
