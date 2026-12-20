#include <cstdio>
struct Pair { int x; int y; };
struct Scale {
    int by;
    template <class P> int dot(const P &p) const;
    template <class P> int dot(const P &p);
    template <class P> int h(P *p) const;
    template <class P> int h(P p) const;
    template <class P> static int area(const P &p);
    template <class P> static int area(const P &p, int k);
    int both(const Pair &p) const;
    int mut(const Pair &p);
    int hh(Pair *p) const;
};
int Scale::both(const Pair &p) const { return dot(p) * 100 + area(p) + area(p, 2) * 10000; }
int Scale::mut(const Pair &p) { return dot(p); }
int Scale::hh(Pair *p) const { return h(p) * 10 + h<Pair *>(p); }
template <class P> int Scale::area(const P &p, int k) { return k; }
template <class P> int Scale::h(P p) const { return 2; }
template <class P> int Scale::dot(const P &p) { by++; return -(p.x + p.y) * by; }
template <class P> int Scale::dot(const P &p) const { return (p.x + p.y) * by; }
template <class P> int Scale::area(const P &p) { return p.x * p.y; }
template <class P> int Scale::h(P *p) const { return 1; }
int main() {
    Scale s; s.by = 2;
    Pair p; p.x = 3; p.y = 4;
    int a = s.both(p);
    int b = s.mut(p);
    std::printf("%d %d %d %d\n", a, b, s.by, s.hh(&p));
    return 0;
}
