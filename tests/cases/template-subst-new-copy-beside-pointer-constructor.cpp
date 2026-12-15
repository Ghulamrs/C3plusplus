// [over.best.ics]: `new N<V>(v)` of a class lvalue v, where N also has a constructor over a pointer - no conversion takes the
// class to the pointer, so the copy constructor N(const V &) is chosen as the replay chooses it; a class that converts to a
// pointer keeps the pointer constructor a candidate, and the replay's choice.
#include <stdio.h>

struct Item {
    int k, v;
    Item() : k(0), v(0) {}
    Item(int a, int b) : k(a), v(b) {}
    Item(const Item &o) : k(o.k), v(o.v + 1) {}
};
struct Handle {
    const int *p;
    int copies;
    Handle() : p(0), copies(0) {}
    Handle(const Handle &o) : p(o.p), copies(o.copies + 1) {}
    operator const int *() const { return p; }
};

template <class V> struct Node {
    V value;
    int from;
    explicit Node(const V &v) : value(v), from(1) {}
    explicit Node(const int *k) : value(), from(*k) {}
};

template <class V> struct Box {
    Node<V> *put(const V &v) { return new Node<V>(v); }
};

int main() {
    Box<Item> b;
    Item i(3, 4);
    Node<Item> *n = b.put(i);
    printf("%d %d %d\n", n->value.k, n->value.v, n->from);
    delete n;
    int seven = 7;
    Handle h;
    h.p = &seven;
    Box<Handle> c;
    Node<Handle> *m = c.put(h);
    printf("%d %d\n", m->value.copies, m->from);
    delete m;
    return 0;
}
