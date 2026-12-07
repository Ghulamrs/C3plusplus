// R5-e: a class template building a temporary of its member type over a call the walk has not chosen yet - a function
// template's, deduced at the instantiation - as __hash_table's `iterator(f(x), ...)`: returned by value, of four members, and
// of a ledger class read off; made from the read under -templates=subst once the argument's call is chosen.
#include "lifetime.h"

struct L { int v; L(const int *p, int b); L(const L &o); ~L(); };
L::L(const int *p, int b) : v(p == 0 ? b : *p + b) { lfBuilt(this, "L"); }
L::L(const L &o) : v(o.v) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }

template <class U> U *pick(U *p, unsigned j) { return p + j; }
template <class U> unsigned twice(U n) { return static_cast<unsigned>(n) * 2; }

template <class T> struct Cur {
    T *p;
    T *const *b;
    int i;
    Cur(T *q, T *const *c, int j);
    int at() const { return p != 0 ? *p : b[i] != 0 ? *b[i] : -1; }
};
template <class T> Cur<T>::Cur(T *q, T *const *c, int j) : p(q), b(c), i(j) {}

template <class T> struct Hop {
    T *n;
    T *const *b;
    unsigned nb, i;
    Hop(T *x, T *const *c, unsigned m, unsigned j);
    int at() const { return n != 0 ? *n + static_cast<int>(nb * 10 + i) : -1; }
};
template <class T> Hop<T>::Hop(T *x, T *const *c, unsigned m, unsigned j) : n(x), b(c), nb(m), i(j) {}

template <class T> struct Table {
    typedef Cur<T> iterator;
    typedef Hop<T> hop;
    typedef L item;
    T data[3];
    T *p_;
    T *slots[2];
    T *const *b_;
    unsigned nb_;
    Table() : p_(data), nb_(2) { b_ = slots; }
    iterator from(unsigned j) { return iterator(pick(p_, j), b_, 0); }
    hop stop(unsigned j) { return hop(pick(p_, j), b_, twice(nb_), nb_); }
    int ledger(int b) const { return item(pick(p_, 1), b).v; }
};

int main() {
    lfWatch();
    Table<int> t;
    t.data[0] = 5;
    t.data[1] = 6;
    t.data[2] = 7;
    t.slots[0] = &t.data[1];
    t.slots[1] = 0;
    printf("%d %d %d\n", t.from(0).at(), t.from(2).at(), t.ledger(4));
    printf("%d\n", t.stop(1).at());
    return 0;
}
