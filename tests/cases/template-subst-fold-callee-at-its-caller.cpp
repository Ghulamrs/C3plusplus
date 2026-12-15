// A held body a const local's initialiser calls is made where its caller is made, as the replay's fold makes it, not ahead of the
// whole batch: here `height` stays after `value`, as the program declares them.
#include <stdio.h>
struct Link { Link *l, *r; int h; };
template <class T> struct Node : Link { T v; };
template <class T> struct Tree {
    Node<T> root;
    static T &value(Link *n) { return static_cast<Node<T> *>(n)->v; }
    static int height(const Link *n) { return n != 0 ? n->h : 0; }
    static void update(Link *n) {
        const int a = height(n->l), b = height(n->r);
        n->h = (a > b ? a : b) + 1;
    }
    T run() {
        root.l = root.r = 0;
        value(&root) = 7;
        update(&root);
        return value(&root) + root.h;
    }
};
int main() {
    Tree<int> t;
    Tree<long> u;
    printf("%d %ld\n", t.run(), u.run());
    return 0;
}
