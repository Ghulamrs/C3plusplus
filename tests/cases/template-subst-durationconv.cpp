// R5 (m8r5e24): a converting constructor template whose `::` default folds through `||` (chrono's duration, Driver.cpp's timer).
#include <stdio.h>
#include <chrono>

template <bool B, class T = void> struct EnableIf {};
template <class T> struct EnableIf<true, T> { typedef T type; };
template <class T> struct IsF { static const bool value = false; };
template <> struct IsF<double> { static const bool value = true; };
template <int N> struct Den { typedef Den type; static const int den = N; };

template <class R, int P> struct Dur {
    R r;
    Dur(R x) : r(x) {}
    template <class R2, int P2, class = typename EnableIf<IsF<R>::value || (Den<P2>::type::den == 1 && !IsF<R2>::value)>::type>
    Dur(const Dur<R2, P2> &d) : r(static_cast<R>(d.r) * P2) {}
};

int main() {
    Dur<double, 1> a(Dur<int, 3>(4));
    Dur<int, 1> b(Dur<int, 1>(5));
    printf("%d %d\n", static_cast<int>(a.r), b.r);
    std::chrono::duration<double, std::milli> ms(std::chrono::seconds(2));
    printf("%d\n", static_cast<int>(ms.count()));
    return 0;
}
