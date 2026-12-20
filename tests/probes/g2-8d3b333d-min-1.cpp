#include <cstdio>
#include <utility>
static int copies, moves;
struct Cnt {
    int v;
    Cnt(int x) : v(x) {}
    Cnt(const Cnt &o) : v(o.v) { copies++; }
    Cnt(Cnt &&o) : v(o.v) { moves++; }
};
int main() {
    std::pair<Cnt, int> k(Cnt(3), 4);
    std::printf("c%d m%d\n", copies, moves);
    return 0;
}
