#include <cstdio>
#include <algorithm>
#include <vector>
#include <map>
#include <string>
struct ByLen { bool operator()(const std::string &a, const std::string &b) const { return a.size() < b.size() || (a.size() == b.size() && a < b); } };
struct Wrapped { struct Inner { static bool lt(long long a, long long b) { return b < a; } }; bool operator()(long long a, long long b) const { return Inner::lt(a, b); } };
union U { bool operator()(double a, double b) const { return a < b; } };
template <class K, class C> struct Sorted {
    std::vector<K> v;
    void add(const K &k) { C c; typename std::vector<K>::iterator i = v.begin(); while (i != v.end() && c(*i, k)) ++i; v.insert(i, k); }
    bool has(const K &k) const { C less; for (std::size_t i = 0; i < v.size(); i++) if (!less(v[i], k) && !less(k, v[i])) return true; return false; }
    static bool cmp(const K &a, const K &b) { C c1, c2; return c1(a, b) == c2(a, b) && c1(a, b); }
};
int main() {
    Sorted<std::string, ByLen> s; s.add("ccc"); s.add("a"); s.add("bb"); s.add("ab"); s.add("");
    Sorted<long long, Wrapped> w; for (long long i = 0; i < 5; i++) w.add(i * i % 7);
    Sorted<double, U> u; u.add(2.5); u.add(-1.0); u.add(0.5);
    std::map<std::string, int, ByLen> m; m["zz"] = 1; m["y"] = 2; m["xxx"] = 3;
    std::vector<int> x; x.push_back(3); x.push_back(1); x.push_back(2);
    std::printf("%s%s%s%s|%s| %lld%lld%lld%lld%lld %g %g %d %d %s %d\n", s.v[1].c_str(), s.v[2].c_str(), s.v[3].c_str(), s.v[4].c_str(), s.v[0].c_str(),
        w.v[0], w.v[1], w.v[2], w.v[3], w.v[4], u.v[0], u.v[2], (int)s.has("bb"), (int)w.has(5), m.begin()->first.c_str(), (int)Sorted<double, U>::cmp(1, 2));
    return 0;
}
