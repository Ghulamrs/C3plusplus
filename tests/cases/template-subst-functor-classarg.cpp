// R5-c step 28c: a function object's call over a class argument by reference - `h_(k)` as <unordered_map> calls its
// hasher; Hash's operator() is used in main before Table calls it, Fresh's is not (the scalar rule keeps it as REF).
#define LF_BALANCE_ONLY
#include "lifetime.h"

struct Key {
    int k;
    explicit Key(int v);
    Key(const Key &o);
    ~Key();
};
Key::Key(int v) : k(v) { lfBuilt(this, "Key"); }
Key::Key(const Key &o) : k(o.k) { lfBuilt(this, "Key"); }
Key::~Key() { lfGone(this, "Key"); }

template <class T> struct Hash {
    int operator()(const T &t) const { return t.k * 3; }
    int operator()(int n) const { return n * 5; }
};

template <class T> struct Fresh {
    int operator()(const T &t) const { return t.k + 100; }
};

template <class H> struct Bucket {
    H h_;
    int slot(const Key &k) const { return h_(k); }
    int slotN(int n) const { return h_(n); }
};

template <class H> struct Table {
    Bucket<H> b_;
    int find(const Key &k) const { return b_.slot(k); }
    int both(Key &k) const { Key local(k.k + 1); return b_.slot(local) * 100 + b_.slot(k); }
};

int main() {
    lfWatch();
    Key a(5);
    Hash<Key> h;
    printf("%d\n", h(a));
    Table<Hash<Key> > t;
    printf("%d %d\n", t.find(a), t.b_.slotN(4));
    printf("%d\n", t.both(a));
    Key b(7);
    Table<Fresh<Key> > u;
    printf("%d\n", u.find(b));
    return 0;
}
