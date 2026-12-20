#include <cstdio>
#include <string>
#include <vector>
int copyAssigns = 0, moveAssigns = 0;
struct Str {
    int v;
    Str(int x = 0) : v(x) {}
    Str(const Str &o) : v(o.v) {}
    Str &operator=(const Str &o) { v = o.v; ++copyAssigns; return *this; }
    Str &operator=(Str &&o) { v = o.v + 1000; ++moveAssigns; return *this; }
};
struct DerivedStr : Str { int extra; };
struct Pod { int a; double b; char c[6]; };
struct Rec { int a; Str s; mutable Str ms; DerivedStr ds; Pod pod; std::vector<int> vec; std::string str; const char *raw; };
struct Res { int a; Str s; Str arr[2]; Pod pod; std::vector<int> vec; std::string str; };
class Typer {
public:
    template <class R> static Res copied(const R &r) {
        Res out;
        out.a = r.a;
        out.s = r.s;
        out.arr[1] = r.ms;
        out.pod = r.pod;
        out.vec = r.vec;
        out.str = r.str;
        return out;
    }
    template <class R> void keep(R &r) { held.a = r.a * 2; held.s = r.s; held.arr[0] = r.s; held.str = r.str; held.vec = r.vec; }
    template <class R> void viaPtr(const R &r, Res *p, Res &ref) { p->s = r.s; ref.arr[1] = r.s; (*p).str = r.str; ref.pod = r.pod; }
    template <class R> void sliced(const R &r) { held.s = r.ds; }
    template <class R> void conv(const R &r) { held.str = r.raw; held.s = r.a; }
    template <class R> void chain(const R &r) { held.s = held.arr[1] = r.s; held.str = other.str = r.str; }
    Res held, other;
};
int main() {
    Typer t;
    Rec r;
    r.a = 3; r.s.v = 4; r.ms.v = 5; r.ds.v = 6; r.pod.a = 7; r.pod.b = 2.5; r.pod.c[5] = 'z'; r.vec.assign(3, 9); r.str = "abcd"; r.raw = "raw";
    Res a = Typer::copied(r);
    std::printf("%d %d %d %d %.1f %c %d %s copy=%d move=%d\n", a.a, a.s.v, a.arr[1].v, a.pod.a, a.pod.b, a.pod.c[5], static_cast<int>(a.vec.size()), a.str.c_str(), copyAssigns, moveAssigns);
    t.keep(r); t.viaPtr(r, &t.other, t.other);
    std::printf("%d %d %d %s %d %d %d %s %d copy=%d move=%d\n", t.held.a, t.held.s.v, t.held.arr[0].v, t.held.str.c_str(), static_cast<int>(t.held.vec.size()), t.other.s.v, t.other.arr[1].v, t.other.str.c_str(), t.other.pod.a, copyAssigns, moveAssigns);
    t.sliced(r); std::printf("%d copy=%d move=%d\n", t.held.s.v, copyAssigns, moveAssigns);
    t.conv(r); std::printf("%s %d copy=%d move=%d\n", t.held.str.c_str(), t.held.s.v, copyAssigns, moveAssigns);
    t.chain(r); std::printf("%d %d %s %s copy=%d move=%d\n", t.held.s.v, t.held.arr[1].v, t.held.str.c_str(), t.other.str.c_str(), copyAssigns, moveAssigns);
    return 0;
}
