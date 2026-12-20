#include <cstdio>
int copies = 0, moves = 0, dtors = 0;
struct Tr {
    int v;
    Tr(int x = 0) : v(x) {}
    Tr(const Tr &o) : v(o.v) { ++copies; }
    Tr(Tr &&o) : v(o.v) { ++moves; o.v = -1; }
    ~Tr() { ++dtors; }
};
struct Pad { int call; Tr pad; };
static int sum(Pad p) { return p.call + p.pad.v; }
int main() {
    Tr t(5);
    int n = sum(Pad{2, t});
    std::printf("%d copies=%d moves=%d dtors=%d\n", n, copies, moves, dtors);
    return 0;
}
