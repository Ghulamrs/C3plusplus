#include <cstdio>
struct P { int a; double b; };
template <class T> int pick(T t) { P p = P{t, 2.5}; return p.a; }
int main() {
    printf("%d\n", pick(3));
    return 0;
}
