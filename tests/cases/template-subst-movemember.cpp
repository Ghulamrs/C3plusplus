// R5: a class member built by a mem-initialiser from `std::move(v)`, a call returning an xvalue of the member's class -
// its move constructor, as from `static_cast<V &&>(v)`; a const xvalue's copy constructor replays.
#include <utility>
extern "C" int printf(const char *, ...);

struct Big {
    int v;
    explicit Big(int x) : v(x) { printf("+%d ", v); }
    Big(const Big &o) : v(o.v + 100) { printf("copy%d ", v); }
    Big(Big &&o) : v(o.v + 1000) { o.v = -1; printf("move%d ", v); }
    ~Big() { printf("~%d ", v); }
};

template <class V> struct Node {
    V value;
    int height;
    explicit Node(V &&v) : value(std::move(v)) { height = 1; }
};

template <class V> struct Held {
    V value;
    explicit Held(const V &v) : value(std::move(v)) {}
};

int main() {
    Big b(3);
    Node<Big> n(std::move(b));
    printf("| %d %d %d\n", n.value.v, n.height, b.v);
    std::pair<const int, Big> p(1, Big(4));
    Node<std::pair<const int, Big> > m(std::move(p));
    printf("| %d %d\n", m.value.first, m.value.second.v);
    Held<Big> h(n.value);
    printf("| %d %d\n", h.value.v, n.value.v);
    return 0;
}
