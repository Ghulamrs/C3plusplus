// R5-c: `order::less(KeyOf::get(nodeValue(n)), k)` as include/__tree writes it - a static member called through the bound class's
// member typedef and through a type parameter, over the bound class's own static member returning a reference, whose
// reference return is an lvalue argument ([expr.call]/11).
#include <stdio.h>

template <class T> struct Order {
    static bool less(const T &a, const T &b) { return a < b; }
};

struct Pair { int key; int val; };
struct KeyOfPair {
    typedef int key_type;
    static const int &get(const Pair &p) { return p.key; }
};
struct Link { Link *next; };
struct Node : Link { Pair value; };

template <class V, class KeyOf> struct Tree {
    typedef typename KeyOf::key_type key_type;
    typedef Order<key_type> order;
    static V &nodeValue(Link *n) { return static_cast<Node *>(n)->value; }
    int countBelow(Link *n, const key_type &k) const {
        int c = 0;
        while (n != 0) {
            if (order::less(KeyOf::get(nodeValue(n)), k)) c++;
            n = n->next;
        }
        return c;
    }
};

int main() {
    Node a, b, c;
    a.value.key = 3;
    b.value.key = 7;
    c.value.key = 1;
    a.next = &b;
    b.next = &c;
    c.next = 0;
    Tree<Pair, KeyOfPair> t;
    printf("%d %d %d\n", t.countBelow(&a, 4), t.countBelow(&a, 8), t.countBelow(&a, 0));
    printf("%d\n", Tree<Pair, KeyOfPair>::nodeValue(&b).key);
    return 0;
}
