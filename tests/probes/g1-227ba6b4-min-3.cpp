#include <cstdio>
struct Table {
    int k;
    static int both(int v) { return v + 10; }
    int both(double v) const { return static_cast<int>(v) + k + 100; }
};
struct Sub : Table {
    int viaThis(int a) const { return Table::both(a) + Table::both(2.5); }
};
int main() {
    Sub s; s.k = 50;
    std::printf("%d\n", s.viaThis(3));
    return 0;
}
