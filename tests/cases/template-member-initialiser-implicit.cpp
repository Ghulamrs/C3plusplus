// A class template's own member initialisers read for the constructor nobody wrote: a partial specialization's over its own parameters, a pack's
// size, a member template's class, a class member built from the parameters, a base's, a braced one, and the one of a nested class.
extern "C" int printf(const char *, ...);

struct Money {
    int cents;
    Money() : cents(1) {}
    explicit Money(int c) : cents(c) {}
};

template <class T, int N> struct Slot { T low = T(N); int width = N; };
template <class U, int N> struct Slot<U *, N> {
    U held = U(N + 1);
    const U *at = &held;
    struct Inner { U twice = U(N) * 2; int size = sizeof(U) == 1 ? N : -N; };
    Inner inner;
};

template <class... Ts> struct Row { int count = sizeof...(Ts); unsigned wide = sizeof...(Ts) > 2 ? 7u : 3u; };

template <class T> struct Purse { T all = T(7); T none; int mark{sizeof(T) > 100 ? 1 : 2}; };
template <class T, int N> struct Kept : Slot<T, N> { T own = T(N) + this->low; };

template <class T> struct Outer {
    template <int M> struct Part { T part = T(M); int times = M * 2; };
    Part<4> four;
    T sum() const { Part<5> five; return four.part + five.part + T(five.times); }
};

int main() {
    Slot<short, 3> plain;
    Slot<char *, 64> narrow;
    Slot<double *, 2> wide;
    printf("%d %d\n", plain.low, plain.width);
    printf("%c %c %d %d\n", narrow.held, *narrow.at, (int)(unsigned char)narrow.inner.twice, narrow.inner.size);
    printf("%.1f %.1f %.1f %d\n", wide.held, *wide.at, wide.inner.twice, wide.inner.size);
    Row<> r0;
    Row<int, char, long> r3;
    printf("%d %u %d %u\n", r0.count, r0.wide, r3.count, r3.wide);
    Purse<Money> p;
    printf("%d %d %d\n", p.all.cents, p.none.cents, p.mark);
    Kept<int, 6> k;
    printf("%d %d %d\n", k.low, k.width, k.own);
    Outer<double> o;
    Outer<int> i;
    printf("%.1f %d %d\n", o.sum(), i.sum(), i.four.times);
    return 0;
}
