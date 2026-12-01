// R5-h: `static_cast<D *>(b)` in a class template's members, D bound to a class with b's class as a base - first (no step)
// and not first (stepped back by the base's offset, a null pointer kept null), and a class template casting to itself;
// as <__tree>'s `static_cast<__tree_node<V> *>(n)`.
#include "lifetime.h"

struct Link { Link *next; int tag; };
struct Pad { int pad[3]; };
struct Val { int v; explicit Val(int x); Val(const Val &o); ~Val(); };
Val::Val(int x) : v(x) { lfBuilt(this, "Val"); }
Val::Val(const Val &o) : v(o.v) { lfBuilt(this, "Val"); }
Val::~Val() { lfGone(this, "Val"); }

template <class T> struct First : Link { T value; explicit First(const T &v); ~First(); };
template <class T> First<T>::First(const T &v) : value(v) { next = 0, tag = 1; lfBuilt(this, "First"); }
template <class T> First<T>::~First() { lfGone(this, "First"); }

template <class T> struct Second : Pad, Link { T value; explicit Second(const T &v); ~Second(); };
template <class T> Second<T>::Second(const T &v) : value(v) { next = 0, tag = 2, pad[0] = 9; lfBuilt(this, "Second"); }
template <class T> Second<T>::~Second() { lfGone(this, "Second"); }

template <class T> struct Walk {
    static const T &first(Link *x) { return static_cast<First<T> *>(x)->value; }
    static const T &second(Link *x) { return static_cast<Second<T> *>(x)->value; }
    static int pad(const Link *x) { return static_cast<const Second<T> *>(x)->pad[0]; }
    static bool nullSecond(Link *x) { return static_cast<Second<T> *>(x) == 0; }
    static bool same(Link *x, Second<T> *s) { return static_cast<Second<T> *>(x) == s; }
    static void drop(Link *x) { if (x->tag == 1) delete static_cast<First<T> *>(x); else delete static_cast<Second<T> *>(x); }
};

template <class T> struct Self : Pad, Link {
    T value;
    explicit Self(const T &v);
    static Self *from(Link *x) { return static_cast<Self *>(x); }
    static int at(Link *x) { return from(x) == 0 ? -1 : from(x)->value; }
};
template <class T> Self<T>::Self(const T &v) : value(v) { next = 0, tag = 3; }

int main() {
    lfWatch();
    const Val a(3), b(4);
    Link *one = new First<Val>(a);
    Second<Val> *s = new Second<Val>(b);
    Link *two = s;
    printf("%d %d\n", Walk<Val>::first(one).v, Walk<Val>::second(two).v);
    printf("%d %d %d\n", Walk<Val>::pad(two), Walk<Val>::same(two, s), Walk<Val>::nullSecond(0));
    Walk<Val>::drop(one), Walk<Val>::drop(two);
    Self<int> k(7);
    printf("%d %d %d\n", Self<int>::at(&k), Self<int>::at(0), Self<int>::from(&k) == &k);
    return 0;
}
