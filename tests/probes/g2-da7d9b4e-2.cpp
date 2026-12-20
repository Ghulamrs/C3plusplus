#include <cstdio>
static int copies, moves;
struct Cnt {
    int v;
    Cnt() : v(1) {}
    Cnt(const Cnt &o) : v(o.v) { copies++; }
    Cnt(Cnt &&o) : v(o.v) { o.v = 0; moves++; }
};
struct Plain { int lo, hi; const char *name; };
struct Holds { Cnt c; int x; };
struct Base { int b; };
struct Der : Base { int d; };
union Un { int i; double d; };
template <class A, class B> struct Two {
    A first; B second;
    Two(const A &a, B &&b) : first(a), second(static_cast<B &&>(b)) {}
    Two(A &&a, B &&b, int) : first(static_cast<A &&>(a)), second(static_cast<B &&>(b)) {}
    Two(A &a, B &b, char) : first(static_cast<A &&>(a)), second(static_cast<const B &>(b)) {}
};
int main() {
    Plain f = { 2, 7, "range" };
    Two<unsigned, Plain> p(3u, static_cast<Plain &&>(f));
    Holds h; h.x = 5;
    Two<int, Holds> q(1, static_cast<Holds &&>(h));
    std::printf("%s %d %d %d c%d m%d\n", p.second.name, q.second.x, q.second.c.v, h.c.v, copies, moves);
    Holds h1, h2; h1.x = 1; h2.x = 2;
    Two<Holds, Holds> r(static_cast<Holds &&>(h1), static_cast<Holds &&>(h2), 0);
    std::printf("%d %d %d %d c%d m%d\n", r.first.x, r.second.x, h1.c.v, h2.c.v, copies, moves);
    Holds h3, h4; h3.x = 3; h4.x = 4;
    Two<Holds, Holds> s(h3, h4, 'c');
    std::printf("%d %d %d %d c%d m%d\n", s.first.x, s.second.x, h3.c.v, h4.c.v, copies, moves);
    Der d; d.b = 8; d.d = 9;
    Un u; u.d = 2.5;
    Two<Der, Un> t(static_cast<Der &&>(d), static_cast<Un &&>(u), 0);
    Two<Base, double> v(d, 1.5);
    std::printf("%d %d %g %d %g\n", t.first.b, t.first.d, t.second.d, v.first.b, v.second);
    return 0;
}
