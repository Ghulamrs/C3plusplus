// R5 (m8r5e79): a value-initialised class `T()` as a call's argument - map/unordered_map operator[]'s `value_type(k, V())`.
#include <cstdio>
#include <map>
#include <string>
#include <unordered_map>

struct Pt {
    int x, y;
    Pt();
    Pt(int a, int b);
};
Pt::Pt() : x(7), y(-1) {}
Pt::Pt(int a, int b) : x(a), y(b) {}

struct Raw { int a; double b; };     // no constructor: `Raw()` is zeroed

template <typename T> struct Box {
    T v; int n;
    Box(const T &t, int k) : v(t), n(k) {}
};

template <typename T> int width(const T &t, int k) { return sizeof(t) > 0 ? k : 0; }

template <typename T> Box<T> fresh(int k) { width(T(), k); return Box<T>(T(), k); }

int main() {
    std::map<int, Pt> m;
    m[3].y = 9;
    Pt &q = m[5];
    std::printf("%d %d %d %d %d\n", m[3].x, m[3].y, q.x, q.y, static_cast<int>(m.size()));
    std::map<std::string, Raw> r;
    r["a"].a += 2;
    double rb = r["b"].b;
    std::printf("%d %.1f %d\n", r["a"].a, rb, static_cast<int>(r.size()));
    std::unordered_map<int, Pt> u;
    u[1].x += 1;
    int uy = u[2].y;
    std::printf("%d %d %d\n", u[1].x, uy, static_cast<int>(u.size()));
    Box<Pt> b = fresh<Pt>(4);
    Box<Raw> c = fresh<Raw>(6);
    std::printf("%d %d %d %d %.1f\n", b.v.x, b.v.y, b.n, c.v.a, c.v.b);
    return 0;
}
