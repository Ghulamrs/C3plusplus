// R5: <__hash_table>'s insert: `linkNew(new Node<V>(v), h)` by a dependent name the definition found as a member, returning
// an iterator class by value - one word wide, and three (returned indirectly). The ledger balances.
#include "lifetime.h"

struct D { int v; D(int x); D(const D &o); ~D(); };
D::D(int x) : v(x) { lfBuilt(this, "D"); }
D::D(const D &o) : v(o.v + 100) { lfBuilt(this, "D"); }
D::~D() { lfGone(this, "D"); }

struct Link { Link *next; int hash; Link() : next(0), hash(0) {} };

template <class V> struct Node : Link {
    V value;
    explicit Node(const V &v) : value(v) {}
};

struct Iter { Link *at; };
struct Pos { Link *at; Link *before; int bucket; };

template <class V> struct Table {
    Link head_;
    unsigned size_;
    Iter linkNew(Link *made, int h) { made->hash = h; made->next = head_.next; head_.next = made; size_++; Iter i; i.at = made; return i; }
    Pos placeNew(Link *made, int h) { Pos p; p.before = head_.next; linkNew(made, h); p.at = made; p.bucket = h % 7; return p; }
    Iter insertNew(const V &v, int h) {
        Iter i = linkNew(new Node<V>(v), h);
        int seen = i.at->hash;
        size_ += seen > 100 ? 1 : 0;
        return i;
    }
    int insertAt(const V &v, int h) {
        Pos p = placeNew(new Node<V>(v), h);
        return p.bucket + (p.before == 0 ? 10 : 20);
    }
    V &value(Iter i) { return static_cast<Node<V> *>(i.at)->value; }
    void clear() {
        while (head_.next != 0) { Link *l = head_.next; head_.next = l->next; delete static_cast<Node<V> *>(l); }
        size_ = 0;
    }
};

int main() {
    lfWatch();
    {
        Table<D> td;
        td.size_ = 0;
        D d1(1);
        Iter i = td.insertNew(d1, 41);
        printf("%d %u", td.value(i).v, td.size_);
        int b = td.insertAt(d1, 30);
        printf(" %d %u\n", b, td.size_);
        td.clear();
    }
    Table<int> ti;
    ti.size_ = 0;
    Iter j = ti.insertNew(5, 200);
    printf("%d %u", ti.value(j), ti.size_);
    printf(" %d %u\n", ti.insertAt(6, 9), ti.size_);
    ti.clear();
    return 0;
}
