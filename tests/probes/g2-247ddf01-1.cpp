#include <cstdio>
#include <unordered_map>
#include <unordered_set>
#include <map>
#include <set>
#include <utility>
static int order;
struct It { int *p; };
struct Wide { long a, b, c; };
template <class T> struct Tab {
    T d[4]; int n;
    Tab() : n(0) {}
    It insNew(const T &v) { d[n] = v; It i = { (int *)&d[n++] }; return i; }
    Wide wide(long x) { Wide w = { x, x + 1, x + 2 }; return w; }
    bool flag() { return n >= 0; }
    std::pair<It, bool> insert(const T &v) { return std::pair<It, bool>(insNew(v), true); }
    std::pair<It, bool> insert2(const T &v) { return std::pair<It, bool>(insNew(v), flag()); }
    std::pair<Wide, It> both(const T &v) { return std::pair<Wide, It>(wide(v), insNew(v)); }
    std::pair<Wide, Wide> ww(long x) { std::pair<Wide, Wide> r(wide(x), wide(x * 10)); return r; }
};
int main() {
    std::unordered_map<int, int> m;
    bool i1 = m.insert(std::pair<const int, int>(3, 4)).second;
    bool i2 = m.insert(std::pair<const int, int>(3, 5)).second;
    std::unordered_set<long> us;
    bool i3 = us.insert(7L).second, i4 = us.insert(7L).second;
    std::map<int, char> om; std::set<double> os;
    bool i5 = om.insert(std::make_pair(1, 'a')).second, i6 = om.insert(std::make_pair(1, 'b')).second, i7 = os.insert(1.5).second;
    int found = m.insert(std::pair<const int, int>(3, 9)).first->second;
    Tab<int> t;
    std::pair<It, bool> a = t.insert(5), b = t.insert2(6);
    std::pair<Wide, It> c = t.both(9);
    std::pair<Wide, Wide> w = t.ww(2);
    Tab<long long> tl;
    std::pair<It, bool> e = tl.insert2(1LL << 33);
    std::printf("%d%d%d%d%d%d%d %d %d %d %d %ld %d %ld %ld %d %d %d\n", i1, i2, i3, i4, i5, i6, i7, found, *a.first.p, b.second, *b.first.p, c.first.c, *c.second.p,
                w.first.b, w.second.c, e.second, (int)m.size(), order);
    return 0;
}
