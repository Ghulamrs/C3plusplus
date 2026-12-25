// The enumeration of a template over its parameters: int under one binding and wider under another ([dcl.enum]/6), in a class, in a
// function's block, named and not, and one wide under every binding.
extern "C" int printf(const char *, ...);
const char *k(int) { return "int"; }
const char *k(unsigned) { return "unsigned"; }
const char *k(long) { return "signed wide"; }
const char *k(unsigned long) { return "unsigned wide"; }
const char *k(long long) { return "signed wide"; }
const char *k(unsigned long long) { return "unsigned wide"; }

template <long long N> struct Limit {
    enum Bound { Zero = 0, Least = 1, Most = N };
    Bound held;
    explicit Limit(Bound b);
    bool over() const { return held > Zero; }
    int bytes() const { return sizeof(Bound); }
    const char *kind() const { return k(Least); }
};
template <long long N> Limit<N>::Limit(Bound b) : held(b) {}

template <class T> struct Shift {
    enum { One = 1, Bit = static_cast<long long>(sizeof(T)) << 29, After = Bit + 1, Last };
    static int bytes() { return sizeof(Bit); }
    static const char *kind() { return k(One); }
    static bool up() { return After > Bit && Last > After; }
};

template <class T, T V> struct Value {
    enum { v = V, next };
    static const char *kind() { return k(v); }
};

template <class T> struct Always {
    enum Mask { Clear = 0, Set = 0x80000000u };
    Mask m;
    bool test(Mask with) const { return (m & with) != 0 && m > 0; }
};

template <class T> int local(T) {
    enum K { A = sizeof(T), B = 4000000000u };
    K v = B;
    return v > 0 ? static_cast<int>(sizeof v) : -1;
}

template <long long N> const char *block() {
    enum { Low = 1, High = N };
    return k(Low);
}

template <class C> const char *outside() { return k(C::Least); }

int main() {
    Limit<5> a(Limit<5>::Most);
    Limit<3000000000LL> b(Limit<3000000000LL>::Most);
    Limit<5000000000LL> c(Limit<5000000000LL>::Most);
    Limit<-7> d(Limit<-7>::Most);
    printf("%d %d %d %d\n", a.over(), b.over(), c.over(), d.over());
    printf("%d %d %d %d\n", a.bytes(), b.bytes(), c.bytes(), d.bytes());
    printf("%s %s %s %s\n", a.kind(), b.kind(), c.kind(), d.kind());
    printf("%d %d %d\n", (int)sizeof(a), (int)sizeof(b), (int)sizeof(c));
    printf("%d %d %d\n", Shift<char>::bytes(), Shift<int>::bytes(), Shift<double>::bytes());
    printf("%s %s %s\n", Shift<char>::kind(), Shift<int>::kind(), Shift<double>::kind());
    printf("%d %d %d\n", Shift<char>::up(), Shift<int>::up(), Shift<double>::up());
    printf("%s %s %s\n", Value<int, 7>::kind(), Value<unsigned, 4000000000u>::kind(), Value<long long, 5000000000LL>::kind());
    printf("%d\n", Value<unsigned, 4294967295u>::next > Value<unsigned, 4294967295u>::v);
    Always<int> w;
    w.m = Always<int>::Set;
    printf("%d %d\n", w.test(Always<int>::Set), w.test(Always<int>::Clear));
    printf("%d %d\n", local('a'), local(1.5));
    printf("%s %s %s\n", block<3>(), block<4000000000LL>(), block<-4000000000LL>());
    printf("%s %s\n", outside<Limit<5> >(), outside<Limit<5000000000LL> >());
    return 0;
}
