// R5-c: a class template's dependent-name call the definition's lookup finds nothing for, answered by ADL at the instantiation
// from the namespace of the argument's base class ([basic.lookup.argdep]/2: a class's associated classes are its bases), an
// overload there declared after the template; and one from the argument's own namespace, a non-const lvalue's ranked first.
#include <stdio.h>

namespace root {
struct Root { int r; };
}

namespace geo {
struct Pt : root::Root { int x; int y; };
}

template <class T> struct Meter {
    int k;
    int measure(T &t) const { return weigh(t) + mass(t) + k; }
    int look(const T &t) const { return mass(t) + k; }
};

namespace root {
int weigh(const Root &r) { return r.r * 10; }
int weigh(int v) { return -v; }
}

namespace geo {
int mass(Pt &p) { return p.x + p.y; }
int mass(const Pt &p) { return p.x * p.y; }
}

int main() {
    geo::Pt p;
    p.r = 2;
    p.x = 3;
    p.y = 4;
    Meter<geo::Pt> m;
    m.k = 100;
    printf("%d %d\n", m.measure(p), m.look(p));
    return 0;
}
