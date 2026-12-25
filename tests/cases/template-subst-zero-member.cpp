// `Tag<0>::plus(k)` in a template's body, Tag<0> an explicit specialization, beside a Tag<1> made from the definition: the call is
// the specialization's own, though the definition is read with its value parameter standing as 0.
extern "C" int printf(const char *, ...);

template <int N> struct Tag {
    static int plus(int k) { return k + 10 * N; }
    static int twice(int k) { return plus(plus(k)); }
};
template <> struct Tag<0> { static int plus(int k) { return k + 1; } static int twice(int k) { return plus(k) + 1; } };
template <bool B> struct Flag { static int of(int k) { return k * 2; } int own(int k) const { return of(k) + 1; } };
template <> struct Flag<false> { static int of(int k) { return k * 3; } int own(int k) const { return of(k) + 2; } };

template <class T> int both(T k) { return Tag<0>::plus(3) * 1000 + Tag<1>::plus(3) * 10 + (int)k; }
template <class T> int again(T k) { return Tag<2>::twice(1) * 100 + Tag<0>::twice(1) + (int)k; }
template <class T> int flags(T k) { Flag<true> t; Flag<false> f; return t.own(4) * 100 + f.own(4) + (int)k; }

int main() {
    printf("%d %d %d\n", both(1), again(2), flags(3));
    printf("%d %d %d\n", both('\1'), again(2.5), flags((short)3));
    return 0;
}
