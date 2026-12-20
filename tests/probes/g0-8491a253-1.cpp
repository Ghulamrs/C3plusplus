#include <cstdio>
#include <utility>
int conv = 0, copies = 0;
template <class V, class Ptr> struct It {
    V *p;
    It(V *q) : p(q) {}
    It(const It &o) : p(o.p) { copies++; }
    template <class P2> It(const It<V, P2> &o) : p(o.p) { conv++; }
    bool operator!=(const It &o) const { return p != o.p; }
    bool operator==(const It &o) const { return p == o.p; }
    int operator-(const It &o) const { return (int)(p - o.p); }
};
template <class V, class P> bool operator<(const It<V, P> &a, const It<V, P> &b) { return a.p < b.p; }
template <class T> struct Table {
    typedef It<T, T *> iterator;
    typedef It<T, const T *> const_iterator;
    T a[3];
    iterator at(int i) { return iterator(&a[i]); }
    iterator end() { return iterator(&a[2]); }
    const_iterator cend() const { return const_iterator(&a[2]); }
};
template <class T> struct Set {
    typedef typename Table<T>::const_iterator const_iterator;
    typedef typename Table<T>::iterator iterator;
    Table<T> t;
    std::pair<const_iterator, bool> put(int i) {
        const_iterator at = t.at(i);
        if (at != t.end()) return std::pair<const_iterator, bool>(at, false);
        return std::pair<const_iterator, bool>(const_iterator(t.at(0)), true);
    }
    int ops(int i) {
        const_iterator at(t.at(i)), e = t.cend();
        const const_iterator &r = t.at(i);
        return (at == t.end()) + (e - t.at(0)) * 10 + (r != t.end()) * 100 + (at != e) * 1000 + (t.cend() == t.end()) * 10000;
    }
    const_iterator ret(int i) { return t.at(i); }
    int assign(int i) { const_iterator at = t.at(0); at = t.at(i); iterator same = t.at(i); return at - same; }
};
int main() {
    Set<int> s = {{{7, 8, 9}}}; Set<double> d = {{{1.5, 2.5, 3.5}}};
    int a1 = *s.put(1).first.p, a2 = s.put(1).second, a3 = *s.put(2).first.p, a4 = s.put(2).second;
    double a5 = *d.put(2).first.p; int a6 = d.put(0).second;
    printf("%d %d %d %d %g %d\n", a1, a2, a3, a4, a5, a6);
    int b1 = s.ops(0), b2 = s.ops(2), b3 = d.ops(1), b4 = *s.ret(1).p, b5 = s.assign(2), b6 = d.assign(1);
    printf("%d %d %d %d %d %d %d\n", b1, b2, b3, b4, b5, b6, conv);
    return 0;
}
