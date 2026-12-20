#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <utility>
static int eqs;
struct Key { int a; bool operator==(const Key &o) const { eqs++; return a == o.a; } bool operator<(const Key &o) const { return a < o.a; } };
template <class I> bool same(I a, I b) { return *a == *b; }
template <class I> bool differ(I a, I b) { return *a != *b; }
template <class I> bool lessI(I a, I b) { return *a < *b; }
template <class I, class V> bool isv(I a, const V &v) { return *a == v; }
template <class I, class V> bool visv(const V &v, I a) { return v == *a; }
int main() {
    std::map<int, Key> a, b;
    Key k1 = { 1 }, k2 = { 2 };
    a[1] = k1; a[3] = k2; b[1] = k1; b[3] = k2;
    int r1 = (a == b) * 10;
    b[3] = k1;
    r1 += (a == b) + (a != b) * 100;
    std::map<std::string, std::vector<int> > m1, m2;
    m1["x"].push_back(1); m2["x"].push_back(1);
    int r2 = (m1 == m2) * 10;
    m2["x"].push_back(2);
    r2 += (m1 == m2) + (m1 < m2) * 100;
    std::set<Key> s1, s2;
    s1.insert(k1); s2.insert(k1); s1.insert(k2);
    std::set<std::pair<int, Key> > ps1, ps2;
    ps1.insert(std::make_pair(1, k1)); ps2.insert(std::make_pair(1, k2));
    int r3 = (s1 == s2) * 1000 + (s1 != s2) * 100 + (ps1 == ps2) * 10 + (ps1 < ps2);
    std::pair<const int, Key> pv(1, k1);
    int r4 = same(a.begin(), b.begin()) * 10000 + differ(a.begin(), b.begin()) * 1000 + lessI(a.begin(), ++a.begin()) * 100 + isv(a.begin(), pv) * 10 + visv(pv, ++b.begin());
    std::printf("%d %d %d %d e%d\n", r1, r2, r3, r4, eqs);
    return 0;
}
