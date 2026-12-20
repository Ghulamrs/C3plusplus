// A forwarded string literal decays to a pointer whole: the address of a 1-, 2- or 3-byte array is a pointer's width
// like any other. The C6000 selection narrowed it to the array's size (tms6747, the TI runtime's leg).
#include <cstdio>
#include <utility>

static int length(const char *s) {
    int n = 0;
    while (s[n] != 0) n++;
    return n;
}

template <class A> int through(A &&a) { return length(std::forward<A>(a)); }
template <class A> char first(A &&a) { const char *s = std::forward<A>(a); return s[0]; }

int main() {
    std::printf("%d %d %d %d %c %c\n", through(""), through("x"), through("xy"), through("xyz"), first("k"), first("mn"));
    return 0;
}
