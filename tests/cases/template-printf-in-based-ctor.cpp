// A string literal or an array passed beside a dependent argument in a template's body: the call is resolved where it is
// instantiated, and the parameter its read stands in for the array is the pointer it decays to ([conv.array]) - refused at
// the definition until R5's mend (m8r5pf1, 2026-12-02). A class template with a base, one without, a function template.
#include <stdio.h>

struct Dtor {
    int w;
    Dtor();
    ~Dtor();
};
Dtor::Dtor() : w(8) { printf("Dtor()\n"); }
Dtor::~Dtor() { printf("~Dtor %d\n", w); }

struct Plain {
    int z;
    Plain();
};
Plain::Plain() : z(3) { printf("Plain()\n"); }

template <class T> struct Empty : Dtor {
    Plain p;
    T t;
    Empty() { t = w + p.z; printf("Empty() %d\n", t); }
};

template <class T> struct NoBase {
    T v;
    NoBase() : v(T(5)) { printf("NoBase() %d\n", v); }
};

static void two(const char *s, int n) { printf("%s %d\n", s, n); }

template <class T> void f(T t) {
    char buf[4] = "buf";
    two("lit", t);
    two(buf, t);
}

int main() {
    Empty<int> e;
    printf("%d %d\n", e.t, e.w);
    NoBase<int> nb;
    f(nb.v + 2);
    return 0;
}
