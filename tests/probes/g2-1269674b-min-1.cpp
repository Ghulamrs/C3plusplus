#include <cstdio>
struct Leaf { int n; };
template <class T> int visit(const T &) { return 1; }
template <class T> int visit(const T *) { return 2; }
struct W {
    template <class T> int visit(const T &) { return 1; }
    template <class T> int visit(const T *) { return 2; }
};
int main() {
    Leaf l; l.n = 1;
    Leaf *p = &l;
    const Leaf *cp = &l;
    W w;
    std::printf("%d %d %d %d\n", visit(p), visit(cp), w.visit(p), w.visit(cp));
    return 0;
}
