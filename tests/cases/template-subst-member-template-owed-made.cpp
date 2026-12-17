#include <cstdio>

struct Pair {
    int x;
    int y;
};

struct Scale {
    int by;
    template <class P> int dot(const P &p) const;
    template <class P> static int area(const P &p);
    int both(const Pair &p) const;
};

int Scale::both(const Pair &p) const { return dot(p) * 100 + area(p); }

template <class P> int Scale::dot(const P &p) const { return (p.x + p.y) * by; }

template <class P> int Scale::area(const P &p) { return p.x * p.y; }

int main() {
    Scale s;
    s.by = 2;
    Pair p;
    p.x = 3;
    p.y = 4;
    std::printf("%d\n", s.both(p));
    return 0;
}
