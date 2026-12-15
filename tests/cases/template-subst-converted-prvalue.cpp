// R5: unordered_set's insert in a made body - `at != t.end()`, `const_iterator at = t.at(i)` and `const_iterator(t.at(0))`, each a prvalue of another class built by a constructor template ([class.conv.ctor]).
#include <cstdio>
#include <utility>
template <class V, class Ref, class Ptr> struct It {
    V *p;
    It(V *q) : p(q) {}
    template <class R2, class P2> It(const It<V, R2, P2> &o) : p(o.p) {}
    bool operator!=(const It &o) const { return p != o.p; }
};
template <class T> struct Table {
    typedef It<T, T &, T *> iterator;
    typedef It<T, const T &, const T *> const_iterator;
    T a[3];
    iterator at(int i) { return iterator(&a[i]); }
    iterator end() { return iterator(&a[2]); }
};
template <class T> struct Set {
    typedef typename Table<T>::const_iterator const_iterator;
    Table<T> t;
    std::pair<const_iterator, bool> put(int i) {
        const_iterator at = t.at(i);
        if (at != t.end()) return std::pair<const_iterator, bool>(at, false);
        return std::pair<const_iterator, bool>(const_iterator(t.at(0)), true);
    }
};
int main() {
    Set<int> s = { { { 7, 8, 9 } } };
    Set<double> d = { { { 1.5, 2.5, 3.5 } } };
    std::printf("%d %d %d %d %g %d\n", *s.put(1).first.p, (int)s.put(1).second, *s.put(2).first.p, (int)s.put(2).second, *d.put(2).first.p, (int)d.put(0).second);
    return 0;
}
