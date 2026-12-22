// [expr.arith.conv], [conv.fpint]: an integer operand of a static floating initialiser is computed at its own type and
// then converted; only an operator of floating type is folded in floating (cx-m87g).
extern "C" int printf(const char *, ...);

double a = 7 / 2;
float b = 1 / 2;
double c = (7 / 2) * 1.0;
double d = 97 / 2;
double e = -7 / 2;
double f = true ? 7 / 2 : 0;
double g = true ? 7 / 2 : 0.5;
double h = 8u / 3;
double i = 3 - 5u;
double j = 1 << 3;
double k = 7 % 4;
double l = 7 / 2 + 7 / 2.0;
double m = -0;
double n = ~0u / 2;
double o = (3 - 5u) / 2;
double p = -(7 / 2);
double q = 'a' / 2;
double r = (int)3.7 / 2;
double s = 18446744073709551615ULL;
double t = (5 > 3) + 1 / 2;
long double u = 7 / 2;
long double v = 9u / 2;
double w = (unsigned char)300 / 5;
double x = 10 / 3 / 2.0;

double arr[] = { 7 / 2, 1 / 2 + 0.5, 9 / 4 };
struct P { float x; double y; int z; };
P pt = { 5 / 2, 9 / 2, 7 / 2 > 3.2 };
struct C { static const double z; static double y[2]; static constexpr double w = 7 / 2; };
const double C::z = 7 / 2;
double C::y[2] = { 11 / 2, 11 / 2.0 };
constexpr double C::w;
namespace ns { const double z = 7 / 2; double twice = z * 2; }

enum E { Five = 5 };
double en = Five / 2;
const int seven = 7;
const double fromConst = seven / 2;
constexpr int half(int v) { return v / 2; }
constexpr double halfOf(int v) { return v / 2; }
constexpr double mixed(int v) { return v / 2 + v / 2.0; }
constexpr double called = half(7);
constexpr double calledDouble = halfOf(7);
constexpr double calledMixed = mixed(7);
bool compared = 7 / 2 > 3.2;
int bound[7 / 2 > 3.2 ? 1 : 2];

template <int N, unsigned U> struct T {
    static double q, r, s;
    static constexpr double c = N / 2;
};
template <int N, unsigned U> double T<N, U>::q = N / 2;
template <int N, unsigned U> double T<N, U>::r = N / 2 + 0.5;
template <int N, unsigned U> double T<N, U>::s = 3 - U;
template <int N, unsigned U> constexpr double T<N, U>::c;

static double local() { static double l = 7 / 2; static float m = 9 / 2; return l * 10 + m; }

int main() {
    printf("%g %g %g %g %g %g %g\n", a, b, c, d, e, f, g);
    printf("%g %.0f %g %g %g %g %.0f %.0f\n", h, i, j, k, l, m, n, o);
    printf("%g %g %g %.0f %g %g %g %g %g\n", p, q, r, s, t, (double)u, (double)v, w, x);
    printf("%g %g %g\n", arr[0], arr[1], arr[2]);
    printf("%g %g %d\n", pt.x, pt.y, pt.z);
    printf("%g %g %g %g\n", C::z, C::y[0], C::y[1], C::w);
    printf("%g %g %g %g\n", ns::z, ns::twice, en, fromConst);
    printf("%g %g %g %d %d\n", called, calledDouble, calledMixed, compared, (int)(sizeof bound / sizeof bound[0]));
    printf("%g %g %.0f %g\n", T<7, 5>::q, T<7, 5>::r, T<7, 5>::s, T<7, 5>::c);
    printf("%g\n", local());
    const double here = 7 / 2;
    const double back = here * 2;
    printf("%g %g\n", here, back);
    return 0;
}
