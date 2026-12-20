#include <cstdio>
struct P { int a; double b; };
struct C { char c; unsigned u; float f; };
template <class T> int pick(T t) { P p = P{1, t}; return (int)p.b; }
template <class T> int chr(T t) { C c = C{'a', 7u, t}; return (int)c.f; }
template <class T, class U> int both(T t, U u) { C c = C{t, u, 1.5f}; return c.c + (int)c.u; }
int main() {
    printf("%d %d %d\n", pick(2.5), pick(1.25), pick(4.5));
    printf("%d %d\n", chr(1.5f), both('c', 9u));
    return 0;
}
