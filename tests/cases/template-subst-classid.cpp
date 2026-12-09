// R5 (m8r5e74): a class template-id's functional cast returned - make_pair's `return pair<T1, T2>(a, b);` (utility:78)
// and set::insert's `return std::pair<iterator, bool>(it, made);` - a class prvalue its constructor builds; under the ledger.
#define LF_BALANCE_ONLY
#include "lifetime.h"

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
template <class A> Two<A, bool> tagged(A a, bool made) { return Two<A, bool>(a, made); }

int main() {
    lfWatch();
    Two<int, double> p = makeTwo(3, 2.5);
    printf("%d %g\n", p.first, p.second);
    Two<char, int> q = makeTwo('x', 7);
    printf("%c %d\n", q.first, q.second);
    printf("%d %d\n", tagged(9, true).first, tagged(4, false).second);
    return 0;
}
