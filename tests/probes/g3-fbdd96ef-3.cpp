#include <cstdio>
int made = 0, cp = 0, dt = 0;
template <class T> struct Pos {
    T *p;
    Pos(T *q) : p(q) { made++; }
};
template <class T> struct CPos {
    const T *p; int tag;
    CPos(const Pos<T> &o) : p(o.p), tag(9) { made++; }
};
template <class T> struct Res { T v; int n; Res(T a, int b) : v(a), n(b) {} };
template <class T> struct Store {
    T items[4];
    Res<T> take(CPos<T> at, int k) { return Res<T>(*at.p, at.tag + k); }
    T pick(CPos<T> a, CPos<T> b) { return *a.p + *b.p; }
    T first(int k, CPos<T> a) { return *a.p * k; }
};
template <class T> struct Front {
    Store<T> s_;
    typedef Pos<T> iterator; typedef CPos<T> const_iterator;
    Front() { for (int i = 0; i < 4; i++) s_.items[i] = (T)(i + 1); }
    iterator at(int i) { return iterator(s_.items + i); }
    Res<T> take(iterator i, int k) { return s_.take(const_iterator(i), k); }
    T pick(iterator a, iterator b) { return s_.pick(const_iterator(a), const_iterator(b)); }
    T first(iterator a) { return s_.first(3, const_iterator(a)); }
    T chain(int i, int j) { return s_.pick(const_iterator(at(i)), const_iterator(at(j))); }
};
int main() {
    Front<int> f; Front<double> d; Front<char> c;
    Res<int> r = f.take(f.at(2), 1);
    Res<double> q = d.take(d.at(3), 2);
    std::printf("%d %d %g %d %d %g %d %d\n", r.v, r.n, q.v, q.n, f.pick(f.at(0), f.at(3)), d.first(d.at(1)), c.pick(c.at(1), c.at(2)), f.chain(1, 2));
    std::printf("%d\n", made);
    return 0;
}
