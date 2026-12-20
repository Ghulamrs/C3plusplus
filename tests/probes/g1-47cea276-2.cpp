#include <cstdio>
#include <vector>
template <class T> struct Box { T v; Box() : v() {} explicit Box(T x) : v(x) {} T get() const { return v; } };
template <class T> struct Nest { Box<Box<T> > in; T peel() const { return in.get().get(); } };
template <class T> struct Outer {
    T base;
    template <class U> int inner(U u) {
        Nest<U> n;
        Box<std::vector<U> > bv;
        bv.v.push_back(u);
        return static_cast<int>(n.peel()) + static_cast<int>(bv.get().size());
    }
    int plain() { Nest<double> n; std::vector<Box<char> > vb(3); return static_cast<int>(n.peel()) + static_cast<int>(vb.size()); }
};
template <class E> int user(E e) {
    Nest<E> n;
    Box<std::vector<E> > bv;
    bv.v.push_back(e);
    bv.v.push_back(e);
    std::vector<Box<char> > vb(2);
    Nest<double> nd;
    return static_cast<int>(n.peel()) + static_cast<int>(bv.get().size() + vb.size()) + static_cast<int>(nd.peel());
}
template <class E> int viaOuter(E e) {
    Outer<E> o;
    return o.inner(e) + o.inner('c') + o.plain();
}
int main() {
    std::printf("%d %d %d %d\n", user(1), viaOuter(2), user('x'), viaOuter(2.5));
    return 0;
}
