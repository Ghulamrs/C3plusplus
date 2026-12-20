#include <cstdio>
struct Triv { int a; int b; };
struct Bag {
    Triv d[4]; int n;
    Bag() : n(0) {}
};
int main() {
    Bag bt;
    bt.d[0].b = 3;
    std::printf("%d\n", bt.n + bt.d[0].b);
    return 0;
}
