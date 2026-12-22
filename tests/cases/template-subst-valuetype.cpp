// A non-type parameter's value in a body made from the read: of its declared type and whole, past int as well - the
// value, its sizeof and the overload its type chooses, in functions, member functions and constexpr members.
extern "C" int printf(const char *, ...);

enum Colour { Red, Green = 5, Blue = 9 };

int pick(bool) { return 1; }
int pick(char) { return 2; }
int pick(short) { return 3; }
int pick(int) { return 4; }
int pick(unsigned) { return 5; }
int pick(long long) { return 6; }
int pick(unsigned long long) { return 7; }
int pick(Colour) { return 8; }

template <bool B> int ofBool() { return pick(B) * 100 + (int)sizeof(B) * 10 + (B ? 1 : 0); }
template <char C> int ofChar() { return pick(C) * 10000 + (int)sizeof(C) * 1000 + C; }
template <short S> int ofShort() { return pick(S) * 10000 + (int)sizeof(S) * 1000 + S; }
template <unsigned U> unsigned long long ofUnsigned() { return pick(U) * 1000000000000ull + sizeof(U) * 100000000000ull + U; }
template <unsigned long long N> unsigned long long whole() { return N; }
template <unsigned long long N> int ofWide() { return pick(N) * 100 + (int)sizeof(N) * 10 + (N > 5000000000ull ? 1 : 0); }
template <long long N> long long low() { return N / 2; }
template <Colour K> int ofColour() { return pick(K) * 100 + (int)sizeof(K) * 10 + (K == Blue ? 1 : 0); }
template <unsigned U> int wraps() { return (U - 1 > U) * 10 + (U / 2 > 5); }
template <unsigned U> int deduced() { auto a = U; return pick(a) * 10 + (int)sizeof(a); }

// The value of `T v` was read as an int: its type decides the overload, the sizeof and the deduced local.
template <class T, T v> int typedPick() { return pick(v); }
template <class T, T v> int typedSize() { return (int)sizeof(v); }
template <class T, T v> int typedAuto() { auto a = v; return pick(a) * 10 + (int)sizeof(a); }
template <class T, T v> int typedCast() { return (int)v * 2; }
template <class T, T v> T typedNext() { return v + 1; }
template <class T, T v> long long typedBelow() { return v - 1; }

// An operator over it is the enumeration's own where it has one.
int operator|(Colour a, Colour b) { return 100 + (int)a + (int)b; }
template <class T, T v> int typedOr() { return v | (v); }

template <class T, T v> struct Constant {
    T get() const { return v; }
    int chosen() const { return pick(v); }
    int size() const { return (int)sizeof(v); }
    long long below() const { return v - 1; }
};

template <unsigned N> struct Counted {
    int items[N + 1];
    constexpr unsigned size() const { return N; }
    constexpr bool wraps() const { return N - 1 > N; }
    int chosen() const { return pick(N); }
    int sum() const { int s = 0; for (unsigned i = 0; i < N; i++) s += items[i]; return s; }
    void fill(int from) { for (unsigned i = 0; i < N; i++) items[i] = from + (int)i; }
};

int main() {
    printf("%d %d %d %d\n", ofBool<true>(), ofBool<false>(), ofChar<'A'>(), ofShort<-8>());
    printf("%llu %llu\n", ofUnsigned<4000000000u>(), ofUnsigned<7>());
    printf("%llu %llu %d %d\n", whole<18446744073709551608ULL>(), whole<5000000001ull>(), ofWide<5000000001ull>(), ofWide<3>());
    printf("%lld %lld\n", low<-9223372036854775807LL>(), low<9000000000LL>());
    printf("%d %d %d %d %d\n", ofColour<Blue>(), ofColour<Red>(), wraps<0u>(), wraps<12u>(), deduced<3000000000u>());
    printf("%d %d %d %d\n", typedPick<bool, true>(), typedPick<char, 'x'>(), typedPick<int, 3>(), typedPick<Colour, Green>());
    printf("%d %d %d\n", typedSize<short, 2>(), typedSize<int, 2>(), typedSize<long long, 2>());
    printf("%d %d %d\n", typedAuto<char, 'c'>(), typedAuto<int, 1>(), typedAuto<unsigned long long, 1>());
    printf("%d %d %d\n", typedCast<char, 'A'>(), typedCast<bool, true>(), typedNext<short, 40>());
    printf("%lld %lld %lld\n", typedBelow<unsigned, 0u>(), typedBelow<int, 0>(), typedBelow<long long, 9000000000LL>());
    printf("%d %d\n", typedOr<Colour, Green>(), typedOr<int, 6>());
    Constant<unsigned, 0u> z;
    Constant<char, 'q'> q;
    Constant<Colour, Green> g;
    printf("%u %d %d %lld\n", z.get(), z.chosen(), z.size(), z.below());
    printf("%d %d %d %lld\n", q.get(), q.chosen(), q.size(), q.below());
    printf("%d %d %d %lld\n", g.get(), g.chosen(), g.size(), g.below());
    Counted<4> c;
    Counted<0> none;
    c.fill(3);
    printf("%u %d %d %d\n", c.size(), (int)c.wraps(), c.chosen(), c.sum());
    printf("%u %d %d %d\n", none.size(), (int)none.wraps(), none.chosen(), none.sum());
    return 0;
}
