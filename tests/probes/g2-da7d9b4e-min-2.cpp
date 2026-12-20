#include <cstdio>
#include <utility>
static int copies, moves, dtors;
struct Cnt {
    int v;
    Cnt() : v(1) {}
    Cnt(const Cnt &o) : v(o.v) { copies++; }
    Cnt(Cnt &&o) : v(o.v) { o.v = 0; moves++; }
    ~Cnt() { dtors++; }
};
struct Agg { Cnt c; int x; };
int main() {
    {
        Agg g; g.x = 7;
        std::pair<const unsigned, Agg> p(3u, static_cast<Agg &&>(g));
        std::printf("%d %d %d c%d m%d\n", p.second.x, p.second.c.v, g.c.v, copies, moves);
    }
    std::printf("d%d\n", dtors);
    return 0;
}
