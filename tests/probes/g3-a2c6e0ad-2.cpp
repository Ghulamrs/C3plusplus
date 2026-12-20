#include <cstdio>
int cp = 0, tp = 0, dflt = 0;
struct Leaf { int v; Leaf() : v(-1) { dflt++; } Leaf(int x) : v(x) {} Leaf(const Leaf &o) : v(o.v) { cp++; } };
template <class A, class B> struct Pr {
    A first; B second;
    Pr() : first(), second() {}
    Pr(const A &a, const B &b) : first(a), second(b) {}
    template <class U, class V> Pr(const Pr<U, V> &p) : first(p.first), second(p.second) { tp++; }
};
template <class K, class V> struct Node {
    Pr<const K, V> kv; int extra;
    Node(const K &k) : kv(k, V()), extra(1) {}
    Node(const K &k, const V &v) : kv(k, v), extra(2) {}
    Node(const Pr<K, V> &p) : kv(p), extra(3) {}
    Node() : kv(), extra(4) {}
};
template <class K, class V> struct Wrap {
    Node<K, V> n; K keep; Pr<K, K> twice;
    Wrap(const K &k, const V &v) : n(k, v), keep(k), twice(k, k) {}
    Wrap(const Pr<K, V> &p) : n(p), keep(p.first), twice(p.first, keep) {}
    Wrap() : n(), keep(), twice() {}
};
int main() {
    typedef Pr<Pr<Leaf, long>, Leaf> PPL; typedef Pr<Pr<Pr<int, char>, Leaf>, Pr<Leaf, double> > Deep;
    PPL k(Pr<Leaf, long>(Leaf(3), 4L), Leaf(5)); Deep dk(Pr<Pr<int, char>, Leaf>(Pr<int, char>(1, 'c'), Leaf(2)), Pr<Leaf, double>(Leaf(6), 0.5));
    int c0 = cp;
    Node<PPL, int> n1(k), n2(k, 9), n3(Pr<PPL, int>(k, 7)), n4; int c1 = cp - c0;
    Wrap<PPL, Leaf> w1(k, Leaf(8)), w2(Pr<PPL, Leaf>(k, Leaf(1))), w3; int c2 = cp - c0 - c1;
    Wrap<Deep, PPL> wd(dk, k); int c3 = cp - c0 - c1 - c2;
    Pr<Pr<long, long>, Pr<short, char> > conv(Pr<long, long>(1, 2), Pr<short, char>('a', 'b'));
    std::printf("%d %d %d %d %d %d %d %d %d %c %g %ld %c\n", n1.kv.first.first.first.v, n2.kv.second, n3.kv.first.second.v, n4.kv.first.second.v + n4.extra, w1.n.kv.second.v, w2.twice.second.first.second == 4, w3.keep.second.v,
        wd.n.kv.second.first.first.v, wd.keep.first.second.v, wd.twice.first.first.first.second, wd.twice.second.second.second, conv.first.second, conv.second.second);
    std::printf("%d %d %d %d %d\n", c1, c2, c3, tp, dflt);
    return 0;
}
