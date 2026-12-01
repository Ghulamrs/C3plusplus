// R5-c: a class template's static member function called from its own members - plain, qualified, overloaded, over a
// nested type's pointer, and a base's - each specialization calling its own.
#include <stdio.h>

struct Root {
    static int base(int x) { return x + 100; }
};

template <class T> struct Holder : Root {
    struct Node { T value; Node *next; };
    static int size() { return (int)sizeof(T); }
    static int twice(int x) { return 2 * x + size(); }
    static int pick(int x) { return x; }
    static int pick(double x) { return (int)(x * 10.0); }
    static int depth(Node *p) { int d = 0; for (; p != 0; p = p->next) d++; return d; }
    int run(int x);
    int qualified(int x);
    int chain();
    int inherited(int x);
};

template <class T> int Holder<T>::run(int x) { return twice(x) + pick(x) + pick(0.5); }
template <class T> int Holder<T>::qualified(int x) { return Holder::twice(x) + Holder<T>::size(); }
template <class T> int Holder<T>::chain() {
    Node c = { T(), 0 }, b = { T(), &c }, a = { T(), &b };
    return depth(&a) * 10 + depth(&c);
}
template <class T> int Holder<T>::inherited(int x) { return base(x) + Root::base(1); }

int main() {
    Holder<char> c;
    Holder<double> d;
    printf("%d %d\n", c.run(3), d.run(3));
    printf("%d %d\n", c.qualified(4), d.qualified(4));
    printf("%d %d\n", c.chain(), d.chain());
    printf("%d %d\n", c.inherited(5), d.inherited(5));
    return 0;
}
