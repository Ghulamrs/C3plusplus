#include <cstdio>
int cp = 0, dt = 0;
struct It { int p; It(int x = 0) : p(x) {} };
struct CIt { int p; CIt(const It &i) : p(i.p + 100) {} };
struct DIt { int p; DIt(const It &i) : p(i.p + 200) {} DIt(const DIt &o) : p(o.p) { cp++; } ~DIt() { dt++; } };
template <class K> struct Tab {
    K base;
    It erase(CIt at) { return It(at.p + (int)base); }
    int erase2(CIt a, CIt b, int k) { return a.p * 1000 + b.p + k; }
    It eraseD(DIt at) { return It(at.p + (int)base); }
    void drop(CIt at) { base += at.p; }
};
template <class K> struct Map {
    Tab<K> t_;
    typedef It iterator; typedef CIt const_iterator; typedef DIt d_iterator;
    Map() { t_.base = 1; }
    iterator erase(iterator at) { return t_.erase(const_iterator(at)); }
    int two(iterator a, iterator b, K k) { return t_.erase2(const_iterator(a), const_iterator(b), (int)k); }
    iterator eraseD(iterator at) { return t_.eraseD(d_iterator(at)); }
    void drop(iterator at) { t_.drop(const_iterator(at)); }
};
int main() {
    Map<int> m; Map<long long> l; Map<double> d;
    It i(5), j(7);
    int a = m.erase(i).p, b = l.two(i, j, 3), c = d.eraseD(j).p;
    m.drop(j); l.drop(i);
    std::printf("%d %d %d %d %lld\n", a, b, c, m.t_.base, l.t_.base);
    std::printf("%d %d\n", cp <= 1, dt >= 1 && dt == cp + 1);
    return 0;
}
