// R5: <__tree>'s insert after the `new`: a member a dependent name found, passed a scoped static call (`K::get(v)`), chosen
// once the walk asked the call it is passed; then the made node linked. The ledger balances.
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

template <class V, class K> struct Table {
    Link head_;
    unsigned size_;
    int last_;
    Link *place(const int &key, int *seen) { *seen = key; last_ = key; return key < 0 ? head_.next : 0; }
    Link *link(Link *made, int seen) { made->next = head_.next; head_.next = made; size_ += seen > 0 ? 1 : 2; return made; }
    Link *insertCopy(const V &v) {
        int seen = 0;
        Link *had = place(K::get(v), &seen);
        if (had != 0) return had;
        return link(new Node<V>(v), seen);
    }
    Link *insertMove(V &&v) {
        int seen = 0;
        place(K::get(v), &seen);
        return link(new Node<V>(mv(v)), seen);
    }
    V &value(Link *l) { return static_cast<Node<V> *>(l)->value; }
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
        Link *l = td.insertCopy(d1);
        printf("%d %d", td.value(l).v, td.last_);
        l = td.insertMove(mv(d2));
        printf(" %d %d %u\n", td.value(l).v, td.last_, td.size_);
        td.clear();
    }
    Table<int, IKey> ti;
    ti.size_ = 0;
    int a = 5;
    Link *m = ti.insertCopy(a);
    printf("%d", ti.value(m));
    m = ti.insertMove(7);
    printf(" %d %d %u\n", ti.value(m), ti.last_, ti.size_);
    ti.clear();
    return 0;
}
