#include <cstdio>
#include <string>
struct Rec { int a; const char *t; long n; double d; };
struct Pt { int x, y; };
namespace ns {
struct Table {
    static int id(const char *p) { return p != 0 ? 5 : 0; }
    static int id(int v) { return v + 100; }
    static int id(double v) { return static_cast<int>(v * 2) + 1000; }
    static long twice(long v, int times = 2) { return v * times; }
    static Pt point(int x) { Pt p = { x, x * 2 }; return p; }
    static int sum(Pt p) { return p.x + p.y; }
    static void bump(int &v) { v += 3; }
    static std::string name(const std::string &s) { return s + "!"; }
    template <class T> static T half(T v) { return v / 2; }
    static int counter;
    static int next() { return ++counter; }
};
int Table::counter = 0;
}
typedef ns::Table Alias;
struct Base { static int who() { return 1; } int k; int inst() const { return k; } };
struct Derived : Base { static int who() { return 2; } };
class Typer {
public:
    template <class R> static int overloads(const R &r) { return ns::Table::id(r.t) + ns::Table::id(r.a) + ns::Table::id(r.d) + ns::Table::id('c'); }
    template <class R> static long defaults(const R &r) { return ns::Table::twice(r.n) + ns::Table::twice(r.n, 5) + Alias::twice(r.a); }
    template <class R> static int classes(const R &r) { Pt p = ns::Table::point(r.a); return ns::Table::sum(p) + ns::Table::sum(ns::Table::point(r.a + 1)) + ns::Table::point(r.a).y; }
    template <class R> static int refs(const R &r) { int v = r.a; ns::Table::bump(v); ns::Table::bump(v); return v + static_cast<int>(ns::Table::name("ab").size()); }
    template <class R> static int tmpl(const R &r) { return ns::Table::half(r.a) + static_cast<int>(ns::Table::half(r.d) * 4) + ns::Table::half<long>(r.n); }
    template <class R> static int state(const R &r) { ns::Table::next(); return ns::Table::next() + ns::Table::counter + r.a; }
    template <class R> static int bases(const R &r) { return Base::who() * 10 + Derived::who() + r.a; }
};
template <class R> long scaled(const R &r) { return ns::Table::twice(r.n) + Alias::id(r.t) + ns::Table::id(r.a); }
int main() {
    Rec r = { 3, "x", 20, 2.5 };
    std::printf("%d %ld %d %d %d %d %d %ld\n", Typer::overloads(r), Typer::defaults(r), Typer::classes(r), Typer::refs(r), Typer::tmpl(r), Typer::state(r), Typer::bases(r), scaled(r));
    return 0;
}
