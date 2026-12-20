#include <cstdio>
#include <string>
int constAssign = 0, mutAssign = 0, tmplAssign = 0, otherAssign = 0;
struct Odd {
    int v;
    Odd &operator=(const Odd &o) { v = o.v; ++constAssign; return *this; }
    Odd &operator=(Odd &o) { v = o.v + 10; ++mutAssign; return *this; }
};
struct Tmpl {
    int v;
    template <class T> Tmpl &operator=(const T &o) { v = static_cast<int>(o.v) + 100; ++tmplAssign; return *this; }
};
struct Other { int v; };
struct FromOther { int v; FromOther &operator=(const Other &o) { v = o.v + 5; ++otherAssign; return *this; } };
struct Rec { Odd odd; Tmpl tm; Other other; FromOther fo; std::string s; };
struct Res { Odd odd; Tmpl tm; FromOther fo; std::string s; };
class Typer {
public:
    template <class R> void cref(const R &r) { held.odd = r.odd; held.fo = r.other; held.fo = r.fo; }
    template <class R> void mref(R &r) { held.odd = r.odd; held.tm = r.tm; held.tm = r.other; }
    template <class R> void self(const R &r) { held.s = r.s; held.s = held.s; held.odd = held.odd; local = held; }
    template <class R> void moved(R &r) { held.s = static_cast<std::string &&>(r.s); held.s += r.s; }
    Res held, local;
};
int main() {
    Typer t;
    Rec r;
    r.odd.v = 1; r.tm.v = 2; r.other.v = 3; r.fo.v = 4; r.s = "str";
    t.held.fo.v = 0;
    t.cref(r); std::printf("%d %d c=%d m=%d t=%d o=%d\n", t.held.odd.v, t.held.fo.v, constAssign, mutAssign, tmplAssign, otherAssign);
    t.mref(r); std::printf("%d %d c=%d m=%d t=%d o=%d\n", t.held.odd.v, t.held.tm.v, constAssign, mutAssign, tmplAssign, otherAssign);
    t.self(r); std::printf("%s %d %s c=%d m=%d\n", t.held.s.c_str(), t.local.odd.v, t.local.s.c_str(), constAssign, mutAssign);
    t.moved(r); std::printf("%d\n", static_cast<int>(t.held.s.size() >= 3));
    return 0;
}
