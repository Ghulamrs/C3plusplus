// R5-b: a member reached through a cast to a node class template over the bound type, `static_cast<Node<V> *>(n)->value`,
// as __tree's iterator: the node class made at first need, a scalar and a class value, by reference and by pointer.
extern "C" int printf(const char *, ...);

struct Link { Link *next; };
template <class V> struct Node : Link { V value; };
struct P { int a; double b; };

template <class V> struct Iter {
    Link *n_;
    V &operator*() const { return static_cast<Node<V> *>(n_)->value; }
    V *operator->() const { return &static_cast<Node<V> *>(n_)->value; }
    const V &peek() const { return static_cast<const Node<V> *>(n_)->value; }
    static V &at(Link *n) { return static_cast<Node<V> *>(n)->value; }
};

int main() {
    Node<int> i;
    i.next = 0;
    i.value = 7;
    Iter<int> it = { &i };
    *it += 2;
    Node<P> p;
    p.next = &i;
    p.value.a = 3;
    p.value.b = 1.5;
    Iter<P> ip = { &p };
    ip->a += 4;
    printf("%d %d %d %g %d\n", *it, it.peek(), ip->a, (*ip).b, Iter<int>::at(p.next) + ip.peek().a);
    return 0;
}
