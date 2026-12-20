#include <cstdio>
#include <vector>
struct Id { unsigned v; };
struct Wide { long long a, b, c, d; };
struct Dbl { double x, y; };
struct Mix { int i; double d; };
struct Three { int a, b, c; };
struct WithBase : Id { int extra; };
struct Fn {
    std::vector<int> insts;
    int inst(Id id) const { id.v += 1; return insts[id.v]; }
    long long wide(Wide w) const { w.a += 100; return w.a + w.b + w.c + w.d; }
    double dbl(Dbl d) const { d.x *= 2; return d.x + d.y; }
    double mix(Mix m, Id id) const { m.d += 1; return m.i + m.d + id.v; }
    int three(Three t) const { t.c = 9; return t.a + t.b * 10 + t.c * 100; }
    int based(WithBase b) const { b.extra++; return b.v * 10 + b.extra; }
    int two(Id a, Id b, Wide w) { a.v = 50; w.d = 1; return static_cast<int>(a.v + b.v + w.d); }
};
struct Walker {
    Fn &f;
    Fn *pf;
    double total;
    explicit Walker(Fn &fn) : f(fn), pf(&fn), total(0) {}
    template <class Visit> void ids(Visit visit) {
        for (unsigned k = 0; k + 1 < f.insts.size(); k++) { Id id = { k }; const Id cid = { k }; visit(k, f.inst(id)); visit(k, f.inst(cid)); visit(id.v, pf->inst(id)); }
    }
    template <class Visit> void wides(Visit visit) {
        for (unsigned k = 0; k < 2; k++) { Wide w = { 1, 2, 3, k }; visit(k, static_cast<int>(f.wide(w))); visit(k, static_cast<int>(w.a * 1000)); }
    }
    template <class Visit> void dbls(Visit visit) {
        for (unsigned k = 0; k < 2; k++) { Dbl d = { 1.5, k * 1.0 }; Mix m = { 2, 0.25 }; Id id = { k }; visit(k, static_cast<int>(f.dbl(d) * 4)); visit(k, static_cast<int>(f.mix(m, id) * 4)); visit(k, static_cast<int>(d.x * 100 + m.d * 1000)); }
    }
    template <class Visit> void others(Visit visit) {
        for (unsigned k = 0; k < 2; k++) {
            Three t = { 1, 2, 3 }; WithBase wb; wb.v = k; wb.extra = 7; Id a = { k }; const Id b = { k + 1 }; Wide w = { 1, 2, 3, 4 };
            visit(k, f.three(t)); visit(k, f.based(wb)); visit(k, f.two(a, b, w)); visit(k, t.c + wb.extra * 10 + a.v * 100 + static_cast<int>(w.d) * 1000);
        }
    }
};
struct Sum { double *t; void operator()(unsigned k, int v) const { *t = *t * 1.5 + k * v + v; } };
int main() {
    Fn f;
    for (int i = 0; i < 4; ++i) f.insts.push_back(4 + i * 3);
    Walker w(f);
    double t = 0;
    Sum s = { &t };
    w.ids(s); std::printf("%.2f\n", t);
    w.wides(s); std::printf("%.2f\n", t);
    w.dbls(s); std::printf("%.2f\n", t);
    w.others(s); std::printf("%.2f\n", t);
    return 0;
}
