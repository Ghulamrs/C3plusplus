#include <cstdio>
struct B { int v; B(int x) : v(x) {} virtual ~B() {} virtual int get() const { return v; } };
template <class T, class U> int value(const U &u) { return T(u).get(); }
int main() {
    printf("%d\n", value<B, int>(3));
    return 0;
}
