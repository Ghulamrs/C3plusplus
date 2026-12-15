// R5: `const_iterator(p)` in a made body, its type another template's member - a cast to a class makes its temporary through the constructor the read picks ([expr.type.conv]).
#include <cstdio>
#include <utility>
template <class Ref, class Ptr> struct It {
    Ptr p;
    It(Ptr q) : p(q) {}
    template <class R2, class P2> It(const It<R2, P2> &o) : p(o.p) {}
};
template <class T> struct Table {
    typedef It<T &, T *> iterator;
    typedef It<const T &, const T *> const_iterator;
    T a[2];
    iterator at(int i) { return iterator(&a[i]); }
};
template <class T> struct Holder {
    typedef typename Table<T>::iterator iterator;
    typedef typename Table<T>::const_iterator const_iterator;
    Table<T> t;
    std::pair<const_iterator, bool> first() { return std::pair<const_iterator, bool>(const_iterator(&t.a[0]), true); }
    std::pair<const_iterator, bool> second() { return std::pair<const_iterator, bool>(const_iterator(&t.a[1]), false); }
};
int main() {
    Holder<int> h = { { { 7, 8 } } };
    Holder<double> d = { { { 1.5, 2.5 } } };
    std::printf("%d %d %g %d\n", *h.first().first.p, *h.second().first.p, *d.second().first.p, (int)d.first().second);
    return 0;
}
