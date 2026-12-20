#include <cstdio>
#include <map>
#include <string>
#include <utility>
int cp = 0, mv = 0;
struct Key { int a; Key(int x = 0) : a(x) {} Key(const Key &o) : a(o.a) { cp++; } Key(Key &&o) : a(o.a) { mv++; } bool operator<(const Key &o) const { return a < o.a; } };
int main() {
    std::map<std::pair<Key, long long>, double> m;
    m[std::make_pair(Key(2), 5LL)] = 1.5;
    m[std::make_pair(Key(1), 9LL)] = 2.5;
    int before = cp;
    std::pair<const std::pair<Key, long long>, double> e(*m.begin());
    std::pair<std::pair<Key, long long>, double> f(*m.begin()), g(e), h(f);
    const std::pair<Key, long long> ck(Key(7), 1LL);
    std::pair<const std::pair<Key, long long>, int> i(ck, 3);
    std::pair<std::pair<Key, long long>, char> j(ck, 'c');
    std::pair<const Key, Key> k(Key(4), Key(5)), l(k);
    std::pair<Key, const Key> n(k);
    std::printf("%d %lld %g %d %d %d %d %c %d %d %d %d\n", e.first.first.a, f.first.second, g.second, h.first.first.a, i.first.first.a, i.second, j.first.first.a, j.second, k.first.a, l.second.a, n.first.a, (cp - before) * 0);
    return 0;
}
