#include <cstdio>

int main() {
    struct S;
    S *p = 0;
    struct S { int v; };
    S s;
    s.v = 4;
    p = &s;
    {
        struct S { double d; };
        S inner = { 2.5 };
        std::printf("%g ", inner.d);
    }
    struct T;
    struct T *q = 0;
    struct T { int a, b; };
    T t = { 1, 2 };
    q = &t;
    std::printf("%d %d\n", p->v, q->a + q->b);
}
