// R5 (m8r5k1): a made class's own private member function called through another object of it, from its member's body.
#include <stdio.h>

template <class T> struct Box {
    explicit Box(T v);
    bool same(const Box &o) const { return o.get() == get(); }
    T sum(Box &o) { return o.add(1) + v_; }
private:
    T get() const { return v_; }
    T add(T k) { v_ += k; return v_; }
    T v_;
};

template <class T> Box<T>::Box(T v) : v_(v) {}

int main() {
    Box<int> a(4), b(4), c(6);
    const bool s1 = a.same(b), s2 = a.same(c);
    const int t = a.sum(c);
    printf("%d %d %d\n", s1 ? 1 : 0, s2 ? 1 : 0, t);
    return 0;
}
