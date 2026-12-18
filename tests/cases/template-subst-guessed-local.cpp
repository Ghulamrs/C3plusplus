#include <cstdio>
struct Big { long a, b, c; };
struct Holder { long s; Holder(Big g, int k) : s(g.a + g.b + g.c + k) {} };
template <class T> long make(T g, int k) {
    Holder h(g, k);
    return h.s;
}
int main() { Big g = { 1, 2, 3 }; std::printf("%ld\n", make(g, 4)); }
