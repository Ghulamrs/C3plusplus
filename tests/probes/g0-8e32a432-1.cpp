#include <cstdio>
#include <vector>
#include <string>
#include <map>
#include <set>
#include <array>
#include <initializer_list>
int copies = 0;
struct P { int a, b; P(int x, int y) : a(x), b(y) {} P(const P &o) : a(o.a), b(o.b) { copies++; } };
template <class T> struct Own {
    T d[4]; int n;
    T *begin() { return d; } T *end() { return d + n; }
    const T *begin() const { return d; } const T *end() const { return d + n; }
};
template <class C> long sum(const C &c) { long n = 0; for (auto x : c) n += (long)x; return n; }
template <class C> void twice(C &c) { for (auto &x : c) x = x * 2; }
template <class C> int byVal(const C &c) { int n = 0; for (const P &p : c) { n += p.a + 1; } return n; }
template <class C> int byRef(const C &c) { int n = 0; for (const P &p : c) n += p.b; return n; }
template <class T, int N> T arr(T (&a)[N]) { T s = T(); for (T &x : a) { x += 1; s += x; } return s; }
template <class T> T init(T k) { T s = T(); for (T x : {k, k, k}) s += x; for (int i : {1, 2, 3}) s += (T)i; return s; }
template <class M> int keys(const M &m) { int n = 0; for (const typename M::value_type &kv : m) n = n * 10 + kv.first + (int)kv.second.size(); return n; }
template <class C> int nest(const C &rows) { int n = 0; for (const auto &row : rows) { for (int x : row) { if (x == 3) continue; if (x > 7) break; n += x; } n *= 2; } return n; }
template <class C> int early(const C &c, int stop) { for (int x : c) if (x == stop) return x * 100; return -1; }
int main() {
    std::vector<int> v; v.push_back(2); v.push_back(5); v.push_back(3);
    std::vector<double> d; d.push_back(1.5); d.push_back(2.25);
    Own<short> o = {{1, 2, 3, 4}, 3}; Own<long long> ol = {{1LL << 40, 2, 3, 4}, 2}; std::array<char, 3> ar = {{'a', 'b', 'c'}};
    std::set<int> st; st.insert(9); st.insert(4); std::string s("hey");
    twice(v); twice(o); twice(d);
    printf("%ld %ld %ld %ld %ld %ld %ld\n", sum(v), sum(d), sum(o), sum(ol) >> 30, sum(ar), sum(st), sum(s));
    std::vector<P> ps; ps.reserve(4); ps.push_back(P(7, 1)); ps.push_back(P(8, 2)); copies = 0;
    int r1 = byVal(ps), r2 = byRef(ps); int raw[3] = {1, 2, 3}; double rd[2] = {0.5, 1.5};
    printf("%d %d %d %d %g %d %g\n", r1, r2, copies, arr(raw), arr(rd), init(4), init(0.5));
    std::map<int, std::string> m; m[3] = "abc"; m[1] = "z";
    std::vector<std::vector<int> > rows(2); rows[0].push_back(1); rows[0].push_back(3); rows[0].push_back(4); rows[1].push_back(9); rows[1].push_back(1);
    printf("%d %d %d %d\n", keys(m), nest(rows), early(v, 10), early(st, 5));
    return 0;
}
