#include <cstdio>
#include <utility>
static int copies, moves, tmpl, dtors;
struct Cnt {
    int v;
    Cnt(int x) : v(x) {}
    Cnt(const Cnt &o) : v(o.v) { copies++; }
    Cnt(Cnt &&o) : v(o.v) { moves++; }
    template <class T> Cnt(T &t) : v(t.v + 1000) { tmpl++; }
    ~Cnt() { dtors++; }
};
struct Other { int v; };
template <class A, class B> struct Two {
    A first; B second;
    Two(const A &a, const B &b) : first(a), second(b) {}
    template <class U, class V> Two(const Two<U, V> &p) : first(p.first), second(p.second) {}
    template <class U, class V> Two(Two<U, V> &p, int) : first(p.first), second(p.second) {}
    template <class U, class V> Two(Two<U, V> *p) : first(p->first), second(p->second) {}
};
int main() {
    {
        Two<Cnt, int> a(Cnt(1), 2);
        std::printf("c%d m%d t%d\n", copies, moves, tmpl);
        Two<Cnt, long> b(a);
        std::printf("%d c%d m%d t%d\n", b.first.v, copies, moves, tmpl);
        Two<Cnt, long> c(a, 0);
        std::printf("%d c%d m%d t%d\n", c.first.v, copies, moves, tmpl);
        Two<Cnt, double> d(&a);
        std::printf("%d c%d m%d t%d\n", d.first.v, copies, moves, tmpl);
        Other o; o.v = 5;
        Two<Other, int> e(o, 1);
        Two<Cnt, int> f(e, 0);
        std::printf("%d c%d m%d t%d\n", f.first.v, copies, moves, tmpl);
        std::pair<const Cnt, Cnt> k(Cnt(3), Cnt(4));
        std::pair<Cnt, Cnt> p(k);
        std::printf("%d %d c%d m%d t%d\n", p.first.v, p.second.v, copies, moves, tmpl);
    }
    std::printf("d%d\n", dtors);
    return 0;
}
