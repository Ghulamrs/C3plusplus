#include <cstdio>
struct V { int v; V() : v(1) {} virtual ~V() {} };
struct A : virtual V { int a; A() : a(2) {} };
struct B : virtual V { int b; B() : b(3) {} };
struct C : A, B { int c; C() : c(4) {} };
struct E : virtual C { int e; E() : e(5) {} };
int main() {
    E e;
    V *pv = &e;
    printf("%d %d\n", pv->v, e.a + e.e);
    return 0;
}
