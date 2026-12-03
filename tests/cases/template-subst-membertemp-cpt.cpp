// R5-d step 9: a conditional whose arms are `Link *` (a call) and `const Link *` (`&head_` in a const member) meets at
// [expr.cond]/6's composite pointer type, `const Link *` - passed to a functional cast, to a function template that
// deduces from it, and returned from the body; made from the read under -templates=subst.
#include <stdio.h>

struct Link { Link *left; int v; };

inline Link *leftmost(Link *n) { while (n->left != 0) n = n->left; return n; }

template <class P> int value(P p) { return p->v; }

template <class T> struct CCur {
    const Link *at;
    const Link *end;
    CCur(const Link *a, const Link *e);
    int get() const { return at->v + (at == end ? 100 : 0); }
};
template <class T> CCur<T>::CCur(const Link *a, const Link *e) : at(a), end(e) {}

template <class T> struct Tree {
    typedef CCur<T> const_iterator;
    Link head_;
    T pad;
    const_iterator begin() const { return const_iterator(head_.left != 0 ? leftmost(head_.left) : &head_, &head_); }
    int first() const { return value(head_.left != 0 ? leftmost(head_.left) : &head_); }
    const Link *pick(bool c) const { return c ? leftmost(head_.left) : &head_; }
};

int main() {
    Link a = { 0, 3 };
    Link b = { &a, 9 };
    Tree<int> t;
    t.head_.left = 0;
    t.head_.v = 5;
    t.pad = 0;
    const Tree<int> &c = t;
    int e = c.begin().get(), f = c.first();
    t.head_.left = &b;
    printf("%d %d %d %d %d %d\n", e, f, c.begin().get(), c.first(), c.pick(true)->v, c.pick(false)->v);
    return 0;
}
