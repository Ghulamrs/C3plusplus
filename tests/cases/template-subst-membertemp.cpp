// R5-e: a class template building a temporary of its own member type in functional form, `iterator(data, j)` - which the
// read takes for a dependent-name call - read off, passed on, discarded, returned, of a class with a destructor (the ledger's),
// and of a member type naming a dependent base's; made from the read under -templates=subst.
#include "lifetime.h"

struct L { int v; L(int a, int b); L(const L &o); ~L(); };
L::L(int a, int b) : v(a * 10 + b) { lfBuilt(this, "L"); }
L::L(const L &o) : v(o.v) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }

template <class T> struct Cur {
    T *p;
    int i;
    Cur(T *q, int j);
    int at() const { return p[i]; }
};
template <class T> Cur<T>::Cur(T *q, int j) : p(q), i(j) {}

template <class T> struct Base { typedef Cur<T> cursor; };

template <class T> struct Table : Base<T> {
    typedef Cur<T> iterator;
    typedef L item;
    typedef typename Base<T>::cursor cursor;
    T data[3];
    int take(iterator c) const { return c.at(); }
    int peek(int j) { return iterator(data, j).at(); }
    int pass(int j) { return take(iterator(data, j)); }
    void drop(int j) { (void)iterator(data, j); }
    int ledger(int a, int b) const { return item(a, b).v; }
    int viaBase(int j) { return cursor(data, j).at(); }
    iterator from(int j) { return iterator(data, j); }
    item made(int a, int b) const { return item(a, b); }
};

int main() {
    lfWatch();
    L z(1, 2);
    Table<int> t;
    t.data[0] = 5;
    t.data[1] = 6;
    t.data[2] = 7;
    t.drop(0);
    printf("%d %d %d %d %d\n", t.peek(1), t.pass(2), t.ledger(3, 4), t.viaBase(0), z.v);
    printf("%d %d\n", t.from(2).at(), t.made(5, 6).v);
    return 0;
}
