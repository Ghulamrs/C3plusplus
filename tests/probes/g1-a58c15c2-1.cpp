#include <cstdio>
#include <string>
int made = 0, gone = 0, thrown = 0;
struct Rec { int a; long b; };
struct Res {
    int a; long b; std::string tag;
    Res() : a(0), b(0) { ++made; }
    Res(const Res &o) : a(o.a), b(o.b), tag(o.tag) { ++made; }
    ~Res() { ++gone; }
};
struct Wider : Res { int more; Wider() : more(4) {} };
class Typer {
public:
    template <class R> static Res copied(const R &r) { Res out; out.a = r.a; out.b = r.b * 2; out.tag.resize(2, 'm'); return out; }
    template <class R> Res kept(const R &r) const { Res out; out.a = r.a + 1; out.b = r.b; out.tag.resize(3, 'k'); return out; }
    template <class R> static Res twoPaths(const R &r) {
        Res x, y;
        x.a = r.a; y.a = r.a * 10; x.tag = "x"; y.tag = "yy";
        if (r.b > 3) return x;
        return y;
    }
    template <class R> static Res param(const R &r, Res in) { in.a += r.a; return in; }
    template <class R> static const Res constRet(const R &r) { Res out; out.a = r.a * 3; return out; }
    template <class R> static Res nested(const R &r) { { Res inner; inner.a = 1; } Res out; out.a = r.a; { Res other; other.a = 2; if (r.a == 99) return other; } return out; }
    template <class R> static Res throws(const R &r) { Res out; out.a = r.a; if (r.b == 4) { ++thrown; throw 4; } return out; }
};
int main() {
    {
        Typer t;
        Rec r = { 3, 4 }, q = { 5, 1 };
        Res a = Typer::copied(r), b = t.kept(r), c = Typer::twoPaths(r), d = Typer::twoPaths(q), e = Typer::copied(q);
        Res f = Typer::param(r, a);
        const Res g = Typer::constRet(r);
        Res h = Typer::nested(r);
        std::printf("%d %ld %s %d %s %d %s %d %s %d %s %d %d %d\n", a.a, a.b, a.tag.c_str(), b.a, b.tag.c_str(), c.a, c.tag.c_str(), d.a, d.tag.c_str(), e.a, e.tag.c_str(), f.a, g.a, h.a);
        try { Res z = Typer::throws(r); } catch (int x) { std::printf("caught %d live=%d\n", x, made - gone); }
        std::printf("live=%d\n", made - gone);
    }
    std::printf("live=%d\n", made - gone);
    return 0;
}
