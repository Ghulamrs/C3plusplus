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
struct Arr { int a[3]; Cnt c[2]; };
struct WithDtor { int x; ~WithDtor() { dtors += 100; } };
int main() {
    {
        Agg g; g.x = 7;
        std::pair<const unsigned, Agg> p(3u, static_cast<Agg &&>(g));
        std::printf("%d %d %d c%d m%d\n", p.second.x, p.second.c.v, g.c.v, copies, moves);
        std::pair<int, Agg> q(4, std::move(p.second));
        std::printf("%d %d c%d m%d\n", q.second.c.v, p.second.c.v, copies, moves);
        Arr r; r.a[2] = 9;
        std::pair<long, Arr> s(5L, std::move(r));
        std::printf("%d %d %d c%d m%d\n", s.second.a[2], s.second.c[1].v, r.c[0].v, copies, moves);
    }
    std::printf("d%d\n", dtors);
    dtors = 0;
    {
        WithDtor w; w.x = 3;
        std::pair<int, WithDtor> t(1, static_cast<WithDtor &&>(w));
        std::pair<const int, WithDtor> u(2, WithDtor());
        std::printf("%d %d\n", t.second.x, u.first);
    }
    std::printf("d%d\n", dtors);
    return 0;
}
