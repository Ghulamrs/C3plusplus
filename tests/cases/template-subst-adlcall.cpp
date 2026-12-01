// R5-c: a class template's dependent-name call the definition's lookup finds nothing for, answered by ADL at the instantiation
// from the argument's namespace - an overload there declared after the template among them, a global one declared after it not
// ([temp.dep.candidate]) - and a call the definition's lookup answers, a better overload declared later no candidate.
#include <stdio.h>

namespace geo {
struct Pt { int x; int y; };
int norm(const Pt &p) { return p.x * p.x + p.y * p.y; }
int norm(Pt &p) { return p.x + p.y; }
}

int scale(int v) { return v * 10; }

template <class T> struct Meter {
    int k;
    int measure(T &t) const { return norm(t) + area(t) + k; }
    int look(const T &t) const { return norm(t) + k; }
};

template <class T> struct Scaler {
    int scaled(T v) const { return scale(v); }
};

namespace geo {
int area(Pt &p) { return p.x * p.y; }
}
int norm(geo::Pt &) { return -1; }
int scale(short) { return -2; }

int main() {
    geo::Pt p;
    p.x = 3;
    p.y = 4;
    Meter<geo::Pt> m;
    m.k = 100;
    Scaler<short> s;
    printf("%d %d %d\n", m.measure(p), m.look(p), s.scaled(7));
    return 0;
}
