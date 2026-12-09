// m8r5e48: `(long)(to - from)` in a function template over an iterator - on Itanium ptrdiff_t is long, a cast to its
// operand's own type (algorithm's distance), made from the typed tree; on Windows a real conversion.
#include <cstdio>

template <class It> long span(It from, It to) { return (long)(to - from); }
template <class It> long half(It from, It to) {
    const long n = (long)(to - from);
    return n / 2 + (long)(to - from) % 2;
}
template <class T> T twice(T a, T b) { return (T)(a + b) * 2; }

int main() {
    int a[7] = {1, 2, 3, 4, 5, 6, 7};
    const char *s = "abcdefghij";
    std::printf("%ld %ld %ld %ld\n", span(a, a + 7), span(s, s + 10), half(a, a + 7), half(s + 1, s + 10));
    std::printf("%d %ld\n", twice(3, 4), twice(5L, 6L));
    return 0;
}
