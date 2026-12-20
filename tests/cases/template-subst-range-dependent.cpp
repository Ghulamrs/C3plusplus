#include <cstdio>
#include <vector>
#include <string>
template <class T> T total(const std::vector<T> &v) { T n = T(); for (const T &x : v) n += x; return n; }
template <class C> long count(const C &c) { long n = 0; for (int x : c) n += x > 2; return n; }
template <class T> void twice(std::vector<T> &v) { for (T &x : v) x = x * 2; }
struct P { int a, b; };
template <class T> int firsts(const std::vector<T> &v) { int n = 0; for (const T &p : v) n += p.a; return n; }
int main() {
    std::vector<int> v; v.push_back(2); v.push_back(5); v.push_back(3);
    std::vector<double> d; d.push_back(1.5); d.push_back(2.25);
    twice(v);
    std::vector<P> ps; ps.push_back(P{7, 1}); ps.push_back(P{8, 2});
    std::printf("%d %g %ld %d\n", total(v), total(d), count(v), firsts(ps));
}
