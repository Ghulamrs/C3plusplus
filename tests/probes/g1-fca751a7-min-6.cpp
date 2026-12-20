#include <cstdio>
#include <vector>
static int bomb = 0;
struct Thrower { int k; Thrower() : k(++bomb) { if (k == 3) throw 3; } };
int main() {
    std::vector<Thrower> v;
    try { v.resize(4); } catch (int x) { std::printf("caught %d size=%d\n", x, (int)v.size()); }
    return 0;
}
