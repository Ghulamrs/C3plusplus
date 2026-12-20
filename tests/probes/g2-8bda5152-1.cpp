#include <cstdio>
#include <string>
#include <map>
#include <vector>
#include <memory>
static int copies, moves, dtors;
struct Cnt {
    int v;
    Cnt(int x = 0) : v(x) {}
    Cnt(const Cnt &o) : v(o.v) { copies++; }
    Cnt(Cnt &&o) : v(o.v) { o.v = -1; moves++; }
    ~Cnt() { dtors++; }
};
struct CopyOnly { int v; CopyOnly(int x = 0) : v(x) {} CopyOnly(const CopyOnly &o) : v(o.v) { copies += 100; } };
template <class A> static Cnt local(const A &a) { Cnt t; t.v = (int)a.size(); return t; }
template <class A> static Cnt branch(const A &a) { Cnt t(1), u(2); if (a.size() > 2) return t; return u; }
template <class A> static Cnt constLocal(const A &a) { const Cnt t((int)a.size()); return t; }
template <class A> static Cnt staticLocal(const A &a) { static Cnt t(7); t.v += (int)a.size(); return t; }
template <class A> static CopyOnly copyOnly(const A &a) { CopyOnly t; t.v = (int)a.size(); return t; }
template <class A> static std::string str(const A &a) { std::string t("n"); t += (char)('0' + a.size()); return t; }
template <class A> static std::map<int, std::string> mp(const A &a) { std::map<int, std::string> t; t[(int)a.size()] = "v"; return t; }
template <class A> static std::unique_ptr<Cnt> up(const A &a) { std::unique_ptr<Cnt> t(new Cnt((int)a.size())); return t; }
int main() {
    std::vector<char> a(3);
    { Cnt r = local(a); std::printf("%d c%d m%d d%d\n", r.v, copies, moves, dtors); }
    { Cnt r = branch(a); std::printf("%d c%d m%d d%d\n", r.v, copies, moves, dtors); }
    { Cnt r = constLocal(a); std::printf("%d c%d m%d d%d\n", r.v, copies, moves, dtors); }
    { Cnt r = staticLocal(a); Cnt s = staticLocal(a); std::printf("%d %d c%d m%d d%d\n", r.v, s.v, copies, moves, dtors); }
    { CopyOnly r = copyOnly(a); std::printf("%d c%d\n", r.v, copies); }
    std::unique_ptr<Cnt> p = up(a);
    std::printf("%s %s %d d%d\n", str(a).c_str(), mp(a)[3].c_str(), p->v, dtors);
    return 0;
}
