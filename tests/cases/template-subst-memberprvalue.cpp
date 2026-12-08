// R5 (m8r5e39): `keep_.put(value_type(k, V()))` - a member type's class prvalue passed to a member call, `T &&` over `const T &`.
#include <cstdio>
#include "lifetime.h"

template <class A, class B> struct Item {
    A first;
    B second;
    Item(const A &a, const B &b);
    ~Item();
};
template <class A, class B> Item<A, B>::Item(const A &a, const B &b) : first(a), second(b) { lfBuilt(this, "Item"); }
template <class A, class B> Item<A, B>::~Item() { lfGone(this, "Item"); }

template <class T> struct Keeper {
    int byRef, byMove;
    double sum;
    Keeper() : byRef(0), byMove(0), sum(0) {}
    void put(const T &t) { byRef++; sum += t.first + t.second; }
    void put(T &&t) { byMove++; sum += t.first * 2 + t.second; }
};

template <class K, class V> struct Box {
    typedef Item<K, V> value_type;
    Keeper<value_type> keep_;
    void add(const K &k) { keep_.put(value_type(k, V())); }
    void set(const K &k, const V &v) { keep_.put(value_type(k, v)); }
};

int main() {
    lfWatch();
    Box<int, int> b;
    b.add(3);
    b.set(4, 5);
    Box<char, double> d;
    d.add('A');
    d.set('B', 0.5);
    std::printf("%d %d %.1f\n", b.keep_.byRef, b.keep_.byMove, b.keep_.sum);
    std::printf("%d %d %.1f\n", d.keep_.byRef, d.keep_.byMove, d.keep_.sum);
    return 0;
}
