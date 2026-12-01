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

template <class T> struct Table {
    typedef Cur<T> iterator;
    typedef L item;
    T data[2];
    T *slots[2];
    item keep;
    Table() : keep(0, 9) {}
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
    return 0;
}
