// R5 (m8r5e12): a dependent-name call over a call the walk has not chosen yet - a function template's, deduced at the
// instantiation - as `take(twice(v_))` of a member, `at(pick(p_, j))` and `ns::h(twice(v_))` qualified; made under
// -templates=subst once the argument's call is chosen.
#include <stdio.h>

namespace ns {
int h(int n) { return n * 3; }
int h(double d) { return static_cast<int>(d) + 100; }
}

template <class U> U twice(U n) { return n + n; }
template <class U> U *pick(U *p, unsigned j) { return p + j; }

template <class T> struct Box {
    T v_;
    T data[3];
    T *p_;
    int k_;
    explicit Box(T v);
    int take(int n) { return n + 1; }
    int take(double d) { return static_cast<int>(d * 10); }
    int at(T *p) { return static_cast<int>(*p) + k_; }
    int one() { return take(twice(v_)); }
    int two(unsigned j) { return at(pick(p_, j)); }
    int three() { return ns::h(twice(v_)); }
};
template <class T> Box<T>::Box(T v) : v_(v), p_(data), k_(0) { data[0] = v; data[1] = v + 1; data[2] = v + 2; }

int main() {
    Box<int> a(4);
    Box<double> b(1.5);
    printf("%d %d %d\n", a.one(), a.two(2), a.three());
    printf("%d %d %d\n", b.one(), b.two(1), b.three());
    return 0;
}
