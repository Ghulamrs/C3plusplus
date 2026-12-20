#include <cstdio>
struct V { int v; V(int x) : v(x) {} V(const V &o) : v(o.v) {} };
struct Pair { int x; int y; };
struct Scale {
    template <class P> int byVal(P p, V v) const;
    int both(const Pair &p) const;
};
int Scale::both(const Pair &p) const {
    V v(5);
    return byVal(p, v);
}
template <class P> int Scale::byVal(P p, V v) const { p.x += v.v; return p.x; }
int main() {
    Scale s;
    Pair p; p.x = 3; p.y = 4;
    std::printf("%d\n", s.both(p));
    return 0;
}
