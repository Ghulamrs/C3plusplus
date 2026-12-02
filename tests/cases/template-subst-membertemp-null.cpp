// R5-e: a class template building a temporary of its member type with a literal 0 for a pointer parameter, `iterator(0, b_, n)`
// as __hash_table's end() - the null pointer constant ranked as the replay's - read off, returned, of a ledger class, and a
// member's mem-initialiser given one; made from the read under -templates=subst.
#include "lifetime.h"

struct L { int v; L(const int *p, int b); L(const L &o); ~L(); };
L::L(const int *p, int b) : v(p == 0 ? b : *p + b) { lfBuilt(this, "L"); }
L::L(const L &o) : v(o.v) { lfBuilt(this, "L"); }
L::~L() { lfGone(this, "L"); }

template <class T> struct Cur {
    T *p;
    T *const *b;
    int i;
    Cur(T *q, T *const *c, int j);
    int at() const { return p != 0 ? *p : b[i] != 0 ? *b[i] : -1; }
};
template <class T> Cur<T>::Cur(T *q, T *const *c, int j) : p(q), b(c), i(j) {}

// As __hash_iterator: four members and a converting constructor template beside the one `stop()` returns by value.
template <class T, class R> struct Hop {
    T *n;
    T *const *b;
    unsigned nb, i;
    Hop(T *x, T *const *c, unsigned m, unsigned j);
    template <class R2> Hop(const Hop<T, R2> &o) : n(o.n), b(o.b), nb(o.nb), i(o.i) {}
    int at() const { return n != 0 ? *n : static_cast<int>(nb * 10 + i); }
};
template <class T, class R> Hop<T, R>::Hop(T *x, T *const *c, unsigned m, unsigned j) : n(x), b(c), nb(m), i(j) {}

template <class T> struct Table {
    typedef Cur<T> iterator;
    typedef Hop<T, T &> hop;
    typedef L item;
    T data[2];
    T *slots[2];
    T *const *b_;
    unsigned nb_;
    item keep;
    Table() : nb_(2), keep(0, 9) { b_ = slots; }
    hop stop() { return hop(0, b_, nb_, nb_); }
    int end() { return iterator(0, slots, 1).at(); }
    int hex() { return iterator(0x0, slots, 0).at(); }
    int ledger(int b) const { return item(0, b).v; }
    iterator from(int j) { return iterator(0, slots, j); }
};

int main() {
    lfWatch();
    Table<int> t;
    t.data[0] = 5;
    t.data[1] = 6;
    t.slots[0] = &t.data[1];
    t.slots[1] = 0;
    printf("%d %d %d %d %d\n", t.end(), t.hex(), t.ledger(4), t.from(0).at(), t.keep.v);
    printf("%d\n", t.stop().at());
    return 0;
}
