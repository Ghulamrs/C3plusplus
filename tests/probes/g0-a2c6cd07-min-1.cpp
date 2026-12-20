#include <cstdio>
struct Counted { int id; Counted(int x = 4) : id(x) {} };
struct Chain { int v; Chain(Counted c = Counted()) : v(c.id * 10) {} };
template <class V> struct Table {
    V fresh() { return V(); }
};
int main() {
    Table<Chain> th;
    printf("%d\n", th.fresh().v);
    return 0;
}
