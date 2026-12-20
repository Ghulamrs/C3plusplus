#include <cstdio>
struct Counted { int id; Counted(int x = 4) : id(x) {} };
struct Expl { int v; Expl(int x = 3) : v(x) {} };
template <class V> struct Table {
    template <class W> int use(W w) { return peek(V(), w); }
    static int peek(const Counted &c, int w) { return c.id + w; }
    static int peek(const Expl &e, int w) { return e.v + w; }
};
int main() {
    Table<Counted> tc;
    printf("%d\n", tc.use(1));
    return 0;
}
