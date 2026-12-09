// R5 (m8r5e77): a by-value parameter of a class with a destructor in a made function-template body - make_pair's
// `T1 a, T2 b` given classes (utility:78): its slot, its copy on to a callee, its destruction (Itanium: the caller's).
#define LF_BALANCE_ONLY
#include "lifetime.h"

struct Box {
    int v;
    Box(int x);
    Box(const Box &o);
    ~Box();
};
Box::Box(int x) : v(x) { lfBuilt(this, "Box"); }
Box::Box(const Box &o) : v(o.v) { lfBuilt(this, "Box"); }
Box::~Box() { lfGone(this, "Box"); }

template <class A, class B> struct Two {
    A first;
    B second;
    Two(const A &a, const B &b);
    Two(const Two &o);
    ~Two();
};
template <class A, class B> Two<A, B>::Two(const A &a, const B &b) : first(a), second(b) { lfBuilt(this, "Two"); }
template <class A, class B> Two<A, B>::Two(const Two &o) : first(o.first), second(o.second) { lfBuilt(this, "Two"); }
template <class A, class B> Two<A, B>::~Two() { lfGone(this, "Two"); }

template <class A, class B> Two<A, B> makeTwo(A a, B b) { return Two<A, B>(a, b); }
template <class T> int valueOf(T t) { return t.v; }
template <class T> int passOn(T t) { return valueOf(t) + 1; }

int main() {
    lfWatch();
    Box one(1), two(2);
    Two<Box, Box> p = makeTwo(one, two);
    printf("%d %d\n", p.first.v, p.second.v);
    Two<Box, int> q = makeTwo(Box(5), 6);
    printf("%d %d\n", q.first.v, q.second);
    printf("%d %d\n", valueOf(one), passOn(Box(8)));
    return 0;
}
