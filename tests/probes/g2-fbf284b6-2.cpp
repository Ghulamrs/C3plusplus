#include <cstdio>
#include <algorithm>
static int copies;
struct Big { long long w[6]; int id; Big(int i = 0) : id(i) { for (int k = 0; k < 6; k++) w[k] = i; } Big(const Big &o) : id(o.id) { copies++; for (int k = 0; k < 6; k++) w[k] = o.w[k]; }
             bool operator<(const Big &o) const { return id < o.id; } };
struct Base { int b; virtual int who() const { return 1; } virtual ~Base() {} };
struct Der : Base { int who() const { return 2; } };
bool operator<(const Base &x, const Base &y) { return x.b < y.b; }
template <class T> struct Cell {
    T v;
    T &get() { return v; }
    const T &get() const { return v; }
    template <class U> const U &other(const U &u) const { return u; }
    static const T &least(const T &a, const T &b) { return b < a ? b : a; }
};
template <class C> typename C::value_type &firstOf(C &c) { return c.items[0]; }
struct Bag { typedef Big value_type; Big items[2]; Bag() { items[0].id = 4; items[1].id = 2; } };
template <class T, int N> T &at(T (&a)[N], int i) { return a[i]; }
template <class T> const T &clampv(const T &v, const T &lo, const T &hi) { return std::min(std::max(v, lo), hi); }
int main() {
    Big x(5), y(3);
    Cell<Big> c = { Big(1) };
    copies = 0;
    const Cell<Big> &cc = c;
    c.get().id = 8;
    const Big &m = Cell<Big>::least(x, y);
    const Big &o = cc.other(x);
    Bag bag;
    firstOf(bag).id += 10;
    int arr[3] = { 1, 2, 3 };
    at(arr, 1) = 20;
    at(bag.items, 1).id = 30;
    Der d1, d2; d1.b = 9; d2.b = 6;
    const Base &bm = std::min<Base>(d1, d2);
    const Big &cl = clampv(Big(50), y, x);
    std::printf("%d %d %d %d %d %d %d %d %d c%d\n", cc.get().id, m.id, &o == &x, bag.items[0].id, arr[1], bag.items[1].id, bm.who(), &bm == &d2, cl.id, copies);
    return 0;
}
