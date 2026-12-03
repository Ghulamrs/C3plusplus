// R5-d step 8: `iterator(c ? leftmost(head_.left) : &head_, &head_)` - a member type's functional cast whose argument is a
// conditional with an arm the read chose (a call of a plain function) and the address of a member; the const form, an
// arithmetic conditional over a call, and a ledger class's temporary; made from the read under -templates=subst.
#include "lifetime.h"

struct Link { Link *left; int v; };

inline Link *leftmost(Link *n) { while (n->left != 0) n = n->left; return n; }
inline int twice(int x) { return x * 2; }

template <class T> struct Cur {
    Link *at;
    Link *end;
    Cur(Link *a, Link *e);
    int get() const { return at->v + (at == end ? 100 : 0); }
};
template <class T> Cur<T>::Cur(Link *a, Link *e) : at(a), end(e) {}

template <class T> struct CCur {
    const Link *at;
    const Link *end;
    CCur(const Link *a, const Link *e);
    int get() const { return at->v + (at == end ? 100 : 0); }
};
template <class T> CCur<T>::CCur(const Link *a, const Link *e) : at(a), end(e) {}

template <class T> struct Lg {
    int v;
    Lg(int a, int b);
    ~Lg();
};
template <class T> Lg<T>::Lg(int a, int b) : v(a * 10 + b) { lfBuilt(this, "Lg"); }
template <class T> Lg<T>::~Lg() { lfGone(this, "Lg"); }

template <class T> struct Tree {
    typedef Cur<T> iterator;
    typedef CCur<T> const_iterator;
    typedef Lg<T> tracked;
    Link head_;
    T pad;
    iterator begin() { return iterator(head_.left != 0 ? leftmost(head_.left) : &head_, &head_); }
    const_iterator cbegin() const { return const_iterator(head_.left != 0 ? leftmost(head_.left) : &head_, &head_); }
    int ledger(int a) const { return tracked(a > 2 ? twice(a) : a, 4).v; }
};

int main() {
    lfWatch();
    Link a = { 0, 3 };
    Link b = { &a, 9 };
    Tree<int> t;
    t.head_.left = 0;
    t.head_.v = 5;
    t.pad = 0;
    const Tree<int> &c = t;
    int e = t.begin().get(), ce = c.cbegin().get();
    t.head_.left = &b;
    printf("%d %d %d %d %d\n", e, ce, t.begin().get(), c.cbegin().get(), t.ledger(3));
    return 0;
}
