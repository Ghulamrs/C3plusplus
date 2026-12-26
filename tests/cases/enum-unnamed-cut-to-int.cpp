// Microsoft's ABI: an enumeration of a class template with no enum-base is int under every binding, each value cut to it - Itanium's
// rule is enum-unnamed-wider's. The expected output is cl's: clang for this target widens it inside a template.
#include <cstdio>
template <unsigned long long N> struct Limits {
    enum { One = 1, Most = N };
    enum Named { First = 2, Last = N };
    long long half() const { return Most / 2; }
    bool wraps() const { return One - 2 < 0; }
    bool above() const { return Most > 0 && One < Most; }
    int bits() const { int n = 0; for (unsigned long long v = Most; v != 0; v >>= 1) n++; return n; }
    unsigned long long next() const { return Most - One; }
    double real() const { double d = Most; return d; }
    int pick(bool b) const { return (b ? Most : One) > 5 ? 1 : 0; }
    int last() const { return static_cast<unsigned long long>(Last) == N ? 1 : 0; }
    unsigned size() const { return sizeof(Most) + sizeof(One); }
    bool autos() const { auto m = Most; return m > 0 && sizeof(m) == sizeof(Most); }
};
template <unsigned long long N> void show() {
    Limits<N> l;
    std::printf("%lld %d %d %d %llu %.0f %d %d %d %u %d\n", l.half(), l.wraps(), l.above(), l.bits(), l.next(), l.real(),
                l.pick(true), l.pick(false), l.last(), l.size(), l.autos());
}
int main() {
    show<9>();
    show<3000000000ULL>();
    show<5000000000ULL>();
    show<18446744073709551615ULL>();
    return 0;
}
