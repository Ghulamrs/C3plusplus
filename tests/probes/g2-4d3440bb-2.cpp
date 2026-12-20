#include <cstdio>
#include <map>
#include <string>
#include <unordered_map>
static int tmpD, made;
struct Tmp { int v; Tmp(int x = 4) : v(x) {} ~Tmp() { tmpD++; } };
struct Named { std::string s; int at; Named(std::string n = "dflt", int a = 2) : s(n), at(a) { made++; } };
struct FromTmp { int v; FromTmp(const Tmp &t = Tmp(), int k = 1) : v(t.v + k) { made++; } };
struct Expl { int v; explicit Expl(int a = 3, long b = 4) : v(a * (int)b) {} };
struct Ptrs { const char *p; int *q; Ptrs(const char *s = "lit", int *z = 0) : p(s), q(z) {} };
struct Dbl { double d; float f; Dbl(double x = 1.5, float y = 2.5f) : d(x), f(y) {} };
int main() {
    std::map<int, Named> a;
    a[1].at += 5; a[2];
    std::map<long long, FromTmp> b;
    b[5]; b[6].v += 10;
    std::map<std::string, Expl> c;
    c["k"];
    std::unordered_map<int, Ptrs> d;
    d[3];
    std::map<char, Dbl> e;
    e['x'].d += 1;
    std::printf("%s %d %s %d %d %d %d %s %d %g %g m%d t%d\n", a[1].s.c_str(), a[1].at, a[2].s.c_str(), b[5].v, b[6].v, c["k"].v, (int)c.size(), d[3].p, d[3].q == 0,
                e['x'].d, (double)e['x'].f, made, tmpD);
    return 0;
}
