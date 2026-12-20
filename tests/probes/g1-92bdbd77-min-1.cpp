#include <cstdio>
struct Tr { int v; Tr(int x = 0) : v(x) {} };
struct Pad { int call; Tr pad; Tr second; };
static int sumRef(const Pad &p) { return p.call + p.pad.v + p.second.v; }
int main() {
    Tr t(5);
    std::printf("%d\n", sumRef(Pad{2, t}));
    return 0;
}
