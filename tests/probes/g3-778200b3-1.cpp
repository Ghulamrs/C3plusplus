#include <cstdio>
#include <deque>
#include <string>
#include <vector>
int built = 0, cp = 0, mv = 0, gone = 0;
struct Cnt { int v; Cnt() : v(0) { built++; } Cnt(int a, int b) : v(a * 10 + b) { built++; } Cnt(const Cnt &o) : v(o.v) { cp++; } Cnt(Cnt &&o) : v(o.v) { o.v = -1; mv++; } ~Cnt() { gone++; } };
struct Ref { Ref(int &r, const std::string &s, Cnt c, double d) : v(r * 1000 + (int)s.size() * 100 + c.v + (int)d) { r++; } int v; };
struct Five { Five(char a, short b, int c, long d, long long e) : s(a + b + c + d + e) {} long long s; };
struct Exp { explicit Exp(long x) : v(x) {} long v; };
int main() {
    int alive;
    {
        std::vector<Cnt> v; v.reserve(8); v.emplace_back(); v.emplace_back(3, 4); Cnt c(5, 6); v.emplace_back(c); v.emplace_back(std::move(c)); v.emplace_back(Cnt(7, 8));
        std::deque<Cnt> d; d.emplace_back(1, 2); d.emplace_back(); d.emplace_back(v[1]);
        int r = 2; std::string s("abc"); std::vector<Ref> rv; rv.emplace_back(r, s, v[1], 9.5); rv.emplace_back(r, "zz", Cnt(1, 1), 2);
        std::vector<Exp> ev; ev.emplace_back(7); ev.emplace_back('a'); std::vector<std::string> sv; sv.emplace_back(3, 'x'); sv.emplace_back("lit"); sv.emplace_back(s); sv.emplace_back();
        std::vector<double> dv; dv.emplace_back(1); dv.emplace_back(2.5f); dv.emplace_back(); std::deque<long long> ld; ld.emplace_back(1 << 20); ld.emplace_back('b');
        std::vector<std::pair<int, std::string> > pv; pv.emplace_back(4, "four"); pv.emplace_back(5, s);
        std::vector<std::vector<int> > vv; vv.emplace_back(3, 9); vv.emplace_back();
        std::printf("%d %d %d %d %d %d %d %d %d %d %d %ld %ld %s%s%s%d %g %g %g %lld %lld %s %d %d %d\n", (int)v.size(), v[1].v, v[2].v, v[3].v, v[4].v, c.v, d[0].v, d[2].v, rv[0].v, rv[1].v, r, ev[0].v, ev[1].v,
            sv[0].c_str(), sv[1].c_str(), sv[2].c_str(), (int)sv[3].size(), dv[0], dv[1], dv[2], ld[0], ld[1], pv[0].second.c_str(), pv[1].first, (int)vv[0].size(), (int)vv[1].size());
        alive = built + cp + mv - gone;
    }
    std::printf("%d %d %d\n", built, alive, built + cp + mv - gone);
    return 0;
}
