// R5-c step 28: a member call on a bound class over a class argument bound by reference - `tree_.findLink(k)` as <map>
// calls it; a `const K &` beside an `int` overload, and a `K &`, each an lvalue of the class itself (identity, no temporary).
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

template <class K> struct Tree {
    int base_;
    int findLink(const K &k) const { return base_ + k.k; }
    int findLink(int n) const { return base_ - n; }
    void bump(K &k) { k.k += base_; }
};

template <class K> struct Map {
    Tree<K> tree_;
    int find(const K &k) const { return tree_.findLink(k); }
    int count(int n) const { return tree_.findLink(n); }
    int touch(K &k) { tree_.bump(k); return k.k; }
    int both(K &k) { Key local(k.k + 1); return tree_.findLink(local) * 100 + tree_.findLink(k); }
};

int main() {
    lfWatch();
    Map<Key> m;
    m.tree_.base_ = 10;
    Key a(5);
    printf("%d %d\n", m.find(a), m.count(3));
    int t = m.touch(a);
    printf("%d %d\n", t, a.k);
    printf("%d\n", m.both(a));
    return 0;
}
