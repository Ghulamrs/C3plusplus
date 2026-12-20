#include <cstdio>
#include <memory>
static int ctors, copies, moves, dtors;
struct Cnt {
    int v;
    Cnt(int x) : v(x) { ctors++; }
    Cnt(const Cnt &o) : v(o.v) { copies++; }
    Cnt(Cnt &&o) : v(o.v) { o.v = -1; moves++; }
    ~Cnt() { dtors++; }
};
struct CopyOnly { int v; explicit CopyOnly(int x) : v(x) {} CopyOnly(const CopyOnly &o) : v(o.v) { copies += 100; } ~CopyOnly() { dtors += 100; } };
struct Pass { virtual ~Pass() {} virtual int run() const { return 1; } };
struct Two : Pass { int run() const { return 2; } };
struct Group {
    int sum;
    Group() : sum(0) {}
    void add(std::unique_ptr<Pass> p) { sum += p->run(); }
    void addc(Cnt c) { sum += c.v; }
    void add2(Cnt a, Cnt b) { sum += a.v * 10 + b.v; }
    void addo(CopyOnly c) { sum += c.v; }
    Cnt echo(Cnt c) { c.v++; return c; }
    void mixed(int k, Cnt c, const Cnt &r, double d) { sum += k + c.v + r.v + (int)d; }
};
static Cnt make(int x) { return Cnt(x); }
template <class T> int fill(T k) {
    Group g;
    g.add(std::unique_ptr<Pass>(new Two()));
    g.addc(Cnt(3));
    g.add2(Cnt(1), Cnt(2));
    g.addo(CopyOnly(5));
    g.addc(make(4));
    Cnt x(6);
    g.addc(x);
    g.addc(static_cast<Cnt &&>(x));
    g.mixed(1, Cnt(2), Cnt(3), 4.5);
    g.sum += g.echo(Cnt(7)).v;
    return g.sum + static_cast<int>(k);
}
int main() {
    int r = fill(4L);
    std::printf("%d n%d c%d m%d d%d\n", r, ctors, copies, moves, dtors);
    int s = fill('a');
    std::printf("%d n%d c%d m%d d%d\n", s, ctors, copies, moves, dtors);
    return 0;
}
