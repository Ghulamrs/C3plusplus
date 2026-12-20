#include <cstdio>
struct Expl { int v; Expl(int x = 3, int y = 4) : v(x * y) {} };
template <class V> struct Table {
    V fresh() { return V(); }
};
int main() {
    Table<Expl> te;
    printf("%d\n", te.fresh().v);
    return 0;
}
