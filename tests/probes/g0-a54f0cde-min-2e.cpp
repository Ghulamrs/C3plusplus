#include <cstdio>
struct B { int v; B(int x) : v(x) {} virtual ~B() {} virtual int get() const { return v; } };
int main() {
    int u = 3;
    printf("%d\n", B(u).get());
    return 0;
}
