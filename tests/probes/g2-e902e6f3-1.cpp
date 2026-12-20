#include <cstdio>
#include <vector>
#include <string>
#include <utility>
static int eqs, lts, copies;
struct Key {
    int a, b;
    bool operator==(const Key &o) const { eqs++; return a == o.a && b == o.b; }
    bool operator<(const Key &o) const { lts++; return a < o.a || (a == o.a && b < o.b); }
};
struct Free { int v; };
bool operator==(const Free &x, const Free &y) { eqs += 10; return x.v == y.v; }
bool operator!=(const Free &x, const Free &y) { return !(x == y); }
struct ByVal { int v; ByVal(int x) : v(x) {} ByVal(const ByVal &o) : v(o.v) { copies++; } bool operator==(ByVal o) const { return v == o.v; } };
struct Conv { int v; operator int() const { return v; } };
int main() {
    std::vector<Key> x, y;
    Key k = { 1, 2 }, k2 = { 1, 3 };
    x.push_back(k); x.push_back(k2); y.push_back(k); y.push_back(k);
    int r1 = (x == y) * 100 + (x != y) * 10 + (y < x);
    std::vector<Free> f1(2), f2(2);
    f1[0].v = f2[0].v = 1; f1[1].v = 2; f2[1].v = 2;
    int r2 = (f1 == f2) * 10 + (f1 != f2);
    std::vector<ByVal> b1(3, ByVal(4)), b2(3, ByVal(4));
    copies = 0;
    int r3 = b1 == b2;
    int c3 = copies;
    std::vector<Conv> c1(2), c2(2);
    c1[0].v = c2[0].v = 5; c1[1].v = 6; c2[1].v = 7;
    int r4 = (c1 == c2) * 10 + (c1 < c2);
    std::vector<std::pair<int, std::string> > p1(1, std::make_pair(1, std::string("a"))), p2(1, std::make_pair(1, std::string("b")));
    std::vector<std::vector<Key> > vv1(1, x), vv2(1, y);
    int r5 = (p1 == p2) * 1000 + (p1 < p2) * 100 + (vv1 == vv2) * 10 + (vv2 < vv1);
    std::printf("%d %d %d c%d %d %d e%d l%d\n", r1, r2, r3, c3, r4, r5, eqs, lts);
    return 0;
}
