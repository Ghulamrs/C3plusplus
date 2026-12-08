// R5: <__tree>'s and <__hash_table>'s insert after the `new`: a member a dependent name found that returns a class (an
// iterator), and one passed a scoped static call (`K::get(v)`), chosen once the walk asked the calls it is passed. The ledger balances.
#include "lifetime.h"

template <class T> T &&mv(T &x) { return static_cast<T &&>(x); }

struct D { int v; D(int x); D(const D &o); D(D &&o); ~D(); };
D::D(int x) : v(x) { lfBuilt(this, "D"); }
D::D(const D &o) : v(o.v + 100) { lfBuilt(this, "D"); }
D::D(D &&o) : v(o.v + 1000) { lfBuilt(this, "D"); }
D::~D() { lfGone(this, "D"); }

struct DKey { static const int &get(const D &d) { return d.v; } };
struct IKey { static const int &get(const int &i) { return i; } };

struct Link { Link *next; Link() : next(0) {} };

template <class V> struct Node : Link {
    V value;
    explicit Node(const V &v) : value(v) {}
    explicit Node(V &&v) : value(mv(v)) {}
};

template <class V> struct Iter {
    Link *at;
    explicit Iter(Link *l) : at(l) {}
    V &value() const { return static_cast<Node<V> *>(at)->value; }
};

template <class V, class K> struct Table {
    typedef Iter<V> iterator;
    Link head_;
    unsigned size_;
    int last_;
    Link *place(const int &key, int *seen) { *seen = key; last_ = key; return key < 0 ? head_.next : 0; }
    iterator linkNew(Link *made) { made->next = head_.next; head_.next = made; size_++; return iterator(made); }
    iterator insertCopy(const V &v) {
        int seen = 0;
        Link *had = place(K::get(v), &seen);
        if (had != 0) return iterator(had);
        return linkNew(new Node<V>(v));
    }
    iterator insertMove(V &&v) {
        int seen = 0;
        place(K::get(v), &seen);
        return linkNew(new Node<V>(mv(v)));
    }
    void clear() {
        while (head_.next != 0) { Link *l = head_.next; head_.next = l->next; delete static_cast<Node<V> *>(l); }
        size_ = 0;
    }
};

int main() {
    lfWatch();
    {
        Table<D, DKey> td;
        td.size_ = 0;
        D d1(1), d2(2);
        Iter<D> i = td.insertCopy(d1);
        printf("%d %d", i.value().v, td.last_);
        i = td.insertMove(mv(d2));
        printf(" %d %d %u\n", i.value().v, td.last_, td.size_);
        td.clear();
    }
    Table<int, IKey> ti;
    ti.size_ = 0;
    int a = 5;
    printf("%d", ti.insertCopy(a).value());
    printf(" %d %d %u\n", ti.insertMove(7).value(), ti.last_, ti.size_);
    ti.clear();
    return 0;
}
