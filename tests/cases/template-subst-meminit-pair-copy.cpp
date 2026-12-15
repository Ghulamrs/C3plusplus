// R5: a node's mem-initialiser copying a `pair<const K, V>`, beside pair's constructor from a `pair<K, V>` that a constructor template reaches ([over.ics.rank]/2).
#include <cstdio>
#include <string>
#include <utility>
template <class V> struct Node {
    V value;
    Node *next;
    explicit Node(const V &v) : value(v), next(0) {}
};
int main() {
    const std::pair<const std::string, int> a(std::string("abc"), 4);
    const std::pair<const std::string, double> b(std::string("de"), 2.5);
    Node<std::pair<const std::string, int> > n(a);
    Node<std::pair<const std::string, double> > m(b);
    std::printf("%s %d %s %g\n", n.value.first.c_str(), n.value.second, m.value.first.c_str(), m.value.second);
    return 0;
}
