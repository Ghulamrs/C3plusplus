#include <cstdio>
#include <vector>
int copies = 0, dtors = 0;
struct Id { unsigned v; };
struct Wide { long long a, b, c, d; };
struct Dbl { double x, y; };
struct Mix { int i; double d; };
struct Counted { int v; Counted(int x = 0) : v(x) {} Counted(const Counted &o) : v(o.v) { ++copies; } ~Counted() { ++dtors; } };
struct WithBase : Id { int extra; };
struct Poly { int v; virtual int get() const { return v; } };
struct Fn {
    std::vector<int> insts;
    int inst(Id id) const { id.v += 1; return insts[id.v]; }
    long long wide(Wide w) const { w.a += 100; return w.a + w.b + w.c + w.d; }
    double dbl(Dbl d) const { d.x *= 2; return d.x + d.y; }
    double mix(Mix m, Id id) const { return m.i + m.d + id.v; }
    int counted(Counted c) const { c.v += 5; return c.v; }
    int based(WithBase b) const { return b.v * 10 + b.extra; }
    int poly(Poly p) const { return p.get(); }
    int two(Id a, Id b, Wide w) { a.v = 0; return static_cast<int>(a.v + b.v + w.d); }
};
struct Walker {
    Fn &f;
    Fn *pf;
    double total;
    explicit Walker(Fn &fn) : f(fn), pf(&fn), total(0) {}
    template <class Visit> void each(Visit visit) {
        for (unsigned k = 0; k + 1 < f.insts.size(); k++) {
            Id id = { k };
            const Id cid = { k };
            Wide w = { 1, 2, 3, k };
            Dbl d = { 1.5, k * 1.0 };
            Mix m = { 2, 0.25 };
            Counted c(k);
            WithBase wb; wb.v = k; wb.extra = 7;
            Poly p; p.v = k + 40;
            visit(k, f.inst(id) + f.inst(cid) + pf->inst(id));
            total += f.wide(w) + f.dbl(d) + f.mix(m, id) + f.counted(c) + f.based(wb) + f.poly(p) + f.two(id, cid, w);
            total += id.v * 1000 + w.a * 10000 + d.x * 100000 + c.v * 1000000;
        }
    }
};
struct Sum { double *t; void operator()(unsigned k, int v) const { *t += k * v; } };
int main() {
    Fn f;
    for (int i = 0; i < 4; ++i) f.insts.push_back(4 + i * 3);
    Walker w(f);
    double t = 0;
    Sum s = { &t };
    w.each(s);
    std::printf("%.2f %.2f copies=%d dtors=%d\n", w.total, t, copies, dtors);
    return 0;
}
