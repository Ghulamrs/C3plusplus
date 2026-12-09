// R5 (m8r5e78): a const member through `const_cast<C *>(this)` - __hash_table:84's `const_iterator find(const Key &k) const
// { return const_cast<__hash_table *>(this)->find(k); }`, its iterator converted by a constructor template; under the ledger.
#define LF_BALANCE_ONLY
#include "lifetime.h"

template <class V, class Ref> struct Iter {
    V *p;
    Iter() : p(0) {}
    explicit Iter(V *q) : p(q) {}
    template <class R2> Iter(const Iter<V, R2> &o) : p(o.p) {}
    Ref operator*() const { return *p; }
};

template <class V> struct Table {
    typedef Iter<V, V &> iterator;
    typedef Iter<V, const V &> const_iterator;
    V v[4];
    int n;
    Table() : n(0) {}
    void add(const V &x) { v[n++] = x; }
    iterator find(const V &k) {
        for (int i = 0; i < n; i++)
            if (v[i] == k) return iterator(&v[i]);
        return iterator();
    }
    const_iterator find(const V &k) const { return const_cast<Table *>(this)->find(k); }
    int count(const V &k) const { return find(k).p != 0 ? 1 : 0; }
};

int main() {
    lfWatch();
    Table<int> t;
    t.add(3);
    t.add(7);
    const Table<int> &c = t;
    printf("%d %d\n", *c.find(7), c.count(5));
    Table<double> d;
    d.add(2.5);
    const Table<double> &e = d;
    printf("%g %d\n", *e.find(2.5), e.count(2.5));
    return 0;
}
