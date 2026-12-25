// A static member function of a class template-id called as an expression statement, `Sel<(N > 3)>::s(k);`: with no `typename` the
// name is no type ([temp.res]/3), so this is no declaration of k, and the `>` in the parentheses closes no list ([temp.arg]/3).
#include <cstdio>
template <bool B> struct Sel { static int s(int k) { std::printf("s %d\n", k); return k; } };
template <> struct Sel<false> { static int s(int k) { std::printf("none %d\n", k); return -k; } };
template <int N> int f(int k) { Sel<(N > 3)>::s(k); return k; }
int main() {
    std::printf("%d\n", f<4>(7));
    std::printf("%d\n", f<2>(8));
    Sel<(sizeof(int) > 1)>::s(9);
    return 0;
}
