#include <cstdio>
static int copies;
struct Key { int k; Key(int x) : k(x) {} Key(const Key &o) : k(o.k) { copies++; } };
struct Grid { int byKey(Key k) const { return k.k; } };
int free1(Key k) { return k.k; }
int main() {
    Grid g;
    int a = g.byKey(2);
    int c1 = copies;
    int b = free1(3);
    std::printf("%d %d c%d c%d\n", a, b, c1, copies);
    return 0;
}
