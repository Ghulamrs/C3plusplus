// R5-c: a class template's static member function called from its own members - plain, qualified, overloaded, over a
// pointer, and a base's - each specialization calling its own.
#include <stdio.h>

struct Root {
    static int base(int x) { return x + 100; }
};

struct Link { Link *next; };

template <class T> struct Holder : Root {
    static int size() { return (int)sizeof(T); }
    static int twice(int x) { return 2 * x + size(); }
    static int pick(int x) { return x; }
    static int pick(double x) { return (int)(x * 10.0); }
    static int depth(Link *p) { int d = 0; for (; p != 0; p = p->next) d++; return d + size(); }
    int run(int x) { return twice(x) + pick(x) + pick(0.5); }
    int qualified(int x) { return Holder::twice(x) + Holder<T>::size(); }
    int chain(Link *p) { return depth(p) * 10 + depth(0); }
    int inherited(int x) { return base(x) + Root::base(1); }
};

int main() {
    Holder<char> c;
    Holder<double> d;
    Link z = { 0 }, y = { &z }, x = { &y };
    printf("%d %d\n", c.run(3), d.run(3));
    printf("%d %d\n", c.qualified(4), d.qualified(4));
    printf("%d %d\n", c.chain(&x), d.chain(&x));
    printf("%d %d\n", c.inherited(5), d.inherited(5));
    return 0;
}
