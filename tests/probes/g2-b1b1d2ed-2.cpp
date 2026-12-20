#include <cstdio>
#include <vector>
#include <string>
static int copies;
struct Key { int k; Key(int x) : k(x) {} Key(const Key &o) : k(o.k) { copies++; } };
struct Row { int v; Row(int x = 0) : v(x) {} Row(const Row &o) : v(o.v) { copies += 100; } int get() const { return v; } };
struct Grid {
    Row rows[3];
    Row operator[](int i) const { return rows[i]; }
    Row &ref(int i) { return rows[i]; }
    int byKey(Key k) const { return rows[k.k].v; }
    int byRef(const Key &k) const { return rows[k.k].v * 2; }
    int operator[](const std::string &s) const { return (int)s.size(); }
    int operator()(int a, int b) const { return rows[a].v - rows[b].v; }
};
enum Slot { First, Second, Third };
struct Inner { std::vector<int> v; Grid g; };
template <class T> struct Holder { Grid grid; Inner in; Inner *pin; std::vector<std::vector<T> > vv; };
template <class T> int use(Holder<T> &h, const Key &key) {
    int n = h.grid[1].v + h.grid[Third].get();
    n += h.grid.ref(0).v;
    n += h.grid.byKey(key) + h.grid.byRef(key) + h.grid.byKey(2) + h.grid.byRef(1);
    n += h.grid["four"] + h.grid(2, 0);
    n += (int)h.in.v.size() + h.in.v[1] + h.in.g[0].v + (int)h.pin->v.size() + h.pin->v[0];
    n += (int)h.vv[1].size() + h.vv[1][0] + (int)h.vv.size();
    h.grid.ref(1).v = 50;
    return n + h.grid[1].v;
}
int main() {
    Holder<short> h;
    for (int i = 0; i < 3; i++) { h.grid.rows[i].v = i + 1; h.in.g.rows[i].v = 7; }
    h.in.v.push_back(4); h.in.v.push_back(8);
    h.pin = &h.in;
    h.vv.push_back(std::vector<short>()); h.vv.push_back(std::vector<short>(3, 9));
    Key key(1);
    copies = 0;
    int r = use(h, key);
    std::printf("%d c%d\n", r, copies);
    return 0;
}
