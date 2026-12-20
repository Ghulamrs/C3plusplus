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
struct Arr { int a[3]; Cnt c[2]; };
int main() {
    {
        Arr r; r.a[2] = 9;
        std::pair<long, Arr> s(5L, std::move(r));
        std::printf("%d %d %d c%d m%d\n", s.second.a[2], s.second.c[1].v, r.c[0].v, copies, moves);
    }
    std::printf("d%d\n", dtors);
    return 0;
}
