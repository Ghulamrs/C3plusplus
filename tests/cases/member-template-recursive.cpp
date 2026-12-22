// A member template that calls itself at its own arguments: the call inside the body is to the declaration the
// instantiation registered, not a second definition (was refused "'Walker::rec<int>' is defined twice").
#include <cstdio>
struct Walker {
    int total;
    template <class T> int rec(T n) const { return n <= 0 ? 0 : static_cast<int>(n) + rec(n - 1); }
    template <class T> static long fact(T n) { return n < 2 ? 1 : n * fact(n - 1); }
    template <class T> void fill(T *p, int n) { if (n == 0) return; *p = static_cast<T>(total++); fill(p + 1, n - 1); }
    template <class T> bool even(T n) const { return n == 0 ? true : odd(n - 1); }
    template <class T> bool odd(T n) const { return n == 0 ? false : even(n - 1); }
};
int main() {
    Walker w = { 3 };
    char s[3];
    w.fill(s, 3);
    std::printf("%d %d %d\n", w.rec(4), w.rec(3L), w.total);
    std::printf("%d %d %d\n", s[0], s[1], s[2]);
    std::printf("%d %d %d\n", static_cast<int>(Walker::fact(5)), w.even(6), w.odd(6));
    return 0;
}
