#include <cstdio>
struct Base { static int who() { return 1; } };
struct Derived : Base { static int who() { return 2; } };
int main() {
    std::printf("%d\n", Derived::Base::who());
    return 0;
}
