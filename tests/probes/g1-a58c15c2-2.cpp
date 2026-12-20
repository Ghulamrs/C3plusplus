#include <cstdio>
#include <string>
#include <vector>
int ctors = 0, copies = 0, moves = 0, dtors = 0;
struct Rec { int a; long b; };
struct Res {
    int a; std::string tag;
    Res() : a(0) { ++ctors; }
    Res(const Res &o) : a(o.a), tag(o.tag) { ++copies; }
    Res(Res &&o) : a(o.a), tag(o.tag) { ++moves; o.a = -1; }
    ~Res() { ++dtors; }
};
struct Typer {
    template <class R> static Res simple(const R &r) { Res out; out.a = r.a; out.tag = "s"; return out; }
    template <class R> Res viaThis(const R &r) const { Res out; out.a = r.a + base; return out; }
    template <class R> static std::vector<int> vec(const R &r) { std::vector<int> out; out.push_back(r.a); out.push_back(static_cast<int>(r.b)); return out; }
    template <class R> static std::string str(const R &r) { std::string out; out.resize(r.a, 'q'); return out; }
    template <class R> static Res chain(const R &r) { Res out = simple(r); out.a += 100; return out; }
    int base;
};
template <class R> Res freeFn(const R &r) { Res out; out.a = r.a * 2; out.tag = "f"; return out; }
static void show(const char *what) { std::printf("%s ctors=%d copies=%d moves=%d dtors=%d\n", what, ctors, copies, moves, dtors); }
int main() {
    Typer t = { 50 };
    Rec r = { 3, 4 };
    { Res a = Typer::simple(r); std::printf("%d %s\n", a.a, a.tag.c_str()); } show("simple");
    { Res b = t.viaThis(r); std::printf("%d\n", b.a); } show("viaThis");
    { Res c = Typer::chain(r); std::printf("%d\n", c.a); } show("chain");
    { Res d = freeFn(r); std::printf("%d\n", d.a); } show("free");
    { Res e; e = Typer::simple(r); std::printf("%d\n", e.a); } show("assigned");
    { Typer::simple(r); } show("dropped");
    std::vector<int> v = Typer::vec(r); std::string s = Typer::str(r);
    std::printf("%d %d %s\n", static_cast<int>(v.size()), v[1], s.c_str());
    return 0;
}
