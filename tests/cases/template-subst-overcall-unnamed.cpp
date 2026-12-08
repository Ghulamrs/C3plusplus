// R5 (m8r5e43): a member call on a class the read named over its parameter, in an unnamed namespace (internal, as the
// replay makes it: SsaLoops.cpp's place<>), and one taking a class (`a.compare(b)`, string's operator<: refused by name).
#include <stdio.h>

template <class C> struct Seq {
    C d[4];
    int n;
    Seq(C a, C b);
    int size() const { return n; }
    C at(int i) const { return d[i]; }
    int compare(const Seq &o) const { return n != o.n ? n - o.n : d[0] - o.d[0]; }
};
template <class C> Seq<C>::Seq(C a, C b) : n(2) { d[0] = a; d[1] = b; }

namespace {
template <class C> int lastOf(const Seq<C> &a) {
    const int n = a.size();
    return a.at(n - 1);
}
}
template <class C> bool before(const Seq<C> &a, const Seq<C> &b) { return a.compare(b) < 0; }

int main() {
    Seq<int> x(3, 7), y(4, 1);
    Seq<short> z(5, 9);
    printf("%d %d %d %d\n", lastOf(x), lastOf(z), before(x, y), before(y, x));
    return 0;
}
