#include <cstdio>
#include <vector>
#include <string>
enum class Lvl : unsigned char { lo = 1, hi = 200 };
struct Proxy { int *p; operator int() const { return *p; } };
template <class T> struct Grid {
    T cell[4];
    T &operator[](unsigned i) { return cell[i & 3]; }
    const T &operator[](unsigned i) const { return cell[i & 3]; }
};
struct Bits { int w; bool operator[](int i) const { return (w >> i) & 1; } Proxy operator[](char) { Proxy p = {&w}; return p; } };
template <class G> int cmp(const G &a, const G &b) { int r = 0; for (unsigned i = 0; i < 4; i++) r = r * 3 + (a[i] < b[i] ? 0 : a[i] == b[i] ? 1 : 2); return r; }
template <class T> int cmpT(const Grid<T> &a, const Grid<T> &b) { int r = 0; for (unsigned i = 0; i < 4; i++) r = r * 3 + (a[i] < b[i] ? 0 : a[i] == b[i] ? 1 : 2); return r; }
template <class B> int bits(const B &a, B &b) { return (a[0] == a[1]) + (a[1] != a[2]) * 2 + (b['c'] == a.w) * 4 + (a[1] < a[0]) * 8; }
template <class T> bool vless(const std::vector<T> &a, const std::vector<T> &b) { return a[0] < b[0] || (a[0] == b[0] && a[1] < b[1]); }
int main() {
    Grid<unsigned char> a = {{1, 255, 3, 4}}, b = {{1, 2, 3, 5}};
    Grid<signed char> c = {{-1, 127, 3, 4}}, d = {{1, -128, 3, 5}};
    Grid<Lvl> e = {{Lvl::lo, Lvl::hi, Lvl::lo, Lvl::hi}}, f = {{Lvl::hi, Lvl::lo, Lvl::lo, Lvl::hi}};
    Grid<float> g = {{1.5f, -0.0f, 3, 4}}, h = {{1.5f, 0.0f, 2, 5}};
    Grid<long long> k = {{1LL << 33, 2, 3, 4}}, l = {{1, 2, 3, 4}};
    Bits bt = {5}, bu = {5};
    printf("%d %d %d %d %d\n", cmp(a, b), cmp(c, d), cmp(e, f), cmp(g, h), cmp(k, l));
    printf("%d %d %d %d %d\n", cmpT(a, b), cmpT(c, d), cmpT(e, f), cmpT(g, h), cmpT(k, l));
    std::vector<int> v(2, 3), w(2, 3); w[1] = 4;
    std::vector<std::string> sv(2, "a"), sw(2, "a"); sw[0] = "B";
    printf("%d %d %d %d %d\n", bits(bt, bu), vless(v, w), vless(w, v), vless(sv, sw), vless(sw, sv));
    return 0;
}
