#include <cstdio>
template <int N> struct Tag { enum { value = N }; };
template <class T> int byT(int n) { switch (n) { case T::value: return 1; case T::value + 1: return 2; case 100: return 3; default: return 0; } }
template <int N> int byN(int n) { switch (n) { case N: return 1; case N * 2: return 2; case 1: return 3; default: return 0; } }
template <class T> int cond(T t) { switch (t) { case 1: return 10; case 2: return 20; default: return 30; } }
template <class T> int condSize(int n) { switch (sizeof(T)) { case 1: return n; case 4: return n * 4; case 8: return n * 8; default: return -1; } }
template <class T> int both(T t, int n) { int r = 0; switch (n) { case 1: switch (t) { case 1: r = 11; break; default: r = 12; } break; case 2: r = (int)sizeof(T); } return r; }
enum Small : char { s1 = 1, s2 = 2 };
int main() {
    printf("%d %d %d %d\n", byT<Tag<5> >(5), byT<Tag<5> >(6), byT<Tag<99> >(100), byT<Tag<7> >(5));
    printf("%d %d %d %d\n", byN<5>(5), byN<5>(10), byN<3>(1), byN<3>(4));
    printf("%d %d %d %d %d\n", cond(1), cond(2LL), cond('\2'), cond(s1), cond(true));
    printf("%d %d %d %d\n", condSize<char>(3), condSize<int>(3), condSize<double>(3), condSize<short>(3));
    printf("%d %d %d %d\n", both(1, 1), both(2L, 1), both('a', 2), both(s2, 2));
    return 0;
}
