#include <cstdio>
template <bool B, class T = void> struct when {};
template <class T> struct when<true, T> { typedef T type; };
template <class U> struct to_long {
    static char test(long);
    static int test(...);
    static const bool value = sizeof(test(static_cast<U>(0))) == 1;
};
struct D { int v; D(int x) : v(x) {} };
template <class U, class = typename when<to_long<U>::value>::type> int pick(U u) { return int(u) + 1; }
int main() {
    D d(41);
    std::printf("%d %d\n", pick(d.v), pick(short(7)));
}
