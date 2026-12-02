// R5-d step 4: a bound class's class-typed member reached, never copied - `return n->value;` by a reference to its class and
// `&n->value`, through a cast to a node class as include/__tree's iterators; the ledger shows no copy.
#include "lifetime.h"

struct P { int a; int b; P(); P(const P &o); ~P(); };
P::P() : a(0), b(0) { lfBuilt(this, "P"); }
P::P(const P &o) : a(o.a), b(o.b) { lfBuilt(this, "P"); }
P::~P() { lfGone(this, "P"); }

struct Q { short x; double y; };

struct Link { Link *next; };
template <class V> struct Node : Link { V value; };

template <class V> struct Iter {
    Link *n_;
    V &operator*() const { return static_cast<Node<V> *>(n_)->value; }
    V *operator->() const { return &static_cast<Node<V> *>(n_)->value; }
    static V &nodeValue(Link *n) { return static_cast<Node<V> *>(n)->value; }
};

template <class V> struct ConstIter {
    const Link *n_;
    const V &operator*() const { return static_cast<const Node<V> *>(n_)->value; }
    const V *operator->() const { return &(static_cast<const Node<V> *>(n_)->value); }
};

template <class V> struct Holder {
    V held;
    Holder *self;
    V &get() { return self->held; }
    const V &peek() const { return (self->held); }
    V *where() { return &self->held; }
};

int main() {
    lfWatch();
    {
        Node<P> n0, n1;
        n0.next = &n1; n1.next = 0;
        n0.value.a = 3; n0.value.b = 4; n1.value.a = 7; n1.value.b = 8;
        Iter<P> it; it.n_ = &n0;
        (*it).a += 10;
        it->b += 20;
        Iter<P>::nodeValue(&n1).a = 70;
        ConstIter<P> ci; ci.n_ = &n0;
        printf("%d %d %d %d\n", (*ci).a, ci->b, n1.value.a, n1.value.b);
        Node<Q> q; q.next = 0; q.value.x = 5; q.value.y = 1.5;
        Iter<Q> iq; iq.n_ = &q;
        iq->x = static_cast<short>(iq->x * 3);
        ConstIter<Q> cq; cq.n_ = &q;
        printf("%d %.1f\n", static_cast<int>((*cq).x), cq->y);
        Holder<P> h; h.self = &h; h.held.a = 1; h.held.b = 2;
        h.get().a = 11;
        h.where()->b = 22;
        printf("%d %d\n", h.peek().a, h.peek().b);
    }
    return 0;
}
