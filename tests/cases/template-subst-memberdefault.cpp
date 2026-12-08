// R5 (m8r5d26): a member template's type default, read once in its class and made under the binding, not replayed.
#include <stdio.h>

template <bool B, class T = void> struct EnableIf {};
template <class T> struct EnableIf<true, T> { typedef T type; };
template <class A, class B> struct Same { static const bool value = false; };
template <class A> struct Same<A, A> { static const bool value = true; };

template <class T> struct Box {
    T v;
    template <class U, class = typename EnableIf<!Same<U, T>::value>::type> int other(U u) const { return static_cast<int>(u) + 100; }
    template <class U, class R = T> R as(U u) const { return static_cast<R>(u) + v; }
    template <class U, class P = U *> int size(U) const { return static_cast<int>(sizeof(P)); }
};

struct Plain {
    template <class U, class W = long long> int width(U) const { return static_cast<int>(sizeof(W)) + static_cast<int>(sizeof(U)); }
    template <class U, class V = const U &> int ref(U u) const { V r = u; return static_cast<int>(r) * 2; }
};

int main() {
    Box<int> b;
    b.v = 5;
    Box<double> d;
    d.v = 0.5;
    printf("%d %d\n", b.other(2.0), d.other(3));
    printf("%d %d\n", b.as(7), static_cast<int>(d.as(2) * 10));
    printf("%d %d\n", b.size('c') == static_cast<int>(sizeof(char *)), d.size(1) == static_cast<int>(sizeof(int *)));
    Plain p;
    printf("%d %d %d\n", p.width('a'), p.width(1), p.ref(21));
    return 0;
}
