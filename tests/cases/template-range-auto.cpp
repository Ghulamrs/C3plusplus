// A range-based for whose variable is `auto`, over a container that is the template's parameter: the element's type waits
// for the binding with the range ([stmt.ranged]/1, [dcl.spec.auto]/7). By value, by reference, const, forwarding, nested.
#include <cstdio>
#include <vector>
struct Point { int x, y; int sum() const { return x + y; } };
struct Line {
    Point at[2];
    Point *begin() { return at; }
    Point *end() { return at + 2; }
    const Point *begin() const { return at; }
    const Point *end() const { return at + 2; }
};
int twice(int v) { return v * 2; }
double twice(double v) { return v * 2; }
template <class C> double total(const C &c) { double t = 0; for (auto e : c) t += e; return t; }
template <class C> double doubled(const C &c) { double t = 0; for (const auto e : c) t += twice(e); return t; }
template <class C> void scale(C &c, int by) { for (auto &e : c) e = e * by; }
template <class C> void bump(C &c) { for (auto &&e : c) ++e; }
template <class C> int most(const C &c) {
    int m = 0;
    for (const auto &e : c) {
        if (e < 0) continue;
        if (e > 100) break;
        if (e > m) m = e;
    }
    return m;
}
template <class C> int sums(const C &c) { int n = 0; for (const auto &p : c) n += p.sum() * 10 + p.x; return n; }
template <class C> void shift(C &c, int by) { for (auto &p : c) { p.x += by; p.y -= by; } }
template <class C> int cells(const C &rows) { int n = 0; for (const auto &row : rows) for (auto v : row) n = n * 10 + v; return n; }
template <class T> struct Bag {
    std::vector<T> held;
    void add(const T &v) { held.push_back(v); }
    T sum() const { T t = T(); for (const auto &v : held) t += v; return t; }
    int over(T limit) const { int n = 0; for (auto v : held) if (v > limit) n++; return n; }
};
int main() {
    std::vector<int> v;
    v.push_back(3); v.push_back(-1); v.push_back(8); v.push_back(500);
    std::vector<double> d;
    d.push_back(1.5); d.push_back(2.25);
    std::printf("%g %g %g %g\n", total(v), total(d), doubled(v), doubled(d));
    std::printf("%d %d\n", most(v), most(d));
    scale(v, 3); scale(d, 2);
    bump(v); bump(d);
    std::printf("%d %d %d %d %g %g\n", v[0], v[1], v[2], v[3], d[0], d[1]);
    Line l = {{{1, 2}, {3, 4}}};
    std::printf("%d ", sums(l));
    shift(l, 5);
    std::printf("%d %d %d %d %d\n", sums(l), l.at[0].x, l.at[0].y, l.at[1].x, l.at[1].y);
    std::vector<std::vector<int> > rows(2);
    rows[0].push_back(4); rows[0].push_back(2); rows[1].push_back(7);
    std::printf("%d\n", cells(rows));
    Bag<int> b;
    b.add(4); b.add(9);
    Bag<double> w;
    w.add(0.5); w.add(0.25);
    std::printf("%d %d %g %d\n", b.sum(), b.over(5), w.sum(), w.over(0.3));
    return 0;
}
