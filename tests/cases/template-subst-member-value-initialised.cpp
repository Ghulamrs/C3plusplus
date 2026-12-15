// A class member value-initialised by `: m()` - a map's element for a key alone (pair's `second()`) and a template's own
// member: a class no constructor builds has its bytes zeroed, one whose implicit constructor builds its members is zeroed first.
#include <stdio.h>
#include <map>
#include <string>

struct Agg { int a; double b; };
struct Named { std::string s; int n; };
struct Own { int v; Own() : v(7) {} };

template <class T> struct Holder {
    T held;
    int tag;
    Holder() : held(), tag(1) {}
};

int main() {
    std::map<int, Agg> ma;
    ma[1].a += 2;
    std::map<int, Named> mn;
    mn[2].n += 3;
    mn[2].s += "x";
    std::map<int, Own> mo;
    mo[3].v += 1;
    Holder<Agg> ha;
    Holder<Named> hn;
    printf("%d %g %d %s %d\n", ma[1].a, ma[1].b, mn[2].n, mn[2].s.c_str(), mo[3].v);
    printf("%d %g %d %d %d\n", ha.held.a, ha.held.b, hn.held.n, (int)hn.held.s.size(), ha.tag + hn.tag);
    return 0;
}
