#include <cstdio>
struct B {}; struct D : B {}; struct X {};
struct Plain {
    static char test(B *);
    static long test(...);
    static const bool derived = sizeof(test(static_cast<D *>(0))) == 1;
    static const bool other = sizeof(test(static_cast<X *>(0))) == 1;
};
template <class From, class To>
struct converts {
    static char test(To *);
    static long test(...);
    static const bool value = sizeof(test(static_cast<From *>(0))) == 1;
};
int main() {
    std::printf("%d %d | %d %d %d\n", (int)Plain::derived, (int)Plain::other, (int)converts<D, B>::value,
                (int)converts<X, B>::value, (int)converts<B, B>::value);
}
