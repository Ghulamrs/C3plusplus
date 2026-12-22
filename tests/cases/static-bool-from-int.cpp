// [conv.bool]: a static bool from an integer constant holds true or false, never the integer's byte (cx-m87e, mended cx-m87g).
extern "C" int printf(const char *, ...);

bool g = 3;
bool h = 0.5;
bool z = 0;
bool w = 256;
bool m = -1;
bool u = 7u;
bool e = 7 / 2 - 3;
const bool k = 4;
int fromK = k + 1;
int bound[k + 1];
bool cast = (bool)6;
int castInt = (bool)6 + 1;
double castDouble = (bool)0.5;
struct S { static bool m; static const bool c = 8; };
bool S::m = 12;
const bool S::c;
template <int N> struct T { static bool m; };
template <int N> bool T<N>::m = N;
namespace ns { static bool n = 5; }

static int local() { static bool l = 9; static const bool c = 2; return l * 10 + c; }

int main() {
    printf("%d %d %d %d %d %d %d\n", g, h, z, w, m, u, e);
    printf("%d %d %d %d %d %g\n", k, fromK, (int)(sizeof bound / sizeof bound[0]), cast, castInt, castDouble);
    printf("%d %d %d %d %d\n", S::m, S::c, T<6>::m, T<0>::m, ns::n);
    printf("%d\n", local());
    const bool *p = &k;
    printf("%d\n", *p);
    return 0;
}
