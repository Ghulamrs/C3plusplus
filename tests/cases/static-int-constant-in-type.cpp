// The integer fold keeps each value in its own type: an unsigned result wraps before the next operator reads it, and a
// const object's constant is the converted one ([conv.integral], [expr]/4; cx-m87g).
extern "C" int printf(const char *, ...);

unsigned a = ~0u / 2, b = (3 - 5u) / 2, c = -1u >> 1, d = (0u - 1) % 10, e = (~0u >> 4) << 8;
long long wide = ~0u, wrapped = 3 - 5u;
unsigned long long half = ~0ULL / 2, sum = ~0u + 1ULL;
const unsigned char low = 300;
int fromLow = low;
int bound[low];
const short cut = 70000;
int fromCut = cut;
bool compared = ~0u > 5;
enum { En = (3 - 5u) / 2 > 100, Three = 7u / 2 };
struct S { enum { V = ~0u / 2 > 5 }; };
constexpr bool truth(int x) { return x; }
constexpr unsigned char lowOf(int x) { return x; }
constexpr unsigned under(unsigned x) { return x - 5; }
int t = truth(4), l = lowOf(300);
double u = under(3), v = truth(4), w = lowOf(300), x = 1u << 31, y = -(1u);

int main() {
    printf("%u %u %u %u %x\n", a, b, c, d, e);
    printf("%lld %lld %llu %llu\n", wide, wrapped, half, sum);
    printf("%d %d %d %d %d\n", fromLow, (int)(sizeof bound / sizeof bound[0]), fromCut, compared, low);
    printf("%d %d %d %d %d\n", En, Three, S::V, t, l);
    printf("%.0f %g %g %.0f %.0f\n", u, v, w, x, y);
    return 0;
}
