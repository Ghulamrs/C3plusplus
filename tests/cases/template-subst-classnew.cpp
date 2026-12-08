// R5: <__tree>'s insertUnique - `new Node<V>(v)` and `new Node<V>(mv(v))`, Node<V> a class the read named over its parameter,
// built by the constructor the binding chooses (D's copy or move, C's copy, P's bytes inside Node's own constructor) and
// deleted through the base it was linked by. A local move template, not <utility>. The ledger balances.
#include "lifetime.h"

template <class T> T &&mv(T &x) { return static_cast<T &&>(x); }

struct D { int v; D(int x); D(const D &o); D(D &&o); ~D(); };
D::D(int x) : v(x) { lfBuilt(this, "D"); }
D::D(const D &o) : v(o.v + 100) { lfBuilt(this, "D"); }
D::D(D &&o) : v(o.v + 1000) { lfBuilt(this, "D"); }
D::~D() { lfGone(this, "D"); }

struct C { int v; C(int x); C(const C &o); };
C::C(int x) : v(x) {}
C::C(const C &o) : v(o.v * 2) {}

struct P { int a, b; };

struct Link { Link *next; Link() : next(0) {} };

template <class V> struct Node : Link {
    V value;
    explicit Node(const V &v) : value(v) {}
    explicit Node(V &&v) : value(mv(v)) {}
};

template <class V> struct List {
    Link head_;
    unsigned size_;
    Link *put(Link *made) { made->next = head_.next; head_.next = made; size_++; return made; }
    Link *addCopy(const V &v) { return put(new Node<V>(v)); }
    Link *addMove(V &v) { return put(new Node<V>(mv(v))); }
    V &first() { return static_cast<Node<V> *>(head_.next)->value; }
    void clear() {
        while (head_.next != 0) { Link *l = head_.next; head_.next = l->next; delete static_cast<Node<V> *>(l); }
        size_ = 0;
    }
};

int main() {
    lfWatch();
    {
        List<D> ld;
        ld.size_ = 0;
        D d1(1), d2(2);
        ld.addCopy(d1);
        printf("%d", ld.first().v);
        ld.addMove(d2);
        printf(" %d %u\n", ld.first().v, ld.size_);
        ld.clear();
    }
    List<C> lc;
    lc.size_ = 0;
    C c1(3), c2(4);
    lc.addCopy(c1);
    printf("%d", lc.first().v);
    lc.addMove(c2);
    printf(" %d\n", lc.first().v);
    lc.clear();
    List<P> lp;
    lp.size_ = 0;
    P p1 = { 5, 6 }, p2 = { 7, 8 };
    lp.addCopy(p1);
    lp.addMove(p2);
    printf("%d %d %u\n", lp.first().a, lp.first().b, lp.size_);
    lp.clear();
    return 0;
}
