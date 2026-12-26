// A class template's own member initialisers read for the constructor nobody wrote: a partial specialization's over its own parameters, a pack's
// size, a class member beside them, a base's, a braced one, and the one of a nested class.
extern "C" int printf(const char *, ...);

struct Money {
    int cents;
    Money() : cents(1) {}
};

template <class T, int N> struct Slot { T low = T(N); int width = N; };
template <class U, int N> struct Slot<U *, N> {
    U held = U(N + 1);
    int wide = sizeof(U) > 1;
    struct Inner { U twice = U(N) * 2; int size = sizeof(U) == 1 ? N : -N; };
    Inner inner;
};

template <class... Ts> struct Row { int count = sizeof...(Ts); unsigned wide = sizeof...(Ts) > 2 ? 7u : 3u; };

template <class T, class C> struct Purse { T all = T(7); C none; int mark{sizeof(T) > 100 ? 1 : 2}; };
template <class T, int N> struct Kept : Slot<T, N> { T own = T(N) * 2; };

template <class T> struct Outer {
    struct Part { T part = T(sizeof(T) > 4 ? 4 : 5); int times = sizeof(T) > 4 ? 8 : 10; };
    Part four;
    T sum() const { Part five; return four.part + five.part + T(five.times); }
};

int main() {
    Slot<short, 3> plain;
    Slot<char *, 64> narrow;
    Slot<double *, 2> wide;
    printf("%d %d\n", plain.low, plain.width);
    printf("%c %d %d %d\n", narrow.held, narrow.wide, (int)(unsigned char)narrow.inner.twice, narrow.inner.size);
    printf("%.1f %d %.1f %d\n", wide.held, wide.wide, wide.inner.twice, wide.inner.size);
    Row<> r0;
    Row<int, char, long> r3;
    printf("%d %u %d %u\n", r0.count, r0.wide, r3.count, r3.wide);
    Purse<short, Money> p;
    printf("%d %d %d\n", p.all, p.none.cents, p.mark);
    Kept<int, 6> k;
    printf("%d %d %d\n", k.low, k.width, k.own);
    Outer<double> o;
    Outer<int> i;
    printf("%.1f %d %d\n", o.sum(), i.sum(), i.four.times);
    return 0;
}
