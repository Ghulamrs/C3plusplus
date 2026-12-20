// [expr.prim.id.unqual]/2: an enumerator passed to a class member's constructor is a prvalue, so the made body ranks the
// member's constructors over it as the replay does, the member's class a specialization over the binding.
#include <stdio.h>

enum Tag { keyed, valued };

template <class A, class B> struct Two {
    A first;
    B second;
    Two(Tag t, const A &a) : first(a), second(t == keyed ? 1 : 2) {}
    Two(const A &a, const B &b) : first(a), second(b) {}
};

template <class K> struct Node {
    Two<K, long> value;
    explicit Node(const K *k) : value(keyed, *k) {}
    Node(const K *k, long v) : value(*k, v) {}
};

int main() {
    int k = 5;
    double d = 2.5;
    Node<int> a(&k);
    Node<double> b(&d);
    Node<int> c(&k, 9);
    printf("%d %ld %.1f %ld %d %ld\n", a.value.first, a.value.second, b.value.first, b.value.second, c.value.first, c.value.second);
    return 0;
}
