#include <cstdio>
template <class T> struct Grid {
    T **rows; T *flat[3]; T store[3][4];
    Grid() { rows = flat; for (int i = 0; i < 3; i++) { flat[i] = store[i]; for (int j = 0; j < 4; j++) store[i][j] = (T)(i * 10 + j); } }
    T &at(int b, int i) { return rows[b][i]; }
    const T &at(int b, int i) const { return rows[b][i]; }
    T get(int b, int i) const { return rows[b][i]; }
    T &star(int b) { return *rows[b]; }
    T *addr(int b, int i) { return &rows[b][i]; }
    T &direct(int b, int i) { return store[b][i]; }
    T sum() const { T s = T(); for (int i = 0; i < 3; i++) for (int j = 0; j < 4; j++) s += rows[i][j]; return s; }
};
struct V { int x; V(int k = 0) : x(k) {} V &operator+=(const V &o) { x += o.x; return *this; } };
int main() {
    Grid<int> g; Grid<double> d; Grid<unsigned char> u; Grid<V> v; Grid<long long> l;
    g.at(1, 2) += 100; d.star(2) = 0.25; *u.addr(2, 3) = 200; v.at(0, 1).x = 50; l.direct(1, 1) = 1LL << 40;
    const Grid<int> &cg = g; const Grid<V> &cv = v;
    std::printf("%d %d %d %g %g %d %d %d %d %lld %lld\n", cg.at(1, 2), g.get(2, 3), g.sum(), d.at(2, 0), d.sum(), (int)u.get(2, 3), (int)u.sum(), cv.at(0, 1).x, v.sum().x, l.at(1, 1), l.sum());
    return 0;
}
