// Where an enumeration wider than int is used: bit-fields, a conversion function's switch, constexpr, a table, overloaded operators,
// template arguments, arithmetic, a throw, new and a lambda ([dcl.enum]/6, [conv.prom]/3).
extern "C" int printf(const char *, ...);
enum F { Z = 0, H = 0x80000000u, G = 0xC0000000u };
enum B { P = 1, Q = 0x7FFFFFFFFFFFLL };
struct Bits { F f : 32; F small : 2; B b : 48; unsigned rest : 4; };
struct Conv { operator F() const { return H; } };
constexpr F pick(bool h) { return h ? H : Z; }
static const F table[2] = { H, G };
namespace n { enum E { a = 4000000000u, b }; inline bool operator<(E x, E y) { return (unsigned)x > (unsigned)y; } }
class C { public: enum { big = 1ull << 40, small = 3 }; long long get() const { return big; } static const long long s = big + 1; };
template <class T> T twice(T v) { return v; }
template <class E> struct Under { static const bool neg = E(-1) < 0; static const int size = sizeof(E); };
template <F V> struct Tag { static unsigned get() { return V; } };
F next(F f) { return static_cast<F>(f + 1); }
int cond(F f, int i) { return (i ? f : i) > 0; }
F operator|(F x, F y) { return F(unsigned(x) | unsigned(y)); }
int main() {
    Bits b; b.f = H; b.small = Z; b.b = Q; b.rest = 5;
    printf("%d %d %lld %d\n", b.f == H, b.f > 0, (long long)b.b, (int)sizeof(Bits));
    Conv c; switch (c) { case H: printf("H\n"); break; default: printf("no\n"); }
    static_assert(pick(true) > 0, "unsigned");
    printf("%u %u\n", (unsigned)pick(true), (unsigned)table[1]);
    n::E x = n::a, y = n::b; printf("%d %d\n", x < y, (int)(n::b - n::a));
    printf("%lld %lld %d %d\n", C().get(), (long long)C::s, (int)sizeof(C::small), C::small < C::big);
    printf("%d %d %d %d\n", Under<F>::neg, Under<F>::size, Under<B>::neg, Under<B>::size);
    printf("%u %u %d %d\n", Tag<H>::get(), (unsigned)next(H), cond(H, 1), cond(H, 0));
    F o = H | G; printf("%u %d\n", (unsigned)o, twice(H) == H);
    float fl = H; double d = Q; printf("%.0f %.0f %.0f\n", fl, d, H * 1.0);
    long long w = H; unsigned long long u = Q; w += H; printf("%lld %llu %lld\n", w, u, -(long long)H);
    printf("%d %d %d\n", !H, H && Q, ~H == 0x7FFFFFFFu);
    try { throw H; } catch (F f) { printf("caught %u\n", (unsigned)f); }
    F *pf = new F(H); printf("%d\n", *pf > 0); delete pf;
    int arr[(H >> 31) + 1]; printf("%d\n", (int)(sizeof arr / sizeof arr[0]));
    auto l = [=](F f) { return f > o; }; printf("%d\n", l(H));
    return 0;
}
