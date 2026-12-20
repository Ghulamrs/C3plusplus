#include <cstdio>
#include <map>
#include <utility>
static int copies, moves;
struct Cnt { int v; Cnt() : v(1) {} Cnt(const Cnt &o) : v(o.v) { copies++; } Cnt(Cnt &&o) : v(o.v) { o.v = 0; moves++; } };
struct Facts { int lo, hi; const char *name; };
struct Holds { Cnt c; int x; };
struct Nested { Facts f; Holds h; double d; };
int main() {
    Facts f = { 2, 7, "range" };
    std::pair<const unsigned, Facts> p(3u, static_cast<Facts &&>(f));
    std::pair<int, Facts> q(4, Facts());
    std::pair<const long, Facts> r(5L, std::move(f));
    std::map<int, Facts> m;
    m[1].hi = 9; m[1].name = "m";
    Nested n; n.f = f; n.h.x = 6; n.d = 2.5;
    std::pair<int, Nested> pn(1, static_cast<Nested &&>(n));
    std::map<long long, Holds> mh;
    mh[2].x = 8;
    int c1 = copies, m1 = moves;
    std::printf("%u %d %s %d %d %s %d %s %d %g %d %d c%d m%d\n", p.first, p.second.hi, p.second.name, q.second.hi, r.second.lo, r.second.name, m[1].hi, m[1].name,
                pn.second.h.x, pn.second.d, pn.second.h.c.v, mh[2].x, c1, m1);
    return 0;
}
