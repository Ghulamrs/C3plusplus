// R5-d step 7: `iterator(&head_, &head_)` - a functional cast to the class template's own member type whose arguments are not
// type-dependent, which the read takes for a call it resolves to nothing - read off, passed on, returned, chosen by a
// conditional, and of a ledger class's (built and destroyed); made from the read under -templates=subst.
#include "lifetime.h"

struct Link { int v; };

template <class T> struct Cur {
    Link *at;
    Link *end;
    Cur(Link *a, Link *e);
    int get() const { return at->v + (at == end ? 100 : 0); }
};
template <class T> Cur<T>::Cur(Link *a, Link *e) : at(a), end(e) {}

template <class T> struct Lg {
    int v;
    Lg(int a, int b);
    ~Lg();
};
template <class T> Lg<T>::Lg(int a, int b) : v(a * 10 + b) { lfBuilt(this, "Lg"); }
template <class T> Lg<T>::~Lg() { lfGone(this, "Lg"); }

template <class T> struct Tree {
    typedef Cur<T> iterator;
    typedef Lg<T> tracked;
    Link head_;
    Link other_;
    T pad;
    iterator begin() { return iterator(&other_, &head_); }
    iterator end() { return iterator(&head_, &head_); }
    int peek() { return iterator(other_.v != 0 ? &other_ : &head_, &head_).get(); }
    int take(iterator c) const { return c.get(); }
    int pass() { return take(iterator(&head_, &head_)); }
    int ledger(int a) const { return tracked(a, 4).v; }
};

int main() {
    lfWatch();
    Tree<int> t;
    t.head_.v = 5;
    t.other_.v = 7;
    t.pad = 0;
    printf("%d %d %d %d %d\n", t.begin().get(), t.end().get(), t.peek(), t.pass(), t.ledger(3));
    return 0;
}
