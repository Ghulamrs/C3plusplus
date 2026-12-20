#include <cstdio>
template <class A, class B> struct Pr {
    A first; B second;
    Pr(const A &a, const B &b) : first(a), second(b) {}
};
template <class K, class V> struct Node {
    Pr<const K, V> kv; int extra;
    Node(const K &k) : kv(k, V()), extra(1) {}
};
int main() {
    Node<long, int> n1(5L);
    std::printf("%ld %d %d\n", n1.kv.first, n1.kv.second, n1.extra);
    return 0;
}
