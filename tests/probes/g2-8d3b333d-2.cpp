#include <cstdio>
#include <string>
#include <utility>
#include <vector>
#include <map>
static int copies, dtors;
struct Cnt { int v; Cnt(int x = 0) : v(x) {} Cnt(const Cnt &o) : v(o.v) { copies++; } ~Cnt() { dtors++; } };
struct FromCnt { int w; FromCnt(const Cnt &c) : w(c.v * 2) {} };
int main() {
    {
        std::pair<const Cnt, int> k(Cnt(4), 4);
        copies = 0;
        std::pair<Cnt, int> p(k);
        std::pair<Cnt, long> q(p);
        std::pair<FromCnt, double> r(p);
        std::pair<const Cnt, Cnt> kk(Cnt(1), Cnt(2));
        std::pair<Cnt, Cnt> pp(kk);
        std::printf("%d %d %d %d %d c%d\n", p.first.v, (int)q.second, r.first.w, pp.first.v, pp.second.v, copies);
    }
    std::printf("d%d\n", dtors > 0);
    std::string s("val");
    std::vector<std::pair<std::string, std::string> > v;
    v.push_back(std::make_pair("k", s));
    std::pair<const char *, std::string> c("wide", std::string("pair"));
    std::pair<std::string, std::string> w(c);
    std::map<std::string, int> m; m["a"] = 1; m["b"] = 2;
    std::vector<std::pair<std::string, int> > pv(m.begin(), m.end());
    std::pair<std::pair<std::string, int>, std::string> nest(pv[1], "n");
    std::pair<std::pair<std::string, long>, std::string> nest2(nest);
    std::printf("%s %s %s %s %s %d %s %ld\n", v[0].first.c_str(), v[0].second.c_str(), w.first.c_str(), w.second.c_str(), pv[0].first.c_str(), pv[1].second, nest2.first.first.c_str(), nest2.first.second);
    return 0;
}
