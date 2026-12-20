#include <cstdio>
struct Leaf { int n; };
struct Mid { Leaf leaf; Leaf *pl; int k; };
struct Top { Mid mid; };
struct Walker {
    int depth;
    template <class T> int visit(const T &t, int lvl) { depth = lvl > depth ? lvl : depth; return t.n; }
    template <class T> int visit(T *t, int lvl) { depth = lvl > depth ? lvl : depth; return t->n * 10; }
    template <class M> int mid(const M &m, int lvl) { return visit(m.leaf, lvl + 1) + visit(m.pl, lvl + 1) + m.k; }
    template <class T> int top(const T &t) { return mid(t.mid, 1) + mid(t.mid, 5); }
    template <class T, class U> int pairUp(const T &t, const U &u) { return top(t) * 2 + mid(u, 0); }
};
int main() {
    Top t; t.mid.leaf.n = 3; Leaf other; other.n = 4; t.mid.pl = &other; t.mid.k = 100;
    Walker w; w.depth = 0;
    int a = w.top(t);
    int d1 = w.depth;
    int b = w.pairUp(t, t.mid);
    std::printf("%d %d %d %d\n", a, d1, b, w.depth);
    return 0;
}
