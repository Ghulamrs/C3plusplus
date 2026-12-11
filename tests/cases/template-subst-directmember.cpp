// R5: member templates of a class template bound with a pack - a converting constructor a trial forms, and a member function
// called directly, declared from its substituted signature - each made from the read under the class's binding and its own.
#include <cstdio>

template <class... T> struct Box {
    int n_;
    Box() : n_(sizeof...(T)) {}
    template <class U> Box(const U &u) : n_(u.n_ + 10) {}
    template <class U> int add(U u) { return n_ + u; }
};

template <class V> struct Cell {
    V v_;
    template <class U> V scaled(U k) const { return v_ * k; }
};

struct Src { int n_; };

int main() {
    Src s;
    s.n_ = 5;
    Box<int, char> b(s);
    Cell<int> c;
    c.v_ = 7;
    std::printf("%d %d %d\n", b.n_, b.add(2), c.scaled(3));
    return 0;
}
