// [expr.cond]/4: `a > b ? a : b` of two lvalues is an lvalue, and still a constant expression where both are.
extern "C" int printf(const char *, ...);

template <class T> struct Pick {
    static constexpr T larger(T a, T b) { return a > b ? a : b; }
    static constexpr T least(T a, T b, T c) { return a < b ? (a < c ? a : c) : (b < c ? b : c); }
};
constexpr int larger(int a, int b) { return a > b ? a : b; }
constexpr double nearer(double a, double b) { return a < b ? a : b; }

static_assert(Pick<int>::larger(3, 9) == 9, "right");
static_assert(Pick<int>::larger(9, 3) == 9, "left");
static_assert(Pick<long long>::least(5, 4, 6) == 4, "nested");
static_assert(Pick<unsigned char>::larger(200, 100) == 200, "narrow");
static_assert(larger(-1, -2) == -1, "plain");
static_assert(nearer(1.5, 0.5) == 0.5, "floating");

int sized[Pick<int>::larger(2, 5)];

int main() {
    int x = 6, y = 4;
    (x > y ? x : y) = 1;
    printf("%d %d %d\n", static_cast<int>(sizeof sized / sizeof sized[0]), x, y);
    printf("%d %d %d\n", Pick<int>::larger(x, y), larger(x, y), static_cast<int>(nearer(x, y) * 2));
    return 0;
}
